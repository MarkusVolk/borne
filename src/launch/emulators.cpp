#include "launch/emulators.h"

#include "fs/xdg_dirs.h"
#include "launch/pad_config.h"
#include "library/systems.h"

#include <format>
#include <glib.h>

std::vector<std::string> borne::launchCommand(const Game& game, const LaunchOptions& options) {
  const System* system = findSystem(game.system);
  if (!system) {
    return {};
  }
  switch (system->emulator) {
  case Emulator::Dolphin: {
    // -C only applies for this run; Dolphin's own settings stay as they are.
    // The pads keep working when another window takes the focus.
    std::vector<std::string> command{"dolphin-emu-nogui", "-C",
                                     options.fullscreen ? "Dolphin.Display.Fullscreen=True" : "Dolphin.Display.Fullscreen=False", "-C",
                                     "Dolphin.Input.BackgroundInput=True"};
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
  case Emulator::Mupen64Plus: {
    // GLideN64 follows the window when it changes its size. Glide64mk2 keeps the size it starts
    // with, the display's when fullscreen, in 4:3 between black bars. The SDL input plugin knows
    // common gamepads by their names.
    std::vector<std::string> command{"mupen64plus", options.fullscreen ? "--fullscreen" : "--windowed", "--nosaveoptions"};
    if (options.fullscreen && options.screenWidth > 0 && options.screenHeight > 0) {
      command.emplace_back("--resolution");
      command.push_back(std::format("{}x{}", options.screenWidth, options.screenHeight));
    }
    if (options.gliden64) {
      command.emplace_back("--gfx");
      command.emplace_back("mupen64plus-video-GLideN64.so");
    } else {
      for (const char* argument : {"--set", "Video-Glide64mk2[aspect]=0", "--gfx", "mupen64plus-video-glide64mk2.so"}) {
        command.emplace_back(argument);
      }
    }
    command.push_back(game.file.string());
    return command;
  }
  case Emulator::Rpcs3: {
    // It boots a disc folder, a disc image and an installed game's folder alike.
    std::vector<std::string> command{"rpcs3-nogui"};
    if (options.fullscreen) {
      command.emplace_back("--fullscreen");
    }
    if (!options.rpcs3InputConfig.empty()) {
      command.emplace_back("--input-config");
      command.push_back(options.rpcs3InputConfig);
    }
    command.push_back(game.file.string());
    return command;
  }
  case Emulator::Fbneo: {
    // It finds the romset in the folder Borne writes into fbneo.ini; -fullscreen also keeps it from
    // saving its settings over that.
    std::vector<std::string> command{"fbneo"};
    if (options.fullscreen) {
      command.emplace_back("-fullscreen");
    }
    if (options.pads > 0) {
      command.emplace_back("-joy");
    }
    command.push_back(game.gameId);
    return command;
  }
  case Emulator::Flycast:
    // -config only applies for this run; Flycast maps SDL's gamepads itself.
    return {"flycast", "-config", options.fullscreen ? "window:fullscreen=yes" : "window:fullscreen=no", game.file.string()};
  case Emulator::ShadPS4:
    // It maps SDL's gamepads itself, the DualSense with its touchpad and light bar.
    return {"shadps4", "--fullscreen", options.fullscreen ? "true" : "false", (game.file / "eboot.bin").string()};
  case Emulator::Mednafen:
    return {"mednafen", "-video.fs", options.fullscreen ? "1" : "0", game.file.string()};
  case Emulator::Mgba: {
    // It maps SDL's gamepads itself; Escape quits. A window would have the GBA's own 240x160 pixels.
    // The OpenGL renderer draws rotated and scaled layers at four times that; mGBA without it ignores both.
    // Without the lock its SDL frontend stretches the picture to the screen.
    return {"mgba", options.fullscreen ? "-f" : "-4", "-C", "lockAspectRatio=1", "-C", "hwaccelVideo=1", "-C", "videoScale=4", game.file.string()};
  }
  case Emulator::GooseStation:
    // It picks the BIOS for the game's region from its own folder, and ends when the game is shut down.
    return {"goosestation-nogui", options.fullscreen ? "-fullscreen" : "-nofullscreen", "--", game.file.string()};
  case Emulator::Pcsx2: {
    // The settings, BIOS and memory cards are those of pcsx2-qt; a controller gets the first pad.
    std::vector<std::string> command{"pcsx2-nogui"};
    if (options.fullscreen) {
      command.emplace_back("--fullscreen");
    }
    command.push_back(game.file.string());
    return command;
  }
  case Emulator::Ppsspp: {
    // As Neutrino starts it; PPSSPP maps SDL's gamepads itself, and "Exit" in its pause menu ends it.
    std::vector<std::string> command{"PPSSPPSDL"};
    if (options.fullscreen) {
      command.emplace_back("--fullscreen");
    }
    command.emplace_back("--pause-menu-exit");
    command.push_back(game.file.string());
    return command;
  }
  }
  return {};
}

std::filesystem::path borne::mednafenConfigFile() { return std::filesystem::path(g_get_home_dir()) / ".mednafen" / "mednafen.cfg"; }

std::filesystem::path borne::goosestationDataFolder() {
  // As GooseStation looks for it: in $XDG_CONFIG_HOME when that is set, else in ~/.local/share.
  const char* configHome = g_getenv("XDG_CONFIG_HOME");
  if (configHome && g_path_is_absolute(configHome)) {
    return std::filesystem::path(configHome) / "goosestation";
  }
  return std::filesystem::path(g_get_home_dir()) / ".local" / "share" / "goosestation";
}

bool borne::hasGliden64() {
  std::error_code error;
  for (const char* folder : {"/usr/lib/mupen64plus", "/usr/lib64/mupen64plus", "/usr/local/lib/mupen64plus"}) {
    if (std::filesystem::exists(std::filesystem::path(folder) / "mupen64plus-video-GLideN64.so", error)) {
      return true;
    }
  }
  return false;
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

std::filesystem::path borne::rpcs3ConfigFolder() { return configHome() / "rpcs3"; }
