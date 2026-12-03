foreach name : ['title', 'covers', 'scanner', 'emulators', 'settings', 'ini_file', 'pad_config', 'eden_setup', 'thumbnails', 'playstation', 'bios_setup', 'switch_tdb', 'fbneo']
  test(name, executable(name + '-test', name + '_test.cpp', dependencies: [library_dep]))
endforeach
