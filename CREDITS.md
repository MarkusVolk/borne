# Credits

Borne is built on the UI library of [Noctalia](https://github.com/noctalia-dev/noctalia) and
borrows application plumbing from [Luciole](https://github.com/noctalia-dev/luciole) by way of
[Plume](https://github.com/MarkusVolk/plume). Noctalia and Luciole are MIT licensed, Copyright (c)
2026 noctalia-dev.

- `lib/` is an unchanged copy of Noctalia's `lib/` with `third_party/wuffs/` for the codec pack,
  refreshed with `tools/sync-lib.sh`. Changes to it belong upstream.
- `src/net/http_client.*` and `src/net/http_client_poll_source.h` are copied from Noctalia's
  `src/net/`; only the user agent names Borne.
- From Luciole, adapted: `src/app/main_loop.*`, `src/app/palette_watcher.*`, `src/event_loop/`,
  `src/fs/directory_watch.*`, `src/fs/gio_ptr.h`, `src/fs/xdg_dirs.*`,
  `src/platform/desktop_integration.*`, `src/platform/launch_activation.*`, `src/ui/palette_file.*`.
- The window's plumbing comes from [Etal](https://github.com/MarkusVolk/etal).
- Covers are [GameTDB](https://www.gametdb.com)'s; the way to find them by disc ID and region
  follows [Dolphin](https://github.com/dolphin-emu/dolphin). No code is taken from Dolphin.
- `lib/assets/fonts/` carries the Tabler icon font; its license is
  `lib/assets/fonts/tabler-icons-license.txt`. Wuffs is under `lib/third_party/wuffs/`, Apache-2.0
  or MIT.
