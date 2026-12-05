# The Legend of Zelda: The Minish Cap — PSP Dedicated Edition

A specialized, single-game launcher for **The Legend of Zelda: The Minish Cap** on the
Sony PSP. It is not a general-purpose emulator: it boots straight into the game, never
shows an emulator UI in normal play, and spends the PSP-1000's entire user-memory budget
(about 24 MB of its 32 MB RAM — the kernel reserves roughly 8 MB) on one title.

The emulation core is an optimized **TempGBA / gpSP** build with the MIPS dynarec,
patched for low memory usage, a full-screen presentation by default and a console-style
button layout tuned for Minish Cap.

> This is unofficial homebrew. It is not affiliated with, endorsed by or supported by
> Nintendo. No ROMs, BIOS images or game assets are distributed with this project —
> you must supply your own legally obtained dumps.

---

## Contents

- [What this is](#what-this-is)
- [Features](#features)
- [Requirements](#requirements)
- [Installation](#installation)
- [Controls](#controls)
- [Saves and save states](#saves-and-save-states)
- [Folders](#folders)
- [Building from source](#building-from-source)
- [Repository layout](#repository-layout)
- [Troubleshooting](#troubleshooting)
- [Credits and license](#credits-and-license)

---

## What this is

**Dedicated Single-Game Wrapper.** Most GBA emulators for the PSP are general tools:
a file browser, a configuration dialog, a savestate menu and a lot of code paths that
are never used while playing one specific game. This project bypasses all of that: the
emulator UI is never shown and the normal boot path goes straight into Minish Cap. (The
GUI code is still compiled in, but only a ROM-load failure can reach it.)

- The gpSP-derived **MIPS dynarec** recompiles ARM7TDMI code to Allegrex at runtime, so
  the PSP-1000's 333 MHz CPU is enough for full-speed play.
- The build is tuned for **PSP-1000 with 32 MB of total RAM**. It is compiled without the
  `PSP_LARGE_MEMORY` flag used by PSP-2000/3000 builds, keeps the dynarec caches and
  the ROM image inside that ~24 MB user budget (32 MB total, of which roughly 8 MB is
  reserved by the kernel), and reserves headroom for the PSP's own Savedata module
  (which allocates its buffers on top of the emulator).
- There is **no emulator interface in normal play**. The ROM is detected automatically, a
  short splash screen is shown, and the game starts. Everything you may need at runtime
  (native saves, item shortcuts, fast forward) is a button combo, not a menu.

The result is a "cartridge-like" experience: one icon on the XMB, one game inside.

---

## Features

- **Automatic ROM detection and validation.** On boot the launcher scans its own folder
  and the `rom/` subfolder for `*.gba` files and scores every candidate by its GBA
  header:
  1. exact cartridge codes `BZME` (USA), `BZMP` (EUR), `BZMJ` (JPN) — best match;
  2. a header title containing `ZELDA` plus `MINISH` / `CAP` / `MC` — fan translations
     and re-releases that keep the title string;
  3. a file size of exactly 16 MB or 32 MB — translated, patched or hacked images.

  Note that the size rule is only the last-resort heuristic: it accepts **any** `.gba`
  image of exactly 16 MB or 32 MB, so an unrelated game of that size would also be
  accepted. The cartridge code and header title are checked first and score higher.

  The highest-scoring image is loaded. No file names need to be changed, and no
  configuration file has to be edited.
- **Nearest-neighbour scaling.** The 240×160 GBA framebuffer is stretched to the full
  **480×272** PSP screen with nearest-neighbour filtering (`FILTER_NEAREST`), which keeps
  edges sharp — but this is not an integer scale: 2.0× horizontally and 1.7× vertically,
  so the picture is slightly stretched sideways. `SELECT + RIGHT` switches between this
  full-screen mode and a uniform 1.7× scale (408×272, centred with black bars on the
  left and right, aspect ratio preserved).
- **Intro splash screen.** A short Zelda-styled title card with the button reference is
  displayed for ~2.5 seconds on every launch; press `X` or `START` to skip it.
- **Native PSP saves with live screenshots.** Besides ordinary `.sav` battery files in
  `SAVES/`, system save slots are available through `sceUtilitySavedata`. The PSP's own
  save dialog appears, and the slot thumbnail is a **live 480×272 `PIC1.PNG` screenshot**
  of the current frame. Those slots are managed, copied and backed up like any other PSP
  game save.
- **Quick item slots on `△` and `□`.** Minish Cap's two equipped items can be switched
  without opening the inventory: a short programmable macro presses the right d-pad
  sequence for you. Bind a slot while the inventory is open with
  `SELECT + △` / `SELECT + □`; afterwards a single tap of `△` or `□` activates it.
- **Fast forward on `SELECT + R`.** Toggles an uncapped, unsynchronised run mode for
  grinding, walking and text — sound is muted while it is active. Press the combo again
  to return to normal speed.
- **`HOME` button and sleep mode work correctly.** A proper exit callback lets the `HOME`
  button leave the game and return to the XMB without corrupting saves, and a power
  callback keeps the emulator stable across suspend/resume (`POWER` switch, auto-sleep).
- **Self-healing folder layout.** `rom/`, `SAVES/`, `STATES/`, `SNAPS/` and `CONFIG/` are
  created automatically next to `EBOOT.PBP` on first launch if they are missing.

---

## Requirements

- **PSP-1000 (32 MB RAM)** — this is the primary target. PSP-2000/3000 should also run
  the build, but the memory tuning is aimed at the original model.
- Custom firmware capable of running unsigned homebrew (6.60 / 6.61 ME, LME or PRO).
- A **Memory Stick PRO Duo** (or a microSD adapter) with the `PSP/GAME/` folder.
- Your own legally obtained **The Legend of Zelda: The Minish Cap** ROM
  (USA / EUR / JPN, or a 16 MB / 32 MB translation or ROM hack).
- Your own legally obtained **16 KB GBA BIOS dump** (`gba_bios.bin`, exactly 16 384
  bytes). This build requires it; if the file cannot be read, the launcher stops with
  **"Could not load BIOS image file."**

---

## Installation

1. Download `ZeldaMinishCap-PSP.zip` from the **Releases** section of this repository.
2. Extract it. You get a single folder named `ZeldaMinishCap/`.
3. Copy that whole folder to your Memory Stick:

   ```
   ms0:/PSP/GAME/ZeldaMinishCap/
   ```

   The result must look like this:

   ```
   ms0:/PSP/GAME/ZeldaMinishCap/
   ├── EBOOT.PBP
   ├── gba_bios.bin            ← your own 16 KB BIOS dump
   ├── PUT_GBA_BIOS_HERE.txt
   ├── rom/
   │   ├── PUT_YOUR_GBA_ROM_HERE.txt
   │   └── <your game>.gba     ← your own legal ROM
   ├── SAVES/                  in-game battery saves (<rom name>.sav)
   ├── STATES/                 emulator savestates (.svs)
   ├── SNAPS/                  temporary PIC1 preview (legacy TempGBA folder)
   └── CONFIG/                 per-game core configuration
   ```

4. Put your ROM into `ZeldaMinishCap/rom/` (any file name ending in `.gba`).
5. Put your BIOS dump next to `EBOOT.PBP` and name it exactly `gba_bios.bin`.
6. On the PSP, open **Game → Memory Stick™** and start
   **The Legend of Zelda: The Minish Cap**.

The BIOS file and the ROM are intentionally **not** included in the release archive.
Do not redistribute them.

---

## Controls

| PSP input | Action |
| --- | --- |
| D-Pad | GBA D-Pad |
| `○` | GBA `A` |
| `✕` | GBA `B` |
| `L` / `R` | GBA `L` / `R` |
| `START` | GBA `START` (pause, dialogs) |
| `SELECT` | GBA `SELECT` |
| `△` | Quick item slot 1 (programmable macro) |
| `□` | Quick item slot 2 (programmable macro) |
| `SELECT` + `△` / `□` (inventory open) | Bind the highlighted item to slot 1 / 2 |
| `SELECT` + `L` | Open the native PSP **save** dialog (with screenshot) |
| `SELECT` + `D-Pad Down` | Open the native PSP **load** dialog |
| `SELECT` + `R` | Toggle fast forward |
| `SELECT` + `D-Pad Right` | Toggle full-screen (2.0×/1.7×) / uniform 1.7× scaling |
| `HOME` | Exit to the XMB (saves stay intact) |
| `POWER` switch | Suspend / resume (sleep mode) |
| `✕` or `START` on the splash | Skip the intro |

Notes:

- The analog nub is disabled by default; the D-Pad is the intended input for this title.
- `△` and `□` are intentionally *not* passed to the GBA as face buttons — they are
  reserved for the quick item macros. GBA `A`/`B` live on `○`/`✕`.
- `SELECT` is a modifier. When it is held together with another button, the combination
  is consumed by the launcher and not forwarded to the game.

---

## Saves and save states

The launcher has **two independent save mechanisms**. They do not replace each other.

### 1. In-game battery saves (`.sav`) — recommended

These are the game's own saves: use **Start → Save** inside The Minish Cap as usual.
The core keeps the SRAM / EEPROM / Flash backup in memory and writes it to a real file
named after the ROM:

```
ms0:/PSP/GAME/ZeldaMinishCap/SAVES/<your rom name>.sav
```

The `.sav` is written when you leave the emulator with `HOME`: `exit_callback` →
`quit()` → `update_backup_immediately()`. This build runs in **"exit only"** mode
(`option_update_backup = 0`), so there is no periodic auto-flush while playing — a hard
reset, a crash or a pulled battery can lose all progress since the last exit. Always
leave through `HOME`. This `.sav` is plain emulator battery data: back it up by copying
the `SAVES/` folder.

### 2. PSP system save slots (`SELECT + L` / `SELECT + D-Pad Down`) — savestates

These open the standard PSP **`sceUtilitySavedata`** dialog and store a full emulator
snapshot, not the battery save:

- `SELECT + L` — open the system **save** dialog;
- `SELECT + D-Pad Down` — open the system **load** dialog;
- five slots are offered (`0000`–`0004`) under the game name `ZELDATMC0`;
- the save lives in the normal PSP save area
  (`ms0:/PSP/SAVEDATA/<gameName><slot>/`, game name `ZELDATMC0`, slot `0000`), and is
  visible in **Game → Saved Data Utility**, where it can be copied like any PSP save;
- the save icon preview is a live 480×272 screenshot of the current frame, stored as
  **`PIC1.PNG`** in the PSP save folder.

Because a system slot is a snapshot of the emulator, it is tied to this exact core
build. Keep using in-game saves for long-term progress and treat the system slots as
quick bookmarks.

### Folders

- `SAVES/` — in-game `.sav` battery files (see above).
- `STATES/` — emulator savestates (`.svs`), written by the core's own savestate code.
- `SNAPS/` — in this build, only a temporary workspace: the current frame is written
  there as `_zelda_pic1.png`, then packed as **`PIC1.PNG`** into a PSP save slot. No
  screenshot button is assigned.
- `CONFIG/` — per-game core configuration.

---

## Building from source

The build is done on Linux with the open-source **pspdev / PSPSDK** toolchain.

### 1. Install the toolchain

Follow the official `pspdev` instructions (pspdev/pspdev) to install the SDK, or use your
distribution's package. Verify it:

```bash
psp-config --pspsdk-path
psp-gcc --version
```

The path printed by the first command must exist and contain `lib/build.mak`.

### 2. Build the emulator (this is the real `EBOOT.PBP`)

```bash
cd vendor/TempGBA
make clean
make -j$(nproc)
```

The build produces `vendor/TempGBA/EBOOT.PBP`. The Makefile already contains the
project's configuration: title `The Legend of Zelda: The Minish Cap`, the optimized
memory layout (no `PSP_LARGE_MEMORY`), and the `savedata.o` module that adds native PSP
saves with screenshots.

### 3. Optional: build the ROM-check diagnostic

`src/main.c` at the repository root is a tiny standalone program that scans the folders,
prints every candidate ROM with its cartridge code, header checksum state and size, and
shows the free/largest RAM blocks. It is useful for checking a Memory Stick layout
without starting the emulator:

```bash
make            # produces zelda_minish.elf / EBOOT.PBP for the diagnostic
```

Rename the resulting `EBOOT.PBP` before copying it to the PSP so it does not overwrite
the emulator build (for example `EBOOT-ROMCHECK.PBP`).

### 4. Assemble a release folder

```bash
mkdir -p dist/ZeldaMinishCap/rom
cp vendor/TempGBA/EBOOT.PBP dist/ZeldaMinishCap/
mkdir -p dist/ZeldaMinishCap/{SAVES,STATES,SNAPS,CONFIG}
```

Add the two instruction files and zip the `ZeldaMinishCap` folder — never the ROM or the
BIOS.

---

## Repository layout

```
.
├── src/main.c              ROM-check / memory diagnostic (optional)
├── Makefile                builds the diagnostic
├── ICON0.PNG, PIC1.PNG     XMB icon and background
├── rom/.gitkeep            keeps the empty ROM folder in the tree
├── vendor/
│   ├── TempGBA/            patched emulator core — builds the real EBOOT.PBP
│   └── gPSP-mod/           upstream gpSP-derived reference sources
└── release/                release archives (not tracked by git)
```

`*.gba`, `gba_bios*.bin`, `*.sav`, `*.state`, `*.bin`, `*.cfg`, `*.o`, `*.elf`, `*.prx`,
`PARAM.SFO`, `EBOOT*.PBP`, the user data folders and `release/` are excluded via
`.gitignore`. Nothing copyrighted or personal is ever committed.

---

## Troubleshooting

| Symptom | Cause / fix |
| --- | --- |
| Launcher stops with **"Could not load BIOS image file."** | `gba_bios.bin` is missing or is not the exact 16 KB (16 384-byte) dump. Put the correct file next to `EBOOT.PBP`. |
| "No Zelda: The Minish Cap ROM found" | No `.gba` file in `ZeldaMinishCap/` or `ZeldaMinishCap/rom/`, or the file has the wrong extension. |
| A ROM is detected but rejected as invalid | The header is unreadable and the size is not 16/32 MB. Re-dump or re-patch the image. |
| Game runs slowly | Use a genuine/fast Memory Stick, leave USB mode, and disable CPU-heavy plugins. Fast forward only speeds the emulator up; this build exposes no frameskip or clock controls. |
| Save dialog fails | Free some space on the Memory Stick; `sceUtilitySavedata` needs room for the save plus its screenshot. |
| Black screen after `HOME` | Reboot the PSP once; always exit with `HOME` rather than pulling the battery. |

---

## Credits and license

This project stands on the work of others:

- **TempGBA** — Copyright © 2013 GBAtemp users **Nebuleon**, **Normmatt** and
  **BassAceGold**. The memory-optimized PSP core, the GUI code that this build
  bypasses, and the zlib/PNG helpers come from TempGBA.
- **gpSP** — Copyright © 2006 **Exophase** (`exophase@gmail.com`), with improvements by
  **takka** (gpsp Kai). TempGBA is a derivative of gpSP; the MIPS dynarec, ARM7TDMI
  interpreter and GBA hardware emulation originate here.
- **PSPSDK / pspdev** — the open-source PSP toolchain, libraries (`-lpspgu`,
  `-lpsputility`, `-lpspctrl`, …) and `pack-pbp` used to produce `EBOOT.PBP`.
- **The Legend of Zelda: The Minish Cap** — © Nintendo / Capcom. All game assets,
  characters and trademarks belong to their respective owners. No game data is included.

**License.** The emulator core and this wrapper are free software distributed under the
**GNU General Public License, version 2 or (at your option) any later version**
(GPLv2 / GPLv3), matching the licensing of TempGBA and gpSP. You may redistribute and
modify the code under the terms of the GPL; the full text is in
`vendor/gPSP-mod/COPYING.DOC`, and the upstream notices are in
`vendor/TempGBA/copyright`.

Because the project is GPL-licensed, any published binary must be accompanied by the
corresponding source code — which is exactly what this repository provides.

ROMs and BIOS images are **not** covered by this license and are **not** distributed
here. Use only dumps you are legally entitled to.
