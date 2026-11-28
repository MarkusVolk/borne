#include "launch/emulators.h"

#include "fs/xdg_dirs.h"
#include "launch/pad_config.h"
#include "library/systems.h"

#include <glib.h>

std::vector<std::string> borne::launchCommand(const Game& game, const LaunchOptions& options) {
  const System* system = findSystem(game.system);
  if (!system) {
    return {};
  }
  switch (system->emulator) {
  case Emulator::Dolphin: {
    // -C only applies for this run; Dolphin's own settings stay as they are.
    std::vector<std::string> command{"dolphin-emu-nogui", "-C",
                                     options.fullscreen ? "Dolphin.Display.Fullscreen=True" : "Dolphin.Display.Fullscreen=False"};
    if (game.system == "gamecube") {
      for (auto& option : dolphinPadOptions(options.pads)) {
        command.push_back(std::move(option));
      }
    }
    command.emplace_back("-e");
    command.push_back(game.file.string());
    return command;
  }
  case Emulator::Eden: {
    std::vector<std::string> command{"eden-cli"};
    if (!options.edenConfig.empty()) {
      command.push_back("--config=" + options.edenConfig.string());
    }
    if (options.fullscreen) {
      command.emplace_back("-f");
    }
    command.push_back(game.file.string());
    return command;
  }
  case Emulator::Snes9x:
    // The SDL port always runs fullscreen and maps the gamepads itself; HQ4x makes the small
    // pictures look finer on a large display.
    return {"snes9x-sdl", "-filter", "hq4x", game.file.string()};
  }
  return {};
}

std::filesystem::path borne::dolphinConfigFolder() {
  // Dolphin keeps everything in ~/.dolphin-emu when that exists.
  const auto legacy = std::filesystem::path(g_get_home_dir()) / ".dolphin-emu";
  std::error_code error;
  if (std::filesystem::is_directory(legacy, error)) {
    return legacy / "Config";
  }
  return configHome() / "dolphin-emu";
}

std::filesystem::path borne::edenConfigFile() { return configHome() / "eden" / "sdl2-config.ini"; }
