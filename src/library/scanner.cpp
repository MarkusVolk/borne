#include "library/scanner.h"

#include "library/fbneo.h"
#include "library/playstation.h"
#include "library/systems.h"
#include "library/title.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <glib.h>
#include <nlohmann/json.hpp>
#include <unordered_map>

namespace {
  constexpr int kCacheVersion = 1;

  std::int64_t modifiedOf(const std::filesystem::directory_entry& entry) {
    std::error_code error;
    const auto time = entry.last_write_time(error);
    return error ? 0 : std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count();
  }

  std::unordered_map<std::string, borne::Game> readCache(const std::filesystem::path& file) {
    std::unordered_map<std::string, borne::Game> games;
    std::ifstream in(file);
    if (!in) {
      return games;
    }
    const auto json = nlohmann::json::parse(in, nullptr, false);
    if (!json.is_object() || json.value("version", 0) != kCacheVersion || !json.contains("games") || !json["games"].is_array()) {
      return games;
    }
    for (const auto& item : json["games"]) {
      if (!item.is_object()) {
        continue;
      }
      borne::Game game;
      game.system = item.value("system", "");
      game.file = item.value("file", "");
      game.title = item.value("title", "");
      game.gameId = item.value("game_id", "");
      game.country = item.value("country", "");
      game.size = item.value("size", std::uintmax_t{0});
      game.modified = item.value("modified", std::int64_t{0});
      if (!game.file.empty()) {
        games.emplace(game.file.string(), std::move(game));
      }
    }
    return games;
  }

  void writeCache(const std::filesystem::path& file, const std::vector<borne::Game>& games) {
    nlohmann::json list = nlohmann::json::array();
    for (const auto& game : games) {
      list.push_back({
          {"system", game.system},
          {"file", game.file.string()},
          {"title", game.title},
          {"game_id", game.gameId},
          {"country", game.country},
          {"size", game.size},
          {"modified", game.modified},
      });
    }
    const nlohmann::json json{{"version", kCacheVersion}, {"games", std::move(list)}};
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    const std::string text = json.dump(1);
    g_file_set_contents(file.c_str(), text.c_str(), static_cast<gssize>(text.size()), nullptr);
  }

  // Updates (…800) and add-ons (…001 and up) carry the title ID of the game with other last digits.
  bool isSwitchAddition(const std::string& titleId) { return titleId.size() == 16 && !titleId.ends_with("000"); }

  using Cache = std::unordered_map<std::string, borne::Game>;

  // The cache's game when it was read from the same file, unchanged since.
  const borne::Game* cached(const Cache& cache, const borne::Game& game) {
    const auto known = cache.find(game.file.string());
    return known != cache.end() && known->second.size == game.size && known->second.modified == game.modified &&
                   known->second.system == game.system
               ? &known->second
               : nullptr;
  }

  // A folder game stands for its PARAM.SFO: when that changes, the game is read again.
  void stampWith(borne::Game& game, const std::filesystem::path& sfo) {
    std::error_code error;
    const std::filesystem::directory_entry entry(sfo, error);
    game.size = error ? 0 : entry.file_size(error);
    game.modified = modifiedOf(entry);
  }

  void takeTitle(borne::Game& game, const borne::PsfTitle& title) {
    if (!title.title.empty()) {
      game.title = title.title;
    }
    game.gameId = title.titleId;
  }

  // The games installed from packages; updates and other game data share the folder.
  void scanInstalledPs3(const std::filesystem::path& folder, const Cache& cache, borne::LibraryScan& scan) {
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, std::filesystem::directory_options::skip_permission_denied, error)) {
      const auto sfo = entry.path() / "PARAM.SFO";
      if (!entry.is_directory(error) || !std::filesystem::is_regular_file(sfo, error)) {
        continue;
      }
      borne::Game game;
      game.system = "ps3";
      game.file = entry.path();
      stampWith(game, sfo);
      if (const auto* known = cached(cache, game)) {
        scan.games.push_back(*known);
        continue;
      }
      const auto title = borne::readParamSfo(sfo);
      if (!title || title->category != "HG") {
        continue;
      }
      game.title = entry.path().filename().string();
      takeTitle(game, *title);
      scan.games.push_back(std::move(game));
    }
  }
} // namespace

bool borne::parseDolphinHeader(const std::string& text, Game& game) {
  const auto json = nlohmann::json::parse(text, nullptr, false);
  if (!json.is_object() || !json.contains("game_id") || !json["game_id"].is_string()) {
    return false;
  }
  game.gameId = json["game_id"].get<std::string>();
  game.country = json.value("country", "");
  return !game.gameId.empty();
}

bool borne::readDiscWithDolphinTool(const std::filesystem::path& file, Game& game) {
  const std::string path = file.string();
  const char* argv[] = {"dolphin-tool", "header", "-i", path.c_str(), "-j", nullptr};
  char* output = nullptr;
  int status = 0;
  GError* error = nullptr;
  const bool ran = g_spawn_sync(
      nullptr, const_cast<char**>(argv), nullptr, static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL), nullptr,
      nullptr, &output, nullptr, &status, &error
  );
  g_clear_error(&error);
  const std::string text = output ? output : "";
  g_free(output);
  return ran && g_spawn_check_wait_status(status, nullptr) && parseDolphinHeader(text, game);
}

borne::LibraryScan borne::scanLibrary(
    const std::map<std::string, std::filesystem::path>& folders, const std::filesystem::path& cacheFile, const DiscReader& readDisc,
    const std::filesystem::path& installedPs3
) {
  LibraryScan scan;
  const auto cache = readCache(cacheFile);
  const auto icons = iconCacheFolder(cacheFile.parent_path());
  for (const auto& [id, folder] : folders) {
    const System* found = findSystem(id);
    if (!found) {
      continue;
    }
    const System& system = *found;
    std::error_code error;
    if (!std::filesystem::is_directory(folder, error)) {
      continue;
    }
    auto it = std::filesystem::recursive_directory_iterator(folder, std::filesystem::directory_options::skip_permission_denied, error);
    if (error) {
      scan.problems.push_back(std::format("{}: {}", folder.string(), error.message()));
      continue;
    }
    for (; it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
      if (error) {
        scan.problems.push_back(std::format("{}: {}", folder.string(), error.message()));
        break;
      }
      const auto& entry = *it;
      const std::string name = entry.path().filename().string();
      if (name.starts_with('.') || (entry.is_directory(error) && name == "covers")) {
        if (entry.is_directory(error)) {
          it.disable_recursion_pending();
        }
        continue;
      }
      const bool ps4 = system.emulator == Emulator::ShadPS4;
      if (system.discFolders && entry.is_directory(error) && (ps4 ? isPs4GameFolder(entry.path()) : isPs3DiscFolder(entry.path()))) {
        it.disable_recursion_pending();
        Game game;
        game.system = std::string(system.id);
        game.file = entry.path();
        const auto sfo = ps4 ? entry.path() / "sce_sys" / "param.sfo" : entry.path() / "PS3_GAME" / "PARAM.SFO";
        stampWith(game, sfo);
        if (const auto* known = cached(cache, game)) {
          scan.games.push_back(*known);
        } else if (const auto title = readParamSfo(sfo)) {
          // shadPS4 finds a game's update or add-on next to it.
          if (ps4 && !isPs4Game(title->category)) {
            continue;
          }
          game.title = titleFromFileName(name);
          takeTitle(game, *title);
          scan.games.push_back(std::move(game));
        } else {
          scan.problems.push_back(std::format("{}: unreadable PARAM.SFO", sfo.string()));
        }
        continue;
      }
      if (!entry.is_regular_file(error) || !hasGameExtension(system, entry.path())) {
        continue;
      }
      Game game;
      game.system = std::string(system.id);
      game.file = entry.path();
      game.size = entry.file_size(error);
      game.modified = modifiedOf(entry);
      const std::string stem = entry.path().stem().string();
      if (const auto* known = cached(cache, game)) {
        scan.games.push_back(*known);
        continue;
      }
      game.title = titleFromFileName(stem);
      if (system.emulator == Emulator::Fbneo) {
        // A file the list doesn't know is no game of FinalBurn Neo, a BIOS for instance.
        game.gameId = fbneoRomset(system.id, game.file);
        const auto& list = fbneoGameList();
        const auto known = list.find(game.gameId);
        if (known == list.end() || known->second.hidden) {
          continue;
        }
        game.title = known->second.title;
      } else if (system.emulator == Emulator::Eden) {
        game.gameId = switchTitleId(stem);
        if (isSwitchAddition(game.gameId)) {
          continue;
        }
      } else if (system.emulator == Emulator::Dolphin && entry.path().extension() != ".wad" && !readDisc(game.file, game)) {
        scan.problems.push_back(std::format("{}: not a disc image", game.file.string()));
        continue;
      } else if (system.emulator == Emulator::Rpcs3) {
        const auto title = readDiscImage(game.file, "PS3_GAME", icons);
        if (!title) {
          scan.problems.push_back(std::format("{}: not a PS3 disc image", game.file.string()));
          continue;
        }
        takeTitle(game, *title);
      } else if (system.emulator == Emulator::Pcsx2) {
        // The further tracks of a disc split into one file per track hold its music, not a game.
        if (stem.contains("(Track ") && !stem.contains("(Track 1)") && !stem.contains("(Track 01)")) {
          continue;
        }
        game.gameId = ps2Serial(game.file);
      } else if (system.emulator == Emulator::GooseStation) {
        const auto data = psxDataFile(game.file);
        if (data.empty() || !std::filesystem::is_regular_file(data, error)) {
          scan.problems.push_back(std::format("{}: {} is missing", game.file.string(), data.empty() ? "the data file" : data.filename().string()));
          continue;
        }
        if (g_ascii_strcasecmp(data.extension().c_str(), ".iso") == 0 && !isIso9660(data)) {
          scan.problems.push_back(std::format("{}: not a disc image", game.file.string()));
          continue;
        }
        const std::string parentName = game.file.parent_path().filename().string();
        game.gameId = discSerial(data);
        for (const std::string_view name : {std::string_view(stem), std::string_view(parentName)}) {
          if (game.gameId.empty()) {
            game.gameId = serialFromName(name);
          }
        }
        // Names cut to eight capitals, as on the disc, say less than the folder they are in.
        if (std::ranges::none_of(stem, [](char c) { return g_ascii_islower(c); }) && game.file.parent_path() != folder) {
          game.title = titleFromFileName(parentName);
        }
      } else if (system.emulator == Emulator::Ppsspp && entry.path().extension() == ".iso") {
        // Compressed images keep the title of their file name; so do patched images without PARAM.SFO.
        if (const auto title = readDiscImage(game.file, "PSP_GAME", icons)) {
          takeTitle(game, *title);
        } else {
          scan.problems.push_back(std::format("{}: no PSP_GAME/PARAM.SFO", game.file.string()));
        }
      }
      scan.games.push_back(std::move(game));
    }
  }
  if (!installedPs3.empty()) {
    scanInstalledPs3(installedPs3, cache, scan);
  }
  std::ranges::sort(scan.games, [](const Game& a, const Game& b) {
    const int order = g_utf8_collate(a.title.c_str(), b.title.c_str());
    return order != 0 ? order < 0 : a.file < b.file;
  });
  writeCache(cacheFile, scan.games);
  return scan;
}
