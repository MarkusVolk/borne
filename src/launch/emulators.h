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
  };

  // The command line that starts the game in its emulator; empty for a system nobody runs.
  std::vector<std::string> launchCommand(const Game& game, const LaunchOptions& options);

  // Where the emulators keep their configuration, as they look for it themselves.
  std::filesystem::path dolphinConfigFolder();
  std::filesystem::path edenConfigFile();
} // namespace borne
