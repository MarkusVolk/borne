# Borne

A launcher for arcade, Mega Drive, Dreamcast, GameCube, Wii, Switch, SNES, N64, GBA, PS1, PS2, PS3, PS4 and PSP games in the style of the Noctalia desktop. It shows the
games of your folders as covers, starts them in FinalBurn Neo, Mednafen, Flycast, Dolphin, Eden, Snes9x, Mupen64Plus, mGBA, GooseStation, PCSX2, RPCS3, shadPS4 or PPSSPP without the emulators' own windows,
and stops them again. It draws with Noctalia's UI library on Wayland, without GTK or Qt.

## Build

```sh
meson setup build --buildtype=release
meson compile -C build
BORNE_ASSETS_DIR=$PWD/lib/assets ./build/src/borne
```

Dependencies: a C++23 compiler, Meson, wayland-scanner, wayland-protocols, wayland-client,
wayland-cursor, wayland-egl, EGL and GLES, GLib/GIO, Pango, Cairo, HarfBuzz, FreeType, fontconfig,
xkbcommon, tomlplusplus, nlohmann_json, the stb headers, libcurl, and for the images librsvg,
libwebp and libjxl.

At run time Borne starts `fbneo`, the SDL2 frontend of FinalBurn Neo, with its `gamelist.txt`, `mednafen`, `flycast`, `dolphin-emu-nogui` and reads discs with `dolphin-tool`, both from Dolphin,
starts `eden-cli` from Eden, `snes9x-sdl`, the SDL port of Snes9x, `mupen64plus` with its
Glide64mk2 plugin, `mgba`, the SDL frontend of mGBA, `goosestation-nogui`, `pcsx2-nogui` and `rpcs3-nogui`, GooseStation, PCSX2 and RPCS3 without their Qt user interfaces,
`shadps4`, the emulator core of shadPS4, and `PPSSPPSDL`.

## Games

Borne looks for games in `~/Games/arcade`, `~/Games/megadrive`, `~/Games/dreamcast`, `~/Games/gamecube`, `~/Games/wii`, `~/Games/switch`, `~/Games/snes`, `~/Games/n64`, `~/Games/gba`, `~/Games/psx`, `~/Games/ps2`, `~/Games/ps3`, `~/Games/ps4` and `~/Games/psp` and their
subfolders, or in the folders the settings name. Systems whose emulator is not installed are left
out, with their settings. Arcade games are FinalBurn Neo's romsets, ZIP or 7Z
files named as in its game list, which gives their title; romsets it doesn't know, does not run or
that hold a BIOS only are left out. Mega Drive games are MD, GEN, SMD, BIN or ZIP files. Dreamcast games are GDI sheets with their tracks, CHD or CDI
images. GameCube and Wii discs are ISO, GCM, GCZ, CISO,
RVZ, WIA, WBFS, NFS or TGC files, Wii channels WAD files; Switch games are NSP, XCI, NCA or NRO
files, SNES games SFC, SMC, FIG, SWC or ZIP files, N64 games Z64, N64 or V64 files, GBA games GBA, ZIP or 7Z files. Switch updates and add-ons, recognised by the
title ID in the file name, are left out. PS3 games are discs copied into a folder with their
`PS3_GAME` folder, ISO files, and the games installed in RPCS3 from packages; their title and
serial come from PARAM.SFO. PS4 games are folders with their `eboot.bin` and `sce_sys/param.sfo`,
which gives their title and serial; updates and add-ons, which shadPS4 finds next to the game, are
left out. PSP games are ISO, CSO or CHD files; ISO files tell their title and
serial the same way, the others keep the title of their file name. PS1 games are CUE or M3U sheets or ISO, CHD, ECM, MDS or PBP
images; their serial comes from SYSTEM.CNF or a [SLUS-12345] in the file or folder name. PS2 games are ISO, BIN, CHD, CSO, ZSO or GZ
images; their serial comes from SYSTEM.CNF or a [SLUS-12345] in the file name, and further tracks
of a disc split into one file per track are left out.

What Borne learns about a file is kept in `~/.cache/borne/library.json`, so a file is only read
again when it changed. "Scan Again" looks for new games.

## Covers

A picture of your own wins: `covers/<file name>.png` in the system's folder, or a PNG, JPEG or WebP
file next to the game with its name. For GameCube and Wii discs Borne fetches the cover from
[GameTDB](https://www.gametdb.com) by the disc's ID, in the disc's language or, for discs of all
Europe, in the desktop's language. Covers are kept in `~/.cache/borne/covers`; a disc without one
is asked again a day later. Arcade, Mega Drive, Dreamcast, SNES, N64, GBA, PS1 and PS2 covers are the box art of
[libretro-thumbnails](https://github.com/libretro-thumbnails), found by the file name (arcade
games by their title from FinalBurn Neo's list), or by the
title without region and version when the names differ, and under each name of a title such as
"Puzzle Bobble / Bust-A-Move"; a game without box art shows its title screen from there. Switch
games show covers of your own only. PS1 and PS2 covers are also found as `covers/<serial>.jpg` in
the system's folder, as PCSX2 keeps them, before libretro-thumbnails'. PS3 games show the box art
found by their title, and the icon they bring along, ICON0.PNG, until it is there or when there is
none. PS4 games do the same with their `sce_sys/icon0.png`. PSP games show their icon; those
without one get libretro-thumbnails'.

## Playing

Enter or a click starts the selected game. "Fullscreen" in the header puts Borne and the games it
starts into fullscreen; off, both run in a window.
While it runs, "Stop" asks the emulator to quit and ends it after ten seconds if it does not.
Dolphin's, Eden's, Mednafen's, mGBA's, GooseStation's, PCSX2's, RPCS3's and PPSSPP's own settings, saves and keys stay where the emulators keep them.

## Settings page

The settings page changes the folder of each system's games, and installs what Eden needs from
the files you pick: the keys (`prod.keys`, `title.keys`, or a zip file with them) into
`~/.local/share/eden/keys`, and the firmware (a zip file, or all .nca files of the unpacked
firmware) into Eden's system NAND, replacing the firmware there. For the PS3 it has rpcs3-nogui install
the firmware (`PS3UPDAT.PUP`) and games from packages (.pkg files), and copies the .rap licenses
you pick, or that lie next to the packages, to RPCS3's `dev_hdd0/home/00000001/exdata`. A PS2
BIOS, a .bin file or a zip file with one, goes to PCSX2's BIOS folder with its companion files, a
PS1 BIOS to GooseStation's `bios` folder, where it picks the image for the game's region itself.
The PS4's system modules some games need, .sprx files from the firmware of your console or a zip
file with them, go to shadPS4's `~/.local/share/shadPS4/sys_modules`.

## Gamepads

Borne reads the gamepads through SDL. Before each start it maps the connected pads, in the order
they were plugged in, to the emulator's players: GameCube controllers and Wii Remotes with a
Nunchuk in Dolphin's GCPadNew.ini and WiimoteNew.ini, Pro Controllers in eden-cli's configuration,
RPCS3's players with its SDL handler in its input configuration `Borne`, analog controllers on
GooseStation's ports in its settings.ini, where Escape also quits as in the other emulators and a short press of
the PS button opens its pause menu, six-button pads on Mednafen's two Mega Drive ports in `~/.mednafen/mednafen.cfg`,
D-pad or left stick, A B C on the lower face buttons, Y on the top one, X and Z on the shoulders, Escape quits;
FinalBurn Neo, started with `-joy` when pads are there, Flycast, shadPS4, Snes9x, Mupen64Plus, mGBA and PPSSPP map the pads
themselves; Borne points FinalBurn Neo's ROM folder in `~/.local/share/fbneo/config/fbneo.ini` at
the game's folder, and drops its per-game controls when pads come or go. pcsx2-nogui gives the first controller the
first pad when that has no controller binding yet. SNES games run with Snes9x's HQ4x filter, N64
games at the size of the display in 4:3, GBA games with mGBA's OpenGL renderer at four times their resolution.
The sections of the other players stay as they are.

| Button | Action |
| --- | --- |
| D-pad, left stick | Choose a game; left from the first column into the systems, up and down there choose one, right goes back |
| South (A, Cross), Start | Play it |
| East (B, Circle) | Clear the search, then back to All Games |
| Shoulders | Previous or next system |
| Guide (Home, PS) held for a second, or Back and Start together | Quit the running game |

## Keys

| Key | Action |
| --- | --- |
| Arrows, Page Up/Down, Home, End | Choose a game |
| Left in the first column | Into the systems: Up, Down, Home, End choose one; Right, Enter or Escape go back to the games |
| Enter | Play it |
| Ctrl+F, / | Search |
| Ctrl+Q, Ctrl+W | Quit |

## Settings

`~/.config/borne/settings.toml` is written by Borne. Defaults of your own go into `config.toml`
next to it, which Borne reads first and never writes:

```toml
[folders]
gamecube = "~/Games/gamecube"
wii = "~/Games/wii"
switch = "/media/games/switch"

[play]
fullscreen = true
```

## Actions over D-Bus

A running Borne takes named actions on `org.freedesktop.Application`; `borne --action NAME [PARAMETER]`
sends one, and starts Borne when it does not run:

```sh
busctl --user call de.flk.Borne /de/flk/Borne org.freedesktop.Application ActivateAction \
  'sava{sv}' search 1 s 'zelda' 0
```

`search <text>`, `system <arcade|megadrive|dreamcast|gamecube|wii|switch|snes|n64|gba|psx|ps2|ps3|ps4|psp>` (empty for all), `launch [file]` (the selected game
without one), `stop`, `reload`, `fullscreen <true|false>`, `settings`, `games`.

## Colours

Borne reads `~/.config/borne/colors.toml`; `assets/templates/colors.toml` is a Noctalia template for
it, so the window follows the desktop theme.
