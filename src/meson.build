app_sources = files(
  'app/application.cpp',
  'app/instance_service.cpp',
  'app/launcher_window.cpp',
  'app/main_loop.cpp',
  'app/palette_watcher.cpp',
  'event_loop/glib_poll_source.cpp',
  'fs/directory_watch.cpp',
  'input/gamepads.cpp',
  'launch/game_process.cpp',
  'main.cpp',
  'net/cover_store.cpp',
  'net/http_client.cpp',
  'platform/desktop_integration.cpp',
  'platform/launch_activation.cpp',
  'ui/game_tile.cpp',
  'ui/palette_file.cpp',
)

executable('borne',
  app_sources + protocol_sources + protocol_headers + [build_info],
  include_directories: src_inc,
  dependencies: [
    library_dep, sdl3, curl, noctalia_ui_dep, noctalia_ui_codecs_dep, gio, gio_unix, tomlplusplus,
    dependency('wayland-client'), dependency('wayland-cursor'), dependency('threads'),
  ],
  install: true,
)
