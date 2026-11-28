#include "library/systems.h"

#include <algorithm>
#include <array>
#include <glib.h>

namespace {
  // What Dolphin's game list takes, without the homebrew formats.
  constexpr std::array<std::string_view, 9> kDiscs{".iso", ".gcm", ".gcz", ".ciso", ".rvz", ".wia", ".wbfs", ".nfs", ".tgc"};
  constexpr std::array<std::string_view, 10> kWiiFiles{".iso", ".gcm", ".gcz", ".ciso", ".rvz", ".wia", ".wbfs", ".nfs", ".tgc", ".wad"};
  constexpr std::array<std::string_view, 4> kSwitchFiles{".nsp", ".xci", ".nca", ".nro"};
  constexpr std::array<std::string_view, 5> kSnesFiles{".sfc", ".smc", ".fig", ".swc", ".zip"};
  constexpr std::array<std::string_view, 3> kN64Files{".z64", ".n64", ".v64"};

  constexpr std::array<borne::System, 5> kSystems{{
      {.id = "gamecube", .title = "GameCube", .glyph = "device-gamepad-2", .emulator = borne::Emulator::Dolphin, .extensions = kDiscs},
      {.id = "wii", .title = "Wii", .glyph = "device-remote", .emulator = borne::Emulator::Dolphin, .extensions = kWiiFiles},
      {.id = "switch", .title = "Switch", .glyph = "device-nintendo", .emulator = borne::Emulator::Eden, .extensions = kSwitchFiles},
      {.id = "snes",
       .title = "SNES",
       .glyph = "device-gamepad",
       .emulator = borne::Emulator::Snes9x,
       .extensions = kSnesFiles,
       .thumbnails = "Nintendo_-_Super_Nintendo_Entertainment_System"},
      {.id = "n64",
       .title = "N64",
       .glyph = "device-gamepad-3",
       .emulator = borne::Emulator::Mupen64Plus,
       .extensions = kN64Files,
       .thumbnails = "Nintendo_-_Nintendo_64"},
  }};
} // namespace

std::span<const borne::System> borne::systems() { return kSystems; }

const borne::System* borne::findSystem(std::string_view id) {
  const auto found = std::ranges::find(kSystems, id, &System::id);
  return found == kSystems.end() ? nullptr : &*found;
}

std::filesystem::path borne::defaultFolder(const System& system) {
  return std::filesystem::path(g_get_home_dir()) / "Games" / system.id;
}

bool borne::hasGameExtension(const System& system, const std::filesystem::path& file) {
  std::string extension = file.extension().string();
  std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(c)); });
  return std::ranges::contains(system.extensions, extension);
}
