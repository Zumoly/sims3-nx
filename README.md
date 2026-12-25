<div align=center>

<img src="app/src/sims3/icon.jpg" alt="Sims3-NX icon" width="25%">

</div>
<h1 align=center>Sims3-NX</h1>

An unofficial native Nintendo Switch port of the Xbox 360 version of **The Sims 3** (title update 1).

It's not an emulator. The game's PowerPC code (`default.xex` and `Sims3.xex`) is statically recompiled to C++ and compiled for
the Switch, and the game's Xenos GPU commands are drawn directly with the Switch GPU's own API,
[deko3d](https://github.com/devkitPro/deko3d). Since version 0.2.0 the port is built on
[renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) by ChanseyIsTheBest.

> [!IMPORTANT]
> **No game files are included**, and no code generated from the game. You need your own Xbox 360 copy of The Sims 3,
> **USA/Europe disc (En, Fr, De, Es, It, Nl; media ID 21CDDF46)**, and its **Title Update 1**. Other versions will not run.
> This project does not host or link to game data.

## Versions

| Version | What | How to get it |
| --- | --- | --- |
| **0.2.0** (this source) | The port moved to a new, faster base; returning to the main menu reworked | **Source only.** You [build it](#building-from-source) from your own disc: a finished NRO contains the game's own recompiled code |
| 0.1.1 | The version before the move | [Releases](../../releases); its source is at the tag [`v0.1.1`](../../tree/v0.1.1) |

### New in 0.2.0

- **The new base:** its code generator, its optimisation passes over the game's code, and its Switch runtime. The renderer is still
  this port's own.
- **Less work for the main game thread**, which was the limit: about 70 % of a core in a play session, where it used to be about 99 %.
  See [Performance](#performance) for the frame rates.
- **A leaner form of the game's code** is on by default (`non_volatile_as_local` and the keys next to it in
  `app/renut_config.toml`): most of the console's registers become plain C++ variables. It has run in an emulator only so far,
  not on a real console. To build without it, use the commit before "The leaner form of the game's code".
- **Back to the main menu:** the game does that by starting itself again, which crashed with some forwarders. The Switch's
  system restarts it now. This has not been confirmed on a real console yet either.
- **The GPU and memory clocks** are asked for by the port itself in handheld (460 MHz and 1600 MHz, one of Nintendo's own
  profiles).

## What you need

- A Switch running custom firmware (Atmosphère) with the Homebrew Menu.
- Your own extracted Xbox 360 disc: the folder with `default.xex`, `Sims3.xex`, `GameData/`, `UI/`, and so on
  (about 3.8 GB). From a disc image (`.iso`) you can extract it with `tools/extract_iso.py` or
  [extract-xiso](https://github.com/XboxDev/extract-xiso).
- Your own Title Update 1 package for that disc: `454108E2/000B0000/tu00000004_00000000`.
- Python 3 on your computer, for the small helper scripts in `tools/` (standard library only).
- **An overclock tool is strongly recommended** (see [Performance](#performance)).

## How to install

1. Put the program at `sdmc:/switch/Sims3/sims3.nro`: your own build of 0.2.0, or the 0.1.1 zip from the
   [Releases](../../releases) page extracted to the root of your SD card. Updating from 0.1.1, only this file changes; your
   game files and saves stay as they are.
2. Copy your **whole extracted disc** into `sdmc:/switch/Sims3/game/`, so that `default.xex` is at
   `sdmc:/switch/Sims3/game/default.xex`.
3. Extract the title update into the `update/` folder:

   ```
   python tools/extract_tu.py tu00000004_00000000 update
   ```

   It checks every file and tells you if the package is a different version. Copy the contents of the `update`
   folder it made (`globalpatch.idx`, `Sims3.xexp`, `PrivLoader.xexp` and `GameplayRelease/`) to
   `sdmc:/switch/Sims3/update/`. **Do not copy `default.xexp`**: the script leaves it out on purpose, and the game
   will not start if it is in `update/`.
4. Optional but useful: check your files before copying them to the card.

   ```
   python tools/check_game.py <your game folder> <your update folder>
   ```

5. Start **The Sims 3** from a forwarder to `sims3.nro`, or from the Homebrew Menu in **title takeover mode** (hold R while
   launching a real game). Not from the album applet: the port needs the full memory of a game. With a forwarder the
   game can also start itself again when you go back to its main menu; in title takeover mode it closes, and the next start
   goes on to the main menu.

The final layout on the SD card:

```
sdmc:/switch/Sims3/
├── sims3.nro
├── fps.txt, gpu460.txt     (optional, see below)
├── sims3.toml              (optional, game language, see below)
├── game/                   your extracted disc
│   ├── default.xex
│   ├── Sims3.xex
│   ├── PrivLoader.xex
│   ├── GameData/  GameplayRelease/  UI/  ...
├── update/                 Title Update 1, from extract_tu.py
│   ├── globalpatch.idx  Sims3.xexp  PrivLoader.xexp     (no default.xexp)
│   └── GameplayRelease/
└── logs/                   written by the port (attach the latest one to bug reports)
```

## Performance

The Sims 3 is heavy for the Switch. In handheld the port asks for the GPU at 460 MHz and the memory at 1600 MHz itself. It leaves
the CPU at the system's 1020 MHz, so **raise the CPU with an overclock tool**, such as
[sys-clk](https://github.com/retronx-team/sys-clk) or one of its forks, with a profile for the title you launch the game from. Only
use clock speeds your console and your tool support; overclocking is at your own risk.

Median frames per second on a real console in handheld, by how much the game draws in a frame. CPU 1326 MHz, GPU 460 MHz,
memory 1600 MHz, cap at 30, one 13-minute session:

| Draws a frame | Before the move | 0.2.0 without the leaner form |
| --- | --- | --- |
| 600 to 900 | 25 to 26 | 24.4 |
| 900 to 1200 | 22.5 to 23 | **24.2** |
| 1200 to 1500 | 19 | **20.4** |
| 1500 to 1800 | 16 to 18 | **18.0** |
| over 1800 | 13 to 15 | **15.6** |

These are normal play sessions, not a fixed benchmark. "Before the move" is the last three sessions of development builds made after
0.1.1. The leaner form has not been measured on a console yet.

Two small text files next to `sims3.nro` change the defaults:

| File | What to write in it |
| --- | --- |
| `fps.txt` | The frame rate cap: `30` (default), `60`, or `0` for no cap |
| `gpu460.txt` | `0`: do not ask for the GPU and memory clocks, for example when your overclock tool sets them |

## Language

The game uses the language of the (emulated) Xbox 360 system settings, English by default. To change it in the
game, **hold − (minus) for half a second**, on the main menu or while playing: a menu opens. Go to **Language**,
pick one with Left / Right and press **A**. The port saves the choice and restarts the game in that language, so
save your game first. A short "Hold − Language" note shows in the bottom corner after the game starts.
A quick tap of − is still the game's own Back button.

The choice is stored in a text file named `sims3.toml` next to `sims3.nro`. You can also write it by hand, one line,
for example for French:

```
user_language = 4
```

| Language | Value |
| --- | --- |
| English (default) | 1 |
| German | 3 |
| French | 4 |
| Spanish | 5 |
| Italian | 6 |

The disc also has Dutch, but the Xbox 360 had no Dutch system language, so this setting cannot select it.

## Status

Working on hardware: the main menu, Create a Sim, the neighbourhood and lots, saving, and long play sessions. Saves made with any controller go to one shared profile.

Known issues:

- Busy scenes drop to the high teens.
- Outfit thumbnails can glitch the first time a category is opened.
- In 0.1.1, returning to the main menu from a game can crash. 0.2.0 has a fix that has not been confirmed on a console yet.
- Some interface elements (skill bars) show small drawing errors.

### Troubleshooting

- **The game closes right after launch**, and the log says `XEX patch image key doesn't match original XEX!` for
  `default.xexp`: delete `sdmc:/switch/Sims3/update/default.xexp`. If the log names `Sims3.xexp` instead, your disc
  or title update is a different version; run `tools/check_game.py` to see which file differs.

Bug reports are welcome in [Issues](../../issues): include the latest log from `sdmc:/switch/Sims3/logs/`, a
screenshot, and what you were doing.

## Building from source

This is for developers, and not a one-command process yet. It has been done on one Windows PC only; a clean clone has not been built
from scratch. You need LLVM clang and the Visual Studio Build Tools, [devkitPro](https://devkitpro.org) (devkitA64, libnx, deko3d),
Python 3, and Docker for the shaders. [docs/building.md](docs/building.md) is the base's guide and explains each step; it uses
Beautiful Katamari's names. `tools/pc_env.bat` and `tools/build_switch.bat` name the tool folders: set them for your PC first.

1. **The game's executables:** put `default.xex` and `Sims3.xex` from your disc and `Sims3.xexp` from `tools/extract_tu.py`
   into `app/assets/`. The code generator applies the title update itself.
2. **The code generator:** build `rexglue.exe` into `sdk/out/win-amd64/` (docs/building.md, section 2).
3. **The game's code:** from Git Bash, `tools/sims3_regen.sh`. It generates the C++ code, adds this port's few inserts, checks
   the register marks and runs the base's passes. The passes take over an hour.
4. **The shaders:** the game's shaders are translated when the port is built. A build saves the microcode of every shader it does not
   know to `sdmc:/switch/Sims3/capture/` (`vs_*.bin`, `ps_*.bin`) while you play; collect those files in `work/ucode/`. Then:

   ```
   docker run --rm -v "$PWD:/nx" -v sims3-build:/b devkitpro/devkita64 sh /nx/tools/docker/build_uam.sh
   mkdir -p out/sims3
   docker run --rm -v "$PWD:/nx" -v sims3-build:/b devkitpro/devkita64 sh /nx/tools/docker/build_shaders.sh /nx/out/sims3/sims3_ui_shaders.h
   ```

   The first line builds a patched `uam`, once: the standard one gives Sims green portraits.
5. **The NRO:**

   ```
   set CMAKE_EXTRA=-DREXGLUE_SWITCH_LINK_MODULES=ON -DBANJO_GEN_STORE_CARDS=OFF
   tools\build_switch.bat
   ```

   Copy the `renut.nro` it makes in `app\out\switch` to the card as `sims3.nro`. For a − menu that can also turn on the game's
   built-in cheats, set `SIMS3_CHEATS` to 1 in `app/src/sims3/sims3_build.h`.

Where things are: `app/src/sims3/deko3d_graphics.cpp` is the Xenos-to-deko3d renderer (PM4 command processing, EDRAM and resolves,
tiled textures and mip chains, and the shader translation glue), `sdk/src/ui/switch_restart.cpp` the restart through the
system, and [docs/ultimate-sync.md](docs/ultimate-sync.md) lists what differs from the base and why.

## Credits

- **[ChanseyIsTheBest](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)**: the base this port is built on.
- **Zumoly**: this port and its renderer.
- **[Tom Clay](https://github.com/rexglue/rexglue-sdk)**: the ReXGlue SDK, built on the work of the **[Xenia](https://xenia.jp)** team.
- **[StevensND](https://github.com/StevensND/nfsmw-nx)** (nfsmw-nx) and
  **[nebadasSwifty](https://github.com/nebadasSwifty/masseffect-nx)** (masseffect-nx): the Switch layer of the SDK.
- **[deko3d](https://github.com/devkitPro/deko3d)** and **[uam](https://github.com/devkitPro/uam)** by fincs, with SwitchWakerHD's
  patches; **[devkitPro](https://devkitpro.org)** and **[switchbrew](https://github.com/switchbrew/libnx)** for devkitA64 and libnx.
- Every port whose fixes the base carries, and the other libraries: the
  [base's own credits](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base#credits) and
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The port was written with Claude Code.

## License

[GPL-3.0](LICENSE), as the base, with the parts under other licences listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The Sims and The Sims 3 are trademarks of Electronic Arts Inc. Sims3-NX is an unofficial fan project, not affiliated
with, endorsed or sponsored by Electronic Arts, Nintendo or Microsoft. You need your own legally obtained copy of the
game.
