#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace borne {
  struct Game {
    std::string system;
    std::filesystem::path file;
    std::string title;
    // The disc's game ID for Dolphin, the title ID for Switch files that name it; may be empty.
    std::string gameId;
    // Where the disc was sold, in dolphin-tool's English country names.
    std::string country;
    std::uintmax_t size = 0;
    std::int64_t modified = 0;
  };
} // namespace borne
