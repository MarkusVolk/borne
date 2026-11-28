#include "launch/emulators.h"

#include "library/systems.h"

std::vector<std::string> borne::launchCommand(const Game& game, const LaunchOptions& options) {
  const System* system = findSystem(game.system);
  if (!system) {
    return {};
  }
  switch (system->emulator) {
  case Emulator::Dolphin:
    // -C only applies for this run; Dolphin's own settings stay as they are.
    return {"dolphin-emu-nogui", "-C", options.fullscreen ? "Dolphin.Display.Fullscreen=True" : "Dolphin.Display.Fullscreen=False",
            "-e", game.file.string()};
  case Emulator::Eden: {
    std::vector<std::string> command{"eden-cli"};
    if (options.fullscreen) {
      command.emplace_back("-f");
    }
    command.push_back(game.file.string());
    return command;
  }
  }
  return {};
}
