/*
 * IndyTweaks: fixes for LEGO Indiana Jones: The Original Adventures (Steam, LEGOIndy.exe, PE stamp 0x4821C8D7).
 *
 * Cube map reuse (the stutter fix).
 *   When the player walks towards another part of a level, a loader thread preloads it. Each time, it rebuilds the
 *   same 1 MB environment cube map with D3DXCreateCubeTextureFromFileInMemory (~60-70 ms of D3DX work) while holding
 *   the engine's render lock; the main thread needs that lock to draw, so the game freezes. The import (IAT
 *   0x2A17D04) is redirected to HookCube, which keeps cube maps that took 10 ms or more and hands the same texture
 *   out again when the same file data comes back. Only the first build in a session still costs its time.
 *
 * Shader compilation without the render lock (+ disk cache).
 *   When the player walks towards another part of a level, a loader thread preloads it. The first time a material
 *   is needed it compiles HLSL with D3DXCompileShader (Microsoft d3dx9_35.dll) while holding the engine's render
 *   lock in LEGO Star Wars: The Complete Saga. In this game the loader compiles without it (seen in the log), so
 *   this only saves the compile time on the loader thread.
 *   The import of D3DXCompileShader (IAT 0x2A17CFC) is redirected to CachedCompileShader, which releases the render
 *   lock while compiling (compiling never touches the device) and keeps the bytecode in IndyTweaks-cache.
 *
 * Engine locks: CRITICAL_SECTION table at 0xB038E8 (0x18 bytes each, ids 1..12), taken by FUN_006ba4f0 and released
 * by FUN_006ba510. The render lock's id is at [0x9D0CCC] (the main thread takes it each frame at 0x521626).
 *
 * The exe is SteamStub-encrypted: a thread waits until the code is decrypted and the import is resolved.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#define VERSION "0.1"

#define IAT_COMPILE  0x02A17CFCu   /* game import slot for d3dx9_35!D3DXCompileShader */
#define IAT_CUBE     0x02A17D04u   /* game import slot for d3dx9_35!D3DXCreateCubeTextureFromFileInMemory */
#define LOCK_ID_PTR  0x009D0CCCu   /* id of the engine's render lock */
#define LOCK_TABLE   0x00B038E8u   /* CRITICAL_SECTION table, 0x18 bytes each, ids 1..12 */
#define LOCK_FN      0x006BA4F0u   /* lock by id (signature check) */
#define FRAME_LOCK   0x00521620u   /* main loop: mov eax,[LOCK_ID_PTR]; push eax; call LOCK_FN */

static const unsigned char k_lock_fn[] = {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x48, 0xff, 0x83, 0xf9, 0x0b, 0x77, 0x11,
                                          0x8d, 0x14, 0x40, 0x8d, 0x04, 0xd5, 0xe8, 0x38, 0xb0, 0x00};
static const unsigned char k_frame_lock[] = {0xa1, 0xcc, 0x0c, 0x9d, 0x00, 0x50, 0xe8};

static FILE *g_log;
static char g_cache_dir[MAX_PATH + 32];
static CRITICAL_SECTION g_log_cs;

static void Log(const char *fmt, ...)
{
    va_list ap;

    if (!g_log)
        return;
    EnterCriticalSection(&g_log_cs);
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
    LeaveCriticalSection(&g_log_cs);
}

static int Write(uintptr_t addr, const void *bytes, size_t len)
{
    DWORD old;

    if (!VirtualProtect((void *)addr, len, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy((void *)addr, bytes, len);
    VirtualProtect((void *)addr, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, len);
    return 1;
}

/* ---- render lock ------------------------------------------------------------------------------------------ */

/* If this thread holds the engine's render lock, release it completely and return how many times it was held. */
static LONG ReleaseRenderLock(CRITICAL_SECTION **out)
{
    int id = *(volatile int *)LOCK_ID_PTR;
    CRITICAL_SECTION *cs;
    LONG n;

    *out = NULL;
    if (id < 1 || id > 12)
        return 0;
    cs = (CRITICAL_SECTION *)(LOCK_TABLE + (uintptr_t)id * 0x18);
    if ((DWORD)(ULONG_PTR)cs->OwningThread != GetCurrentThreadId())
        return 0;
    n = cs->RecursionCount;
    for (LONG i = 0; i < n; i++)
        LeaveCriticalSection(cs);
    *out = cs;
    return n;
}

static void RetakeRenderLock(CRITICAL_SECTION *cs, LONG n)
{
    for (LONG i = 0; i < n; i++)
        EnterCriticalSection(cs);
}

/* ---- shader cache ----------------------------------------------------------------------------------------- */

typedef struct { const char *Name, *Definition; } Macro;                       /* D3DXMACRO */
typedef HRESULT (WINAPI *CompileShaderFn)(const char *src, UINT len, const Macro *defines, void *include,
                                          const char *function, const char *profile, DWORD flags,
                                          void **shader, void **errors, void **constants);
typedef HRESULT (WINAPI *CreateBufferFn)(DWORD size, void **buffer);
typedef HRESULT (WINAPI *GetConstantTableFn)(const DWORD *function, void **table);
typedef void *(WINAPI *BufPtrFn)(void *buf);                                    /* ID3DXBuffer vtable [3] */
typedef DWORD (WINAPI *BufSizeFn)(void *buf);                                   /* ID3DXBuffer vtable [4] */

static CompileShaderFn g_real_compile;
static CreateBufferFn g_create_buffer;
static GetConstantTableFn g_get_constants;
static volatile LONG g_hits, g_misses, g_unlocked;

#define CACHE_MAGIC 0x31435346u   /* "FSC1" */

static unsigned long long Fnv(unsigned long long h, const void *data, size_t len)
{
    const unsigned char *p = (const unsigned char *)data;

    for (size_t i = 0; i < len; i++)
        h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
}

static unsigned long long CacheKey(const char *src, UINT len, const Macro *defines, const char *function,
                                   const char *profile, DWORD flags)
{
    unsigned long long h = 0xcbf29ce484222325ULL;

    h = Fnv(h, &len, sizeof len);
    h = Fnv(h, src, len);
    for (; defines && defines->Name; defines++) {
        h = Fnv(h, defines->Name, strlen(defines->Name) + 1);
        if (defines->Definition)
            h = Fnv(h, defines->Definition, strlen(defines->Definition) + 1);
    }
    h = Fnv(h, function ? function : "", function ? strlen(function) + 1 : 1);
    h = Fnv(h, profile ? profile : "", profile ? strlen(profile) + 1 : 1);
    h = Fnv(h, &flags, sizeof flags);
    return h;
}

static void CachePath(char *out, size_t n, unsigned long long key)
{
    snprintf(out, n, "%s\\%016llx.bin", g_cache_dir, key);
}

/* Header: magic, source length, bytecode size; then the bytecode. */
static int CacheLoad(unsigned long long key, UINT srclen, void **shader, void **constants)
{
    char path[MAX_PATH + 64];
    DWORD hdr[3], got;
    HANDLE f;
    void *buf = NULL;
    int ok = 0;

    CachePath(path, sizeof path, key);
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    if (ReadFile(f, hdr, sizeof hdr, &got, NULL) && got == sizeof hdr && hdr[0] == CACHE_MAGIC &&
        hdr[1] == srclen && hdr[2] > 0 && hdr[2] < (16u << 20) &&
        SUCCEEDED(g_create_buffer(hdr[2], &buf))) {
        void *code = ((BufPtrFn)(*(void ***)buf)[3])(buf);
        if (ReadFile(f, code, hdr[2], &got, NULL) && got == hdr[2] &&
            (!constants || SUCCEEDED(g_get_constants((const DWORD *)code, constants)))) {
            *shader = buf;
            ok = 1;
        } else {
            ((void (WINAPI *)(void *))(*(void ***)buf)[2])(buf);                 /* Release */
        }
    }
    CloseHandle(f);
    return ok;
}

static void CacheStore(unsigned long long key, UINT srclen, void *shader)
{
    char path[MAX_PATH + 64], tmp[MAX_PATH + 80];
    void *code = ((BufPtrFn)(*(void ***)shader)[3])(shader);
    DWORD hdr[3] = {CACHE_MAGIC, srclen, ((BufSizeFn)(*(void ***)shader)[4])(shader)}, put;
    HANDLE f;
    int ok;

    CachePath(path, sizeof path, key);
    snprintf(tmp, sizeof tmp, "%s.%lu", path, GetCurrentThreadId());
    f = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    ok = WriteFile(f, hdr, sizeof hdr, &put, NULL) && put == sizeof hdr &&
         WriteFile(f, code, hdr[2], &put, NULL) && put == hdr[2];
    CloseHandle(f);
    if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING))
        DeleteFileA(tmp);
}

static HRESULT WINAPI CachedCompileShader(const char *src, UINT len, const Macro *defines, void *include,
                                          const char *function, const char *profile, DWORD flags,
                                          void **shader, void **errors, void **constants)
{
    unsigned long long key;
    LARGE_INTEGER t0, t1, fq;
    CRITICAL_SECTION *lock;
    LONG held;
    HRESULT hr;

    if (include || !src || !shader)                         /* includes are not part of the key: no caching */
        return g_real_compile(src, len, defines, include, function, profile, flags, shader, errors, constants);

    key = CacheKey(src, len, defines, function, profile, flags);
    if (CacheLoad(key, len, shader, constants)) {
        if (errors)
            *errors = NULL;
        InterlockedIncrement(&g_hits);
        return S_OK;
    }
    held = ReleaseRenderLock(&lock);
    QueryPerformanceCounter(&t0);
    hr = g_real_compile(src, len, defines, include, function, profile, flags, shader, errors, constants);
    QueryPerformanceCounter(&t1);
    RetakeRenderLock(lock, held);
    if (held)
        InterlockedIncrement(&g_unlocked);
    QueryPerformanceFrequency(&fq);
    if (SUCCEEDED(hr) && *shader)
        CacheStore(key, len, *shader);
    Log("shader %016llx %s %s compiled in %.1f ms on thread %lu, render lock %s (cache: %ld hits, %ld new)",
        key, function ? function : "?", profile ? profile : "?",
        (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)fq.QuadPart, GetCurrentThreadId(),
        held ? "released" : "not held", g_hits, InterlockedIncrement(&g_misses));
    return hr;
}

/* ---- cube map reuse --------------------------------------------------------------------------------------- */

static double Ms(LARGE_INTEGER a, LARGE_INTEGER b)
{
    LARGE_INTEGER fq;
    QueryPerformanceFrequency(&fq);
    return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)fq.QuadPart;
}

typedef HRESULT (WINAPI *Fn4)(void *, void *, void *, void *);
static Fn4 g_cube;

/* Cube texture reuse. One environment cube map is rebuilt by D3DX every time its area is preloaded (~60 ms, with the
 * render lock held, so the game freezes). Cube maps that took 10 ms or more are kept (one extra reference) and handed
 * out again when the same file data comes back: same device, same bytes -> the same read-only managed texture. */
typedef struct { void *device; unsigned long long hash; UINT size; void *tex; } CubeEntry;
static CubeEntry g_cubes[32];
static int g_cube_count;
static CRITICAL_SECTION g_cube_cs;

static unsigned long long HashData(const void *data, UINT size)
{
    const unsigned char *p = (const unsigned char *)data;
    unsigned long long h = 0x9e3779b97f4a7c15ULL ^ size, w;
    UINT i = 0;

    for (; i + 8 <= size; i += 8) {
        memcpy(&w, p + i, 8);
        h = (h ^ w) * 0x100000001b3ULL;
        h ^= h >> 29;
    }
    for (; i < size; i++)
        h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
}

static void ComAddRef(void *obj) { ((ULONG (WINAPI *)(void *))(*(void ***)obj)[1])(obj); }

static HRESULT WINAPI HookCube(void *device, void *data, void *size_arg, void *out_arg)
{
    UINT size = (UINT)(ULONG_PTR)size_arg;
    void **out = (void **)out_arg;
    unsigned long long h;
    LARGE_INTEGER t0, t1;
    HRESULT hr;

    if (!device || !data || !size || !out)
        return g_cube(device, data, size_arg, out_arg);
    h = HashData(data, size);
    EnterCriticalSection(&g_cube_cs);
    for (int i = 0; i < g_cube_count; i++)
        if (g_cubes[i].device == device && g_cubes[i].hash == h && g_cubes[i].size == size) {
            ComAddRef(g_cubes[i].tex);
            *out = g_cubes[i].tex;
            LeaveCriticalSection(&g_cube_cs);
            return S_OK;
        }
    LeaveCriticalSection(&g_cube_cs);
    QueryPerformanceCounter(&t0);
    hr = g_cube(device, data, size_arg, out_arg);
    QueryPerformanceCounter(&t1);
    if (SUCCEEDED(hr) && *out && Ms(t0, t1) >= 10.0) {
        EnterCriticalSection(&g_cube_cs);
        if (g_cube_count < (int)(sizeof g_cubes / sizeof g_cubes[0])) {
            ComAddRef(*out);
            g_cubes[g_cube_count++] = (CubeEntry){device, h, size, *out};
            Log("cube map %016llx (%u bytes) built in %.1f ms: kept for reuse", h, size, Ms(t0, t1));
        }
        LeaveCriticalSection(&g_cube_cs);
    }
    return hr;
}

static void HookSlot(uintptr_t slot, void *hook, void **orig)
{
    *orig = *(void *volatile *)slot;
    Write(slot, &hook, sizeof hook);
}

/* ---- install ---------------------------------------------------------------------------------------------- */

static const char *InstallShaderCache(void)
{
    HMODULE d3dx = GetModuleHandleA("d3dx9_35.dll");
    void *real, *hook = (void *)CachedCompileShader;

    if (!d3dx)
        return "NOT installed: d3dx9_35.dll not loaded";
    real = (void *)GetProcAddress(d3dx, "D3DXCompileShader");
    g_create_buffer = (CreateBufferFn)(void *)GetProcAddress(d3dx, "D3DXCreateBuffer");
    g_get_constants = (GetConstantTableFn)(void *)GetProcAddress(d3dx, "D3DXGetShaderConstantTable");
    if (!real || !g_create_buffer || !g_get_constants)
        return "NOT installed: D3DX exports missing";
    if (*(void *volatile *)IAT_COMPILE != real)
        return "NOT installed: import slot does not hold D3DXCompileShader";
    CreateDirectoryA(g_cache_dir, NULL);
    g_real_compile = (CompileShaderFn)real;
    if (!Write(IAT_COMPILE, &hook, sizeof hook))
        return "NOT installed: VirtualProtect failed";
    return "on";
}

static int CodeReady(void)
{
    return !memcmp((const void *)LOCK_FN, k_lock_fn, sizeof k_lock_fn) &&
           !memcmp((const void *)FRAME_LOCK, k_frame_lock, sizeof k_frame_lock);
}

static DWORD WINAPI InstallThread(void *arg)
{
    HMODULE d3dx;
    (void)arg;

    /* SteamStub decrypts the code and fills the imports after the DLLs are loaded: wait for both (60 s at most). */
    for (int i = 0; i < 6000; i++) {
        d3dx = GetModuleHandleA("d3dx9_35.dll");
        if (CodeReady() && d3dx && *(void *volatile *)IAT_COMPILE == (void *)GetProcAddress(d3dx, "D3DXCompileShader"))
            break;
        Sleep(10);
    }
    if (!CodeReady()) {
        Log("Unknown game version (not the Steam LEGOIndy.exe this mod was made for): nothing changed");
        return 0;
    }
    Log("Shader compilation without the render lock + cache: %s", InstallShaderCache());
    InitializeCriticalSection(&g_cube_cs);
    HookSlot(IAT_CUBE, (void *)HookCube, (void **)&g_cube);
    Log("Cube map reuse: on");
    return 0;
}

static int IsTargetExe(void)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)((const char *)dos + dos->e_lfanew);
    return nt->FileHeader.TimeDateStamp == 0x4821C8D7u && nt->OptionalHeader.ImageBase == 0x400000u;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    char path[MAX_PATH], *slash;
    (void)reserved;

    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(inst);
    InitializeCriticalSection(&g_log_cs);
    GetModuleFileNameA(inst, path, MAX_PATH);
    slash = strrchr(path, '\\');
    if (slash)
        *slash = '\0';
    snprintf(g_cache_dir, sizeof g_cache_dir, "%s\\IndyTweaks-cache", path);
    {
        char logp[MAX_PATH + 48];
        snprintf(logp, sizeof logp, "%s\\IndyTweaks.log", path);
        g_log = fopen(logp, "w");
    }
    Log("IndyTweaks %s", VERSION);
    if (!IsTargetExe()) {
        Log("Not the Steam LEGOIndy.exe (PE stamp 0x4821C8D7): nothing changed");
        return TRUE;
    }
    CloseHandle(CreateThread(NULL, 0, InstallThread, NULL, 0, NULL));
    return TRUE;
}
