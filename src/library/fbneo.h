#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace borne {
  // The list of games FinalBurn Neo installs.
  inline constexpr std::string_view kFbneoGameList = "/usr/share/fbneo/gamelist.txt";

  // A game of that list: its full name, and whether it is better left out of the library (not
  // working, a BIOS only, or a system's own program).
  struct FbneoGame {
    std::string title;
    bool hidden = false;
  };
  using FbneoGames = std::map<std::string, FbneoGame, std::less<>>;

  // The games of the list's table, by romset name. The first line of a name counts.
  FbneoGames parseFbneoGameList(std::string_view text);
  // The installed list, read once; empty without FinalBurn Neo.
  const FbneoGames& fbneoGameList();

  // The romset FinalBurn Neo starts a game file as: its name without the extension, with md_ in
  // front for a Mega Drive game.
  std::string fbneoRomset(std::string_view system, const std::filesystem::path& file);
} // namespace borne
