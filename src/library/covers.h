#pragma once

#include "library/game.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  // A picture of the user's for the game: <folder>/covers/<file name without extension>, the game's
  // own file name, or <folder>/covers/<game ID> as PCSX2 keeps them, with a picture extension, PNG,
  // JPEG or WebP. Empty when there is none.
  std::filesystem::path ownCover(const Game& game, const std::filesystem::path& folder);

  // GameTDB's cover addresses for a disc, the best match first: the disc's country, then for discs of
  // all Europe the language of the desktop, then English and American covers. Empty without a game ID
  // and for systems GameTDB does not cover.
  std::vector<std::string> gameTdbUrls(const Game& game, std::string_view language);

  // GameTDB's region code for the European covers in a desktop language, DE for de; empty for
  // English and the languages GameTDB keeps none in.
  std::string_view gameTdbLanguage(std::string_view language);

  // The two-letter language of the desktop from LC_ALL, LC_MESSAGES or LANG, lower case.
  std::string desktopLanguage();
} // namespace borne
