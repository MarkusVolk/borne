#include "library/fbneo.h"

#include <fstream>
#include <sstream>
#include <vector>

namespace {
  std::string_view trimmed(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
      text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
      text.remove_suffix(1);
    }
    return text;
  }
} // namespace

borne::FbneoGames borne::parseFbneoGameList(std::string_view text) {
  // |name|status|full name|parent|year|company|hardware|remarks|
  FbneoGames games;
  while (!text.empty()) {
    const auto end = text.find('\n');
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (!line.starts_with('|')) {
      continue;
    }
    std::vector<std::string_view> columns;
    for (std::size_t from = 1, bar; (bar = line.find('|', from)) != std::string_view::npos; from = bar + 1) {
      columns.push_back(trimmed(line.substr(from, bar - from)));
    }
    if (columns.size() < 8 || columns[0] == "name" || games.contains(columns[0])) {
      continue;
    }
    const bool hidden = columns[1].contains("NW") || columns[7] == "BIOS only" || columns[7].starts_with("System -");
    games.emplace(std::string(columns[0]), FbneoGame{.title = std::string(columns[2]), .hidden = hidden});
  }
  return games;
}

const borne::FbneoGames& borne::fbneoGameList() {
  static const FbneoGames games = [] {
    std::ifstream in{std::filesystem::path(kFbneoGameList)};
    std::stringstream text;
    text << in.rdbuf();
    return parseFbneoGameList(text.str());
  }();
  return games;
}

std::string borne::fbneoRomset(std::string_view system, const std::filesystem::path& file) {
  return (system == "megadrive" ? "md_" : "") + file.stem().string();
}
