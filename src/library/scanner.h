#pragma once

#include "library/game.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace borne {
  struct LibraryScan {
    std::vector<Game> games;
    std::vector<std::string> problems;
  };

  // Reads a disc's header: false when the file is no disc dolphin-tool knows.
  using DiscReader = std::function<bool(const std::filesystem::path& file, Game& game)>;

  // The games in each folder of `folders`, by system ID, and its subfolders, sorted by title, and the PS3 games installed
  // in `installedPs3`, RPCS3's dev_hdd0/game. Files the cache knows with the same size and time are
  // taken from it; the others are read, and the cache is written anew. Hidden files, the covers folder,
  // Switch updates and add-ons and PS3 game data are left out.
  LibraryScan scanLibrary(
      const std::map<std::string, std::filesystem::path>& folders, const std::filesystem::path& cacheFile, const DiscReader& readDisc,
      const std::filesystem::path& installedPs3 = {}
  );

  // dolphin-tool header -j for one file, run as a child process.
  bool readDiscWithDolphinTool(const std::filesystem::path& file, Game& game);
  // The fields of dolphin-tool's JSON that a game keeps; false when the text is no such JSON.
  bool parseDolphinHeader(const std::string& json, Game& game);
} // namespace borne
