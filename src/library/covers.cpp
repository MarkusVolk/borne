#include "library/covers.h"

#include "library/systems.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <utility>

namespace {
  constexpr std::array<std::string_view, 4> kPictureExtensions{".png", ".jpg", ".jpeg", ".webp"};

  constexpr std::array<std::pair<std::string_view, std::string_view>, 11> kCountryCodes{{
      {"Japan", "JA"},
      {"Taiwan", "ZH"},
      {"Korea", "KO"},
      {"USA", "US"},
      {"Australia", "AU"},
      {"Germany", "DE"},
      {"France", "FR"},
      {"Spain", "ES"},
      {"Italy", "IT"},
      {"Netherlands", "NL"},
      {"Russia", "RU"},
  }};

  // The languages GameTDB keeps European covers in besides English.
  constexpr std::array<std::pair<std::string_view, std::string_view>, 5> kEuropeanLanguages{{
      {"de", "DE"},
      {"fr", "FR"},
      {"es", "ES"},
      {"it", "IT"},
      {"nl", "NL"},
  }};

  std::filesystem::path firstPicture(const std::filesystem::path& base) {
    for (const auto extension : kPictureExtensions) {
      std::filesystem::path candidate = base;
      candidate += extension;
      std::error_code error;
      if (std::filesystem::is_regular_file(candidate, error)) {
        return candidate;
      }
    }
    return {};
  }
} // namespace

std::filesystem::path borne::ownCover(const Game& game, const std::filesystem::path& folder) {
  const auto stem = game.file.stem();
  if (auto found = firstPicture(folder / "covers" / stem); !found.empty()) {
    return found;
  }
  if (auto found = firstPicture(game.file.parent_path() / stem); !found.empty()) {
    return found;
  }
  // PCSX2 names covers after the serial.
  return game.gameId.empty() ? std::filesystem::path() : firstPicture(folder / "covers" / game.gameId);
}

std::vector<std::string> borne::gameTdbUrls(const Game& game, std::string_view language) {
  // GameTDB has the discs of Dolphin's consoles only.
  const System* system = findSystem(game.system);
  if (!system || system->emulator != Emulator::Dolphin || game.gameId.size() < 4) {
    return {};
  }
  std::vector<std::string_view> codes;
  const auto add = [&codes](std::string_view code) {
    if (!std::ranges::contains(codes, code)) {
      codes.push_back(code);
    }
  };
  if (const auto found = std::ranges::find(kCountryCodes, game.country, &std::pair<std::string_view, std::string_view>::first);
      found != kCountryCodes.end()) {
    // Taiwanese discs share Japan's region; their ID ends in W.
    add(found->second == "JA" && game.gameId[3] == 'W' ? std::string_view("ZH") : found->second);
  } else if (const auto own = gameTdbLanguage(language); !own.empty()) {
    add(own);
  }
  add("EN");
  add("US");
  std::vector<std::string> urls;
  for (const auto code : codes) {
    urls.push_back(std::format("https://art.gametdb.com/wii/cover/{}/{}.png", code, game.gameId));
  }
  return urls;
}

std::string_view borne::gameTdbLanguage(std::string_view language) {
  const auto own = std::ranges::find(kEuropeanLanguages, language, &std::pair<std::string_view, std::string_view>::first);
  return own == kEuropeanLanguages.end() ? std::string_view() : own->second;
}

std::string borne::desktopLanguage() {
  for (const char* variable : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
    const char* value = std::getenv(variable);
    if (value && *value && std::string_view(value) != "C" && std::string_view(value) != "POSIX") {
      std::string language(std::string_view(value).substr(0, 2));
      std::ranges::transform(language, language.begin(), [](unsigned char c) { return static_cast<char>(c | 0x20); });
      return language;
    }
  }
  return {};
}
