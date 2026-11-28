#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  enum class Emulator : std::uint8_t { Dolphin, Eden, Snes9x, Mupen64Plus };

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
  };

  std::span<const System> systems();
  const System* findSystem(std::string_view id);
  // The folder a system's games are looked for in unless the settings name another: ~/Games/<id>.
  std::filesystem::path defaultFolder(const System& system);
  bool hasGameExtension(const System& system, const std::filesystem::path& file);
} // namespace borne
