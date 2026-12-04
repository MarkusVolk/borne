#pragma once

#include "library/game.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace borne {
  struct LaunchOptions {
    bool fullscreen = true;
    // The gamepads Borne mapped for the game.
    std::size_t pads = 0;
    // eden-cli's configuration file, which holds the mapping.
    std::filesystem::path edenConfig;
    // The name of RPCS3's input configuration with the mapping; empty for its own.
    std::string rpcs3InputConfig{};
    // The size of the display in pixels, for emulators that draw at a size they are given; 0 when unknown.
    int screenWidth = 0;
    int screenHeight = 0;
    // Mupen64Plus draws with GLideN64 rather than Glide64mk2.
    bool gliden64 = false;
  };

  // The command line that starts the game in its emulator; empty for a system nobody runs.
  std::vector<std::string> launchCommand(const Game& game, const LaunchOptions& options);

  // Whether Mupen64Plus has the GLideN64 plugin, which follows the size of its window.
  bool hasGliden64();

  // Where the emulators keep their configuration, as they look for it themselves.
  std::filesystem::path dolphinConfigFolder();
  std::filesystem::path edenConfigFile();
  // RPCS3's folder with its settings and the PS3's drives, dev_flash and dev_hdd0.
  std::filesystem::path rpcs3ConfigFolder();
  std::filesystem::path mednafenConfigFile();
  // GooseStation's folder with settings.ini, its BIOS images, memory cards and save states.
  std::filesystem::path goosestationDataFolder();
} // namespace borne
