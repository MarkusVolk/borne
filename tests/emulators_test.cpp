#include "check.h"
#include "launch/emulators.h"

using borne::Game;
using borne::launchCommand;

int main() {
  const Game cube{.system = "gamecube", .file = "/games/a b.iso"};
  auto command = launchCommand(cube, {.fullscreen = true});
  CHECK((command == std::vector<std::string>{"dolphin-emu-nogui", "-C", "Dolphin.Display.Fullscreen=True", "-e", "/games/a b.iso"}));
  command = launchCommand(Game{.system = "wii", .file = "/w.wbfs"}, {.fullscreen = false});
  CHECK(command.size() == 5 && command[2] == "Dolphin.Display.Fullscreen=False");

  command = launchCommand(Game{.system = "switch", .file = "/s.nsp"}, {.fullscreen = true});
  CHECK((command == std::vector<std::string>{"eden-cli", "-f", "/s.nsp"}));
  command = launchCommand(Game{.system = "switch", .file = "/s.nsp"}, {.fullscreen = false});
  CHECK((command == std::vector<std::string>{"eden-cli", "/s.nsp"}));

  CHECK(launchCommand(Game{.system = "atari", .file = "/x"}, {}).empty());
  return 0;
}
