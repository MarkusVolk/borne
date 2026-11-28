#pragma once

#include <string>
#include <string_view>

namespace borne {
  // A readable title from a game's file name: the extension, the [tags] and the (groups) go, except
  // a (Disc N), which tells two discs of one game apart. Underscores become spaces.
  std::string titleFromFileName(std::string_view stem);
  // The 16 hex digit title ID in the [brackets] of a Switch file name, upper case; empty when there is none.
  std::string switchTitleId(std::string_view stem);
} // namespace borne
