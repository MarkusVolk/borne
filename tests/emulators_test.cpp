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
             "dolphin-emu-nogui", "-C", "Dolphin.Display.Fullscreen=True", "-C", "Dolphin.Input.BackgroundInput=True", "-C", "Dolphin.Core.SIDevice0=6", "-C",
             "Dolphin.Core.SIDevice1=6", "-C", "Dolphin.Core.SIDevice2=0", "-C", "Dolphin.Core.SIDevice3=0", "-e", "/games/a b.iso"}));
  command = launchCommand(game("wii", "/w.wbfs"), {.fullscreen = false, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"dolphin-emu-nogui", "-C", "Dolphin.Display.Fullscreen=False", "-C", "Dolphin.Input.BackgroundInput=True", "-e", "/w.wbfs"}));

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
  command = launchCommand(game("n64", "/m.z64"), {.fullscreen = false, .pads = 1, .edenConfig = {}, .gliden64 = true});
  CHECK((command == std::vector<std::string>{"mupen64plus", "--windowed", "--nosaveoptions", "--gfx", "mupen64plus-video-GLideN64.so", "/m.z64"}));

  command = launchCommand(game("ps3", "/p/Genji"), {.fullscreen = true, .pads = 1, .edenConfig = {}, .rpcs3InputConfig = "Borne"});
  CHECK((command == std::vector<std::string>{"rpcs3-nogui", "--fullscreen", "--input-config", "Borne", "/p/Genji"}));
  command = launchCommand(game("ps3", "/p/d.iso"), {.fullscreen = false, .pads = 0, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"rpcs3-nogui", "/p/d.iso"}));

  command = launchCommand(game("psp", "/u/d.iso"), {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"PPSSPPSDL", "--fullscreen", "--pause-menu-exit", "/u/d.iso"}));

  command = launchCommand(game("ps2", "/d/c.bin"), {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"pcsx2-nogui", "--fullscreen", "/d/c.bin"}));

  command = launchCommand(game("psx", "/d/-c.cue"), {.fullscreen = false, .pads = 0, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"goosestation-nogui", "-nofullscreen", "--", "/d/-c.cue"}));

  Game arcade = game("arcade", "/r/mslug.zip");
  arcade.gameId = "mslug";
  command = launchCommand(arcade, {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"fbneo", "-fullscreen", "-joy", "mslug"}));
  command = launchCommand(arcade, {.fullscreen = false, .pads = 0, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"fbneo", "mslug"}));

  command = launchCommand(game("megadrive", "/m/Sonic.gen"), {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"mednafen", "-video.fs", "1", "/m/Sonic.gen"}));

  command = launchCommand(game("gba", "/g/Golden Sun.gba"), {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"mgba", "-f", "-C", "lockAspectRatio=1", "-C", "hwaccelVideo=1", "-C", "videoScale=4", "/g/Golden Sun.gba"}));
  command = launchCommand(game("gba", "/g/Golden Sun.gba"), {.fullscreen = false, .pads = 0, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"mgba", "-4", "-C", "lockAspectRatio=1", "-C", "hwaccelVideo=1", "-C", "videoScale=4", "/g/Golden Sun.gba"}));

  command = launchCommand(game("dreamcast", "/d/Crazy Taxi.gdi"), {.fullscreen = false, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"flycast", "-config", "window:fullscreen=no", "/d/Crazy Taxi.gdi"}));

  command = launchCommand(game("ps4", "/g/CUSA00001"), {.fullscreen = true, .pads = 1, .edenConfig = {}});
  CHECK((command == std::vector<std::string>{"shadps4", "--fullscreen", "true", "/g/CUSA00001/eboot.bin"}));

  CHECK(launchCommand(game("atari", "/x"), {}).empty());
  return 0;
}
