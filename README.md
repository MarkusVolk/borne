# Borne

A launcher for GameCube, Wii, Switch, SNES and N64 games in the style of the Noctalia desktop. It shows the
games of your folders as covers, starts them in Dolphin, Eden, Snes9x or Mupen64Plus without the emulators' own windows,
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

At run time Borne starts `dolphin-emu-nogui` and reads discs with `dolphin-tool`, both from Dolphin,
starts `eden-cli` from Eden, `snes9x-sdl`, the SDL port of Snes9x, and `mupen64plus` with its
Glide64mk2 plugin.

## Games

Borne looks for games in `~/Games/gamecube`, `~/Games/wii`, `~/Games/switch`, `~/Games/snes` and `~/Games/n64` and their
subfolders, or in the folders the settings name. GameCube and Wii discs are ISO, GCM, GCZ, CISO,
RVZ, WIA, WBFS, NFS or TGC files, Wii channels WAD files; Switch games are NSP, XCI, NCA or NRO
files, SNES games SFC, SMC, FIG, SWC or ZIP files, N64 games Z64, N64 or V64 files. Switch updates and add-ons, recognised by the
title ID in the file name, are left out.

What Borne learns about a file is kept in `~/.cache/borne/library.json`, so a file is only read
again when it changed. "Scan Again" looks for new games.

## Covers

A picture of your own wins: `covers/<file name>.png` in the system's folder, or a PNG, JPEG or WebP
file next to the game with its name. For GameCube and Wii discs Borne fetches the cover from
[GameTDB](https://www.gametdb.com) by the disc's ID, in the disc's language or, for discs of all
Europe, in the desktop's language. Covers are kept in `~/.cache/borne/covers`; a disc without one
is asked again a day later. SNES and N64 covers are the box art of
[libretro-thumbnails](https://github.com/libretro-thumbnails), found by the file name, or by the
title without region and version when the names differ. Switch games show covers of your own only.

## Playing

Enter or a click starts the selected game, in fullscreen unless "Fullscreen" in the header is off.
While it runs, "Stop" asks the emulator to quit and ends it after ten seconds if it does not.
Dolphin's and Eden's own settings, saves and keys stay where the emulators keep them.

## Settings page

The settings page changes the folder of each system's games, and installs what Eden needs from
the files you pick: the keys (`prod.keys`, `title.keys`, or a zip file with them) into
`~/.local/share/eden/keys`, and the firmware (a zip file, or all .nca files of the unpacked
firmware) into Eden's system NAND, replacing the firmware there.

## Gamepads

Borne reads the gamepads through SDL. Before each start it maps the connected pads, in the order
they were plugged in, to the emulator's players: GameCube controllers and Wii Remotes with a
Nunchuk in Dolphin's GCPadNew.ini and WiimoteNew.ini, Pro Controllers in eden-cli's configuration;
Snes9x and Mupen64Plus map the pads themselves. SNES games run with Snes9x's HQ4x filter, N64
games at the size of the display in 4:3.
The sections of the other players stay as they are.

| Button | Action |
| --- | --- |
| D-pad, left stick | Choose a game |
| South (A, Cross), Start | Play it |
| East (B, Circle) | Clear the search, then back to All Games |
| Shoulders | Previous or next system |
| Guide (Home, PS) held for a second, or Back and Start together | Quit the running game |

## Keys

| Key | Action |
| --- | --- |
| Arrows, Page Up/Down, Home, End | Choose a game |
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

`search <text>`, `system <gamecube|wii|switch>` (empty for all), `launch [file]` (the selected game
without one), `stop`, `reload`, `fullscreen <true|false>`, `settings`, `games`.

## Colours

Borne reads `~/.config/borne/colors.toml`; `assets/templates/colors.toml` is a Noctalia template for
it, so the window follows the desktop theme.
