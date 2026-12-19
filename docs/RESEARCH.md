# Reverse-engineering notes

All addresses are for the **Steam** `LEGOIndy.exe` (PE time stamp `0x4821C8D7`, image base `0x400000`, fixed, so
addresses in the disassembler equal addresses in the running process). There are no symbols: names such as
`FUN_006ba4f0` are Ghidra's automatic names, and every meaning below was inferred from code and from live
experiments. Treat them as working hypotheses. The code is in `src/indytweaks.c`.

Work was done on Linux (CachyOS, Proton, DXVK) with the game running at 60 fps (section 3: 60, 120 and 500-1000 fps), and every change was checked in game
by a human player.

## 1. Getting the code

The exe is SteamStub-encrypted (`.bind` section), so the static file is useless. `tools/dump_text.py PID EXE OUT`
copies the decrypted `.text`/`.rdata`/`.data` of the running game into a copy of the exe, which Ghidra can analyse.

## 2. Hitches when changing areas

### 2.1 Measuring

The player walked back and forth across a spot of a level that hitched on every crossing, while
`tools/stutter/record.sh` recorded for two minutes:
- `perf record` of all threads (which thread burns CPU, and where);
- `pestack.py`: whenever the main thread is blocked in a system call, the return addresses on its Windows stack,
  read from `/proc/PID/mem` without stopping the game.

Findings:
- A loader thread worked for about one second at every crossing (the next part of the level being preloaded).
- At the end of each of those bursts the main thread was blocked for **~48 ms** (16 crossings, 16 blocks of 47-55
  ms). That is the hitch.
- During the block, the loader thread ran in an anonymous executable region that turned out to be Microsoft's
  `d3dx9_35.dll` (installed in the prefix, mapped without a file name).

### 2.2 False leads

- **DirectInput.** The first stacks showed `dinput8.dll` frames on top of the blocked main thread. A gdb trace of the
  only wait inside dinput8 (`MsgWaitForMultipleObjectsEx`) showed waits under 1 ms: those were stale values left on
  the stack. The stack scan is only a hint; deeper frames must be checked.
- **Shader compiling.** The game compiles HLSL at run time with `D3DXCompileShader`, which was the cause in LEGO Star
  Wars: The Complete Saga (the loader compiled while holding the render lock). Here the loader compiles **without**
  the render lock (278 compiles logged, all "not held"), so redirecting it changed nothing. The cache is kept because
  it is harmless and saves loader time.

### 2.3 The render lock

The engine has a table of 12 `CRITICAL_SECTION`s at `0xB038E8` (0x18 bytes each, ids 1..12): `FUN_006ba4f0(id)`
enters one, `FUN_006ba510(id)` leaves it. The same design as The Complete Saga (`0x91EF70` there). The render lock's
id is at `[0x9D0CCC]` (3 in practice); the main thread takes it at the start of each frame at `0x521626`
(`mov eax,[0x9D0CCC]; push eax; call 0x6ba4f0`). A better reading of the blocked stack showed the main thread waiting
right there.

### 2.4 Who holds it

A temporary build of the `.asi` added:
- timing wrappers on the D3DX texture and effect imports, logging calls of 1 ms or more and whether the caller held
  the render lock;
- a watchdog thread that, when the main thread had been waiting for the render lock for 10 ms or more, suspended the
  holder and logged its `eip` and the game return addresses on its stack.

Result: on every crossing the loader called `D3DXCreateCubeTextureFromFileInMemory` for the **same 1 MB cube map**
(1048784 bytes), which took **58-72 ms** with the render lock held; the holder's `eip` was inside d3dx9 every time.
Every other texture, cube map or effect took 1-7 ms (14 ms once).

### 2.5 Fix: reuse the cube map

The import slot `0x2A17D04` (`D3DXCreateCubeTextureFromFileInMemory`) is redirected to `HookCube`:
- the file data is hashed (64-bit, 8 bytes at a time; about 1 ms for 1 MB);
- if a kept cube map has the same device, size and hash, it gets one more reference (`AddRef`) and is returned;
- otherwise the real function runs, and a result that took 10 ms or more is kept with one extra reference (32 entries
  at most, never freed: a few MB of managed textures).

Reusing the texture is safe because the game only reads cube maps (environment reflections), the pool is managed
(survives device resets) and the same bytes always produce the same texture.

Result: the cube map is built once (71.6 ms, first crossing) and returned from then on. After the first crossing the
render lock was never held by another thread for 10 ms or more, and the player saw no hitch, in the area and in a
cave next to it that also used to hitch.

## 3. Physics above 60 fps

Frame time: float `[0xA90C28]`, in seconds; frame counter `[0x9CBCD0]`. Characters: array at `[0xAADEE4]`, count
`[0xAADEE0]`, `0x15B0` bytes each; position `+0x5C`, velocity `+0x68`, flags `+0x1FC` (bit `0x80`: player).
`tools/physics/record_player.py` logs position and velocity of every frame from outside, without stopping the game.

The engine is the one of LEGO Star Wars: The Complete Saga. SagaTweaks (GPL-3.0) had solved both problems there; the
equivalent code was found here by its constants (0.005, 0.0003, 0.75) and its call chain.

| Here | The Complete Saga | What |
|---|---|---|
| `0x41D890` | `0x416D60` | character mover |
| `0x578B40` | `0x68F940` | swept collision |
| `0x578040` | `0x68EE40` | step-up probe |
| `0x41E594` | `0x4178D6` | velocity = resolved movement / dt |

### 3.1 Steps

One staircase, stretch from y = -1.0 to y = -0.5, median:

| | Time |
|---|---|
| 60 fps | 1.85 s (9 climbs; 1.83 s with the mod, 5 climbs) |
| 120 fps, original | 2.45 s (7) |
| velocity blend of SagaTweaks, ease 0.19 or 0 | 2.07 s (2 + 2) |
| same, vertical speed not blended | 1.08 s (2): the upward speed doubles |
| same + 0.15 less horizontal loss at 120 fps | 1.87 s (2); final build 1.86 s (4) |

At each edge the character hangs for a moment while it is lifted: 3 frames at 60 fps, 8-10 at 120. The blend keeps part
of the velocity from before the contact (`VelRebuild`). The last correction (`EDGE_LOSS`) is fitted at 120 fps and
scales with `1 - 60 dt`; what it compensates was not identified. At about 750 fps there is only one climb, as expected
for its `ClimbSpeed`. The step-up code also multiplies the vertical speed by 0.75 per call (`0x5787C5`), now
`0.75 ^ (60 dt)`.

`ClimbSpeed` scales the horizontal loss of players while the contact lifts them. Measured at 120 fps before that
condition was added: share of the loss 0.588 -> 1.40 s, 0.353 -> 1.17 s, 0.176 -> 0.98 s. Final build, 1.5: 1.26 s.

### 3.2 Jumps

A jump sets the vertical speed (1.9) and the next frame moves the character by speed * dt. Gravity is 5.0. The apex is
`v^2 / 2g + v dt / 2`: 0.377 at 60 fps and 0.369 at 120, exactly as measured (0.376 and 0.369). At 500-1000 fps the
first step is so small that, on objects, the next frame still counts as standing: the jump ends after 1-2 ms.

`MoveStep` replaces the call at `0x41E0A4` (movement = velocity * dt) and uses `(dt + 1/60) / 2` for the vertical part of
a jump's first frame. That gives the 60 fps apex at any rate without touching the speed, so no gravity value is needed,
and a first step of at least half the one at 60 fps. Measured: 0.377 at 120 fps (24 jumps). At 500-1000 fps 34 of 44
jumps were cancelled without it and 0 of 18 with it.

## 4. Addresses

| Address | What |
|---|---|
| `0x2A17CFC` | IAT slot `D3DXCompileShader` |
| `0x2A17D04` | IAT slot `D3DXCreateCubeTextureFromFileInMemory` |
| `0xB038E8` | engine lock table (`CRITICAL_SECTION[13]`, 0x18 bytes each, ids 1..12) |
| `0x9D0CCC` | id of the render lock |
| `0x6BA4F0` / `0x6BA510` | enter / leave lock by id |
| `0x521620` | main loop: takes the render lock each frame |

## 5. Tools

| File | Purpose |
|---|---|
| `tools/dump_text.py PID EXE OUT` | Copy the decrypted sections of the running game into an exe copy. |
| `tools/physics/record_player.py` | Log frame time, position and velocity of the players, one file per session. |
| `tools/stutter/record.sh [secs]` | perf + main-thread PE stacks while the game runs (no gdb). |
| `tools/stutter/blocks.py rec.log` | Longest main-thread blocks in a recording. |

Never commit game executables or dumps.
