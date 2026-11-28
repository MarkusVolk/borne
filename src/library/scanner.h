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

  // The games in each system's folder and its subfolders, sorted by title. Files the cache knows with
  // the same size and time are taken from it; the others are read, and the cache is written anew.
  // Hidden files, the covers folder and Switch updates and add-ons are left out.
  LibraryScan scanLibrary(
      const std::map<std::string, std::filesystem::path>& folders, const std::filesystem::path& cacheFile, const DiscReader& readDisc
  );

  // dolphin-tool header -j for one file, run as a child process.
  bool readDiscWithDolphinTool(const std::filesystem::path& file, Game& game);
  // The fields of dolphin-tool's JSON that a game keeps; false when the text is no such JSON.
  bool parseDolphinHeader(const std::string& json, Game& game);
} // namespace borne
