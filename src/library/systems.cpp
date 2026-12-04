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
  constexpr std::array<std::string_view, 3> kGbaFiles{".gba", ".zip", ".7z"};
  constexpr std::array<std::string_view, 1> kPs3Files{".iso"};
  constexpr std::array<std::string_view, 3> kPspFiles{".iso", ".cso", ".chd"};
  // A .cue is no PCSX2 image; the .bin it names is.
  // A .bin with a cue sheet is started through the sheet.
  constexpr std::array<std::string_view, 7> kPsxFiles{".cue", ".chd", ".m3u", ".iso", ".ecm", ".mds", ".pbp"};
  // Flycast's discs: GD-ROM sheets with their tracks, CHD and DiscJuggler images.
  constexpr std::array<std::string_view, 3> kDreamcastFiles{".gdi", ".chd", ".cdi"};
  // What Mednafen opens as a Mega Drive cartridge.
  constexpr std::array<std::string_view, 5> kMegaDriveFiles{".md", ".gen", ".smd", ".bin", ".zip"};
  // FinalBurn Neo's romsets.
  constexpr std::array<std::string_view, 2> kRomsets{".zip", ".7z"};
  constexpr std::array<std::string_view, 6> kPs2Files{".iso", ".bin", ".chd", ".cso", ".zso", ".gz"};

  constexpr std::array<borne::System, 14> kSystems{{
      {.id = "arcade",
       .title = "Arcade",
       .glyph = "pacman",
       .emulator = borne::Emulator::Fbneo,
       .extensions = kRomsets,
       .thumbnails = "FBNeo_-_Arcade_Games"},
      {.id = "megadrive",
       .title = "Mega Drive",
       .glyph = "device-gamepad-3-filled",
       .emulator = borne::Emulator::Mednafen,
       .extensions = kMegaDriveFiles,
       .thumbnails = "Sega_-_Mega_Drive_-_Genesis"},
      {.id = "dreamcast",
       .title = "Dreamcast",
       .glyph = "spiral",
       .emulator = borne::Emulator::Flycast,
       .extensions = kDreamcastFiles,
       .thumbnails = "Sega_-_Dreamcast"},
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
      {.id = "gba",
       .title = "GBA",
       .glyph = "device-mobile-rotated",
       .emulator = borne::Emulator::Mgba,
       .extensions = kGbaFiles,
       .thumbnails = "Nintendo_-_Game_Boy_Advance"},
      {.id = "gamecube", .title = "GameCube", .glyph = "device-gamepad-2", .emulator = borne::Emulator::Dolphin, .extensions = kDiscs},
      {.id = "wii", .title = "Wii", .glyph = "device-remote", .emulator = borne::Emulator::Dolphin, .extensions = kWiiFiles},
      {.id = "switch", .title = "Switch", .glyph = "device-nintendo", .emulator = borne::Emulator::Eden, .extensions = kSwitchFiles},
      {.id = "psx",
       .title = "PS1",
       .glyph = "playstation-square",
       .emulator = borne::Emulator::GooseStation,
       .extensions = kPsxFiles,
       .thumbnails = "Sony_-_PlayStation"},
      {.id = "ps2",
       .title = "PS2",
       .glyph = "playstation-x",
       .emulator = borne::Emulator::Pcsx2,
       .extensions = kPs2Files,
       .thumbnails = "Sony_-_PlayStation_2"},
      {.id = "ps3",
       .title = "PS3",
       .glyph = "playstation-triangle",
       .emulator = borne::Emulator::Rpcs3,
       .extensions = kPs3Files,
       .thumbnails = "Sony_-_PlayStation_3",
       .discFolders = true},
      {.id = "ps4",
       .title = "PS4",
       .glyph = "square-rounded-number-4",
       .emulator = borne::Emulator::ShadPS4,
       .extensions = {},
       .thumbnails = "Sony_-_PlayStation_4",
       .discFolders = true},
      {.id = "psp",
       .title = "PSP",
       .glyph = "playstation-circle",
       .emulator = borne::Emulator::Ppsspp,
       .extensions = kPspFiles,
       .thumbnails = "Sony_-_PlayStation_Portable"},
  }};
} // namespace

std::span<const borne::System> borne::allSystems() { return kSystems; }

std::span<const borne::System> borne::systems() {
  static const std::vector<System> installed = [] {
    std::vector<System> found;
    for (const auto& system : kSystems) {
      if (char* program = g_find_program_in_path(std::string(emulatorProgram(system.emulator)).c_str())) {
        g_free(program);
        found.push_back(system);
      }
    }
    return found;
  }();
  return installed;
}

std::string_view borne::emulatorProgram(Emulator emulator) {
  switch (emulator) {
  case Emulator::Dolphin: return "dolphin-emu-nogui";
  case Emulator::Eden: return "eden-cli";
  case Emulator::Snes9x: return "snes9x-sdl";
  case Emulator::Mupen64Plus: return "mupen64plus";
  case Emulator::Rpcs3: return "rpcs3-nogui";
  case Emulator::Ppsspp: return "PPSSPPSDL";
  case Emulator::Pcsx2: return "pcsx2-nogui";
  case Emulator::GooseStation: return "goosestation-nogui";
  case Emulator::Fbneo: return "fbneo";
  case Emulator::ShadPS4: return "shadps4";
  case Emulator::Flycast: return "flycast";
  case Emulator::Mednafen: return "mednafen";
  case Emulator::Mgba: return "mgba";
  }
  return {};
}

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
