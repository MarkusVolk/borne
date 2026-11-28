foreach name : ['title', 'covers', 'scanner', 'emulators', 'settings', 'ini_file', 'pad_config']
  test(name, executable(name + '-test', name + '_test.cpp', dependencies: [library_dep]))
endforeach
