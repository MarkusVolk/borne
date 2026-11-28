#include "library/scanner.h"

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
    const std::map<std::string, std::filesystem::path>& folders, const std::filesystem::path& cacheFile, const DiscReader& readDisc
) {
  LibraryScan scan;
  const auto cache = readCache(cacheFile);
  for (const auto& system : systems()) {
    const auto folder = folders.contains(std::string(system.id)) ? folders.at(std::string(system.id)) : defaultFolder(system);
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
      if (!entry.is_regular_file(error) || !hasGameExtension(system, entry.path())) {
        continue;
      }
      Game game;
      game.system = std::string(system.id);
      game.file = entry.path();
      game.size = entry.file_size(error);
      game.modified = modifiedOf(entry);
      const std::string stem = entry.path().stem().string();
      if (const auto known = cache.find(game.file.string());
          known != cache.end() && known->second.size == game.size && known->second.modified == game.modified &&
          known->second.system == game.system) {
        scan.games.push_back(known->second);
        continue;
      }
      game.title = titleFromFileName(stem);
      if (system.emulator == Emulator::Eden) {
        game.gameId = switchTitleId(stem);
        if (isSwitchAddition(game.gameId)) {
          continue;
        }
      } else if (system.emulator == Emulator::Dolphin && entry.path().extension() != ".wad" && !readDisc(game.file, game)) {
        scan.problems.push_back(std::format("{}: not a disc image", game.file.string()));
        continue;
      }
      scan.games.push_back(std::move(game));
    }
  }
  std::ranges::sort(scan.games, [](const Game& a, const Game& b) {
    const int order = g_utf8_collate(a.title.c_str(), b.title.c_str());
    return order != 0 ? order < 0 : a.file < b.file;
  });
  writeCache(cacheFile, scan.games);
  return scan;
}
