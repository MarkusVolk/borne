#pragma once

#include <filesystem>

namespace borne {
  // FinalBurn Neo's settings, as SDL keeps them: fbneo/config/fbneo.ini in the data folder.
  std::filesystem::path fbneoConfigFile();

  // Points FinalBurn Neo's first ROM folder at `romFolder` in fbneo.ini, leaving its other lines as
  // they are. When the game is played with pads where it was played without, or the other way, the
  // games' own input settings go, so the next start maps the controls afresh.
  bool writeFbneoConfig(const std::filesystem::path& configFile, const std::filesystem::path& romFolder, bool pads);
} // namespace borne
