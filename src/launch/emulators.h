#pragma once

#include "library/game.h"

#include <string>
#include <vector>

namespace borne {
  struct LaunchOptions {
    bool fullscreen = true;
  };

  // The command line that starts the game in its emulator; empty for a system nobody runs.
  std::vector<std::string> launchCommand(const Game& game, const LaunchOptions& options);
} // namespace borne
