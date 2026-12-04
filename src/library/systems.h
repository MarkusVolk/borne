#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  enum class Emulator : std::uint8_t { Dolphin, Eden, Snes9x, Mupen64Plus, Rpcs3, Ppsspp, Pcsx2, GooseStation, Fbneo, ShadPS4, Flycast, Mednafen, Mgba };

  // A console whose games live in one folder and start in one emulator.
  struct System {
    std::string_view id;
    std::string_view title;
    std::string_view glyph;
    Emulator emulator;
    // Lower case, with the dot.
    std::span<const std::string_view> extensions;
    // The libretro-thumbnails collection with the system's covers; empty when it has none.
    std::string_view thumbnails = {};
    // A folder can be a game as well: a PS3 disc copied with its PS3_GAME folder, a PS4 game with its eboot.bin.
    bool discFolders = false;
  };

  // Every system Borne knows.
  std::span<const System> allSystems();
  // The systems whose emulator is installed, which Borne shows and scans.
  std::span<const System> systems();
  // The program a system's games start in, as it is looked for on PATH.
  std::string_view emulatorProgram(Emulator emulator);
  const System* findSystem(std::string_view id);
  // The folder a system's games are looked for in unless the settings name another: ~/Games/<id>.
  std::filesystem::path defaultFolder(const System& system);
  bool hasGameExtension(const System& system, const std::filesystem::path& file);
} // namespace borne
