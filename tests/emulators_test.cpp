#include "check.h"
#include "launch/emulators.h"

using borne::Game;
using borne::launchCommand;

namespace {
  Game game(std::string system, std::string file) {
    Game result;
    result.system = std::move(system);
    result.file = std::move(file);
    return result;
  }
} // namespace

int main() {
  auto command = launchCommand(game("gamecube", "/games/a b.iso"), {.fullscreen = true, .pads = 2, .edenConfig = {}, .screenWidth = 0, .screenHeight = 0});
  CHECK((command == std::vector<std::string>{
             "dolphin-emu-nogui", "-C", "Dolphin.Display.Fullscreen=True", "-C", "Dolphin.Core.SIDevice0=6", "-C",
             "Dolphin.Core.SIDevice1=6", "-C", "Dolphin.Core.SIDevice2=0", "-C", "Dolphin.Core.SIDevice3=0", "-e", "/games/a b.iso"}));
  command = launchCommand(game("wii", "/w.wbfs"), {.fullscreen = false, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"dolphin-emu-nogui", "-C", "Dolphin.Display.Fullscreen=False", "-e", "/w.wbfs"}));

  command = launchCommand(game("switch", "/s.nsp"), {.fullscreen = true, .pads = 0, .edenConfig = "/c/sdl2-config.ini"});
  CHECK((command == std::vector<std::string>{"eden-cli", "--config=/c/sdl2-config.ini", "-f", "/s.nsp"}));
  command = launchCommand(game("switch", "/s.nsp"), {.fullscreen = false, .pads = 0, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"eden-cli", "/s.nsp"}));

  command = launchCommand(game("snes", "/s.sfc"), {.fullscreen = false, .pads = 2, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"snes9x-sdl", "-filter", "hq4x", "/s.sfc"}));

  command = launchCommand(game("n64", "/m.z64"), {.fullscreen = true, .pads = 1, .edenConfig = {}, .screenWidth = 3440, .screenHeight = 1440});
  CHECK((command == std::vector<std::string>{"mupen64plus", "--fullscreen", "--nosaveoptions", "--resolution", "3440x1440", "--set",
                                             "Video-Glide64mk2[aspect]=0", "--gfx", "mupen64plus-video-glide64mk2.so", "/m.z64"}));
  command = launchCommand(game("n64", "/m.z64"), {.fullscreen = false, .pads = 1, .edenConfig = {}, .screenWidth = 3440, .screenHeight = 1440});
  CHECK(command[1] == "--windowed" && command[3] == "--set");

  CHECK(launchCommand(game("atari", "/x"), {}).empty());
  return 0;
}
