#include "launch/fbneo_setup.h"

#include "fs/xdg_dirs.h"

#include <fstream>
#include <string>

std::filesystem::path borne::fbneoConfigFile() { return dataHome() / "fbneo" / "config" / "fbneo.ini"; }

bool borne::writeFbneoConfig(const std::filesystem::path& configFile, const std::filesystem::path& romFolder, bool pads) {
  constexpr std::string_view kRomPath = "szAppRomPaths[0] ";
  const auto folder = configFile.parent_path();
  std::error_code error;
  std::filesystem::create_directories(folder / "games", error);

  std::string text;
  if (std::ifstream in(configFile); in) {
    std::string line;
    while (std::getline(in, line)) {
      if (!line.starts_with(kRomPath)) {
        text += line + '\n';
      }
    }
  }
  // FinalBurn Neo puts a slash between folder and file itself only when the folder ends with one.
  text += std::string(kRomPath) + (romFolder / "").string() + '\n';

  const auto temporary = std::filesystem::path(configFile).concat(".borne");
  {
    std::ofstream out(temporary, std::ios::trunc);
    out << text;
    if (!out) {
      return false;
    }
  }
  std::filesystem::rename(temporary, configFile, error);
  if (error) {
    return false;
  }

  const auto marker = folder / "borne-pads";
  const bool before = std::filesystem::exists(marker, error);
  if (before != pads) {
    for (const auto& entry : std::filesystem::directory_iterator(folder / "games", error)) {
      if (entry.path().extension() == ".ini") {
        std::filesystem::remove(entry.path(), error);
      }
    }
    if (pads) {
      std::ofstream{marker};
    } else {
      std::filesystem::remove(marker, error);
    }
  }
  return true;
}
