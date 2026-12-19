# indy-tweaks

> **Made with AI.** All the technical work in this repository was done by Claude, Anthropic's AI assistant: the
> reverse engineering, the code and the documentation. We worked on the live game together: I tested every step and
> decided how it had to turn out, and the result is what I was after. I did not review the code in detail; I am a
> programmer, but not a specialist in low-level/x86 or game modding. That is why I left everything needed to check,
> rebuild or improve the work here, in case someone with that experience wants to review it or take it further. See
> [docs/RESEARCH.md](docs/RESEARCH.md).

**English** · [Español](README.es.md)

**indy-tweaks** is a mod for **LEGO Indiana Jones: The Original Adventures** (PC, Steam version, `LEGOIndy.exe`).
It removes the **hitches when you move from one part of a level to another** and fixes two **physics problems above
60 fps**: characters that climb steps too slowly, and jumps that fail on some platforms.

More improvements will follow, such as a fix for wide screens.

## What it fixes

### Stuttering

> [!NOTE]
> **The hitches have nothing to do with the frame rate itself**, but with how the game works inside: it repeats heavy
> work every time it loads a part of the level, and drawing has to wait. That is what the mod fixes. They happen at
> any rate.
>
> Tested at 60 and 120 fps.

#### Hitches when changing areas

Every level is split into parts. While you play, the game loads the part you are heading for in the background, so
there is no loading screen when you walk in. At certain spots in a level, every time you cross them, the game
freezes for a moment (about 50-70 ms, several frames in a row). Walk back and forth and the hitch comes back on every
crossing, on any PC.

The cause is not the loading itself but a single texture: a 1 MB **cube map** (the six-sided texture used for
environment reflections). On every load the game processes it again from scratch with D3DX, Microsoft's graphics
library, which takes about 60-70 ms. And it does so **while holding the engine's render lock**: the main thread needs
that lock to draw the next frame, so it waits until the work is done. Hence the freeze.

indy-tweaks keeps that cube map the first time it is built and, when the game asks for exactly the same data again,
hands back the one it already has. Only the first crossing in each session still hitches; the following ones are
smooth. Only cube maps that took 10 ms or more to build are kept (32 at most), so the memory cost is minimal.

**Tested** in an area that hitched on every crossing, back and forth, and in a cave in that same area that
hitched too: after the first crossing, no hitches at all.

#### Shader cache

The game also compiles its shaders (the small programs that tell the graphics card how to draw each material) during
play. indy-tweaks keeps the compiled ones in the `IndyTweaks-cache` folder next to the game, so later loads skip the
compiler. In LEGO Star Wars: The Complete Saga that compiling was one of the causes of stutter; in this game it does
not block drawing, so here it only saves some loading time.

### Physics above 60 fps

The game was designed for 60 fps, and [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Lego_Indiana_Jones:_The_Original_Adventures#Game_breaking_bugs_at_high_frame_rates)
describes two problems above that rate. The mod fixes both: at any frame rate the character climbs and jumps as at
60 fps. At 60 fps nothing changes.

#### Climbing steps slowly

The higher the frame rate, the slower the character walks up stairs and other small ledges. Every time it touches the
edge of a step, the game takes away part of its speed, and it does so **on every frame**: at 120 fps it loses speed
twice as many times per second as at 60. The mod makes the loss per second the same as at 60 fps.

Time to climb the same stretch of stairs:

| | Time |
|---|---|
| 60 fps, original | 1.85 s |
| 120 fps, without the fix | 2.45 s |
| 120 fps, with the fix | 1.86 s |

#### Jumps that fail on some platforms

At very high frame rates the character cannot jump while standing on certain objects, such as tables or LEGO pieces:
you press jump and it stays where it is. In its first frame the jump rises so little that the game thinks the
character is still standing there, and cancels it. The mod makes that first step bigger.

At 500-1000 fps, jumping from the floor and from those objects, 34 of 44 jumps failed without the fix; with it, none of
18 did. It also corrects a small loss of height: at 120 fps jumps were 2 % lower than at 60.

**What was tested:** the same level at 60 and at 120 fps, with no noticeable differences, and the jumps also at
500-1000 fps. The game has not been completed from start to finish with the mod. With these fixes there should be no
problems, but if you find one, please [report it](#bugs-and-contributing).

### Optional: climb faster

Even at 60 fps the character slows down a lot on stairs. If you want it to climb faster, raise `ClimbSpeed` in
`IndyTweaks.ini`. It only affects the players. See [Configuration](#configuration).

There is no limit on the value, so you can look for the speed you like. It was tested up to about `1.9`: with higher
values the character may behave strangely when climbing. If that happens, lower it.

## Configuration

`IndyTweaks.ini`, next to the `.asi`. You can change it while playing: save the file and it is applied within a second
or two.

```ini
[Physics]
FixAbove60fps = on
ClimbSpeed = 1.0
```

| Option | What it does |
|---|---|
| `FixAbove60fps` | `on` (default): climb and jump as at 60 fps, at any frame rate. `off`: as the original game. |
| `ClimbSpeed` | `1.0` (default): the original speed. Any higher value is faster, for example `1.5`. From about `2.2` on, steps no longer slow the character down and higher values change nothing. |

## Playing above 60 fps on Linux

In full screen the game asks for a 60 Hz display mode, and DXVK limits it to 60 fps even if the screen runs at more. To
lift that limit, add this to the launch options and keep the game's vertical sync on, so it follows your screen:
```
DXVK_CONFIG="d3d9.maxFrameRate = -1" WINEDLLOVERRIDES="dinput8=n,b" %command%
```
Tested at 120 fps on a 120 Hz screen. Windows has not been tested yet.

## Coming later

- A fix for wide screens (16:9 up to 32:9).
- Other improvements as they turn up while playing.
- A **camera field-of-view (FOV)** setting. On very wide screens the game can feel zoomed in; the FOV setting
  pulls the camera back a little so you see more around you.

## Store versions

The goal is for it to work with both the **Steam** and the **GOG** versions. For now it has only been tested with the
Steam one. The GOG version usually ships the same game without Steam's protection, but its executable is not
necessarily identical, so that is still to be checked. If the mod does not recognise the executable, it changes
nothing and says so in the log.

For any other version, the code is open: the addresses and how each one was found are in
[docs/RESEARCH.md](docs/RESEARCH.md), so it can be adapted, by hand or with the help of an AI.

**Pending:** make the mod find the code it fixes by its shape (its byte "fingerprint") instead of using fixed
positions in the executable, so it works with other builds of the game, such as GOG's, without being adapted. It is
already done in [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).

## Installation

There are no releases to download yet, so for now you have to build it from source (see
[Building from source](#building-from-source)). Ready-to-use releases are planned.

Requirements:
- The **Steam** version of LEGO Indiana Jones: The Original Adventures. Other versions are detected and left alone
  (see the log).
- An ASI loader: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), Win32 build, renamed to
  **`dinput8.dll`** (the game loads DirectInput 8).

Steps:
1. Copy `dinput8.dll`, `IndyTweaks.asi` and `IndyTweaks.ini` into the game folder, next to `LEGOIndy.exe`.
2. **Linux / Steam Deck (Proton):** Wine only uses a native `dinput8.dll` if you tell it to. Add this to the game's
   launch options in Steam:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Start the game. `IndyTweaks.log` appears next to the `.asi`, for example:
   ```
   IndyTweaks 0.2
   Shader compilation without the render lock + cache: on
   Cube map reuse: on
   Steps and jumps: on (FixAbove60fps on, ClimbSpeed 1.00)
   cube map e6f218d195b14928 (1048784 bytes) built in 71.6 ms: kept for reuse
   ```

To uninstall, delete `IndyTweaks.asi` and `IndyTweaks.ini` (and, if you like, the `IndyTweaks-cache` folder; it is rebuilt on its own).

## Building from source

On Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # builds IndyTweaks.asi
```

Any i686 MinGW-w64 toolchain (`i686-w64-mingw32-gcc`) works on other systems.

## How it works (short version)

- `.asi` files are ordinary Windows DLLs with another extension. The game loads the ASI loader (`dinput8.dll`) as if
  it were DirectInput, and the loader loads every `.asi` in the folder.
- The Steam executable is protected by SteamStub, which decrypts the code at start-up. indy-tweaks waits until the
  expected bytes of the game's code appear and the D3DX imports are resolved; with any other version of the game it
  changes nothing.
- Cube maps: the import of `D3DXCreateCubeTextureFromFileInMemory` (import table slot `0x2A17D04`) is redirected to
  the `.asi`, which keeps an extra reference to the expensive cube maps and returns them when the same data comes
  back (same device, same size and same content hash).
- Shaders: the import of `D3DXCompileShader` (slot `0x2A17CFC`) is redirected to a disk cache, as in complete-tweaks.
- Steps and jumps: three calls in the code that moves the characters go through the `.asi`, which corrects the speed
  kept after a contact and the first frame of a jump according to the frame time.

The full story is in [docs/RESEARCH.md](docs/RESEARCH.md): how everything was measured, the false leads and the
addresses.

## Bugs and contributing

If you find a bug, something that does not work well or a new problem in the game, for example at high frame rates, open
an [issue](https://github.com/MathiusSolis/indy-tweaks/issues) in this repository. It helps a lot to say:
- in which level it happens, and when;
- your frame rate, and whether you play on Windows or Linux;
- whether it also happens without the mod;
- the mod's log file (`IndyTweaks.log`).

If you want to fix it yourself, pull requests are welcome. The idea is to gather the improvements here, so that they
are useful to everyone.

## Related

The same kind of fixes for other LEGO games:
- LEGO Pirates of the Caribbean: [pirates-tweaks](https://github.com/MathiusSolis/pirates-tweaks).
- LEGO Star Wars: The Complete Saga: [complete-tweaks](https://github.com/MathiusSolis/complete-tweaks).
- LEGO Star Wars II: [trilogy-tweaks](https://github.com/MathiusSolis/trilogy-tweaks).
- LEGO Star Wars (2005): [lsw-tweaks](https://github.com/MathiusSolis/lsw-tweaks).
- LEGO Indiana Jones 2: The Adventure Continues: [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).
- LEGO Batman 2: DC Super Heroes: [lego-batman2-tweaks](https://github.com/MathiusSolis/lego-batman2-tweaks).
- The LEGO Movie Videogame: [lego-movie-tweaks](https://github.com/MathiusSolis/lego-movie-tweaks).
- LEGO Jurassic World: [lego-jurassic-world-tweaks](https://github.com/MathiusSolis/lego-jurassic-world-tweaks).
- LEGO Marvel's Avengers: [lego-marvel-avengers-tweaks](https://github.com/MathiusSolis/lego-marvel-avengers-tweaks).
- LEGO Marvel Super Heroes: [lego-marvel-super-heroes-tweaks](https://github.com/MathiusSolis/lego-marvel-super-heroes-tweaks).
- LEGO Harry Potter: Years 5-7: [lego-harry-potter-years-5-7-tweaks](https://github.com/MathiusSolis/lego-harry-potter-years-5-7-tweaks).
- LEGO Harry Potter Collection: [lego-harry-potter-collection-tweaks](https://github.com/MathiusSolis/lego-harry-potter-collection-tweaks).

## Credits

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG.
- [SagaTweaks](https://github.com/rootBrz/SagaTweaks) by rootBrz (GPL-3.0), for LEGO Star Wars: The Complete Saga,
  which shares the engine: it had already solved these two physics problems there, and its approach is the basis of
  the fixes here.
- Tools: Ghidra, capstone, gdb, Linux `perf`, GNU binutils / MinGW-w64.

## License

GPL-3.0-only, see [LICENSE](LICENSE). LEGO, Indiana Jones and the game belong to their respective owners. This
repository contains no game files.
