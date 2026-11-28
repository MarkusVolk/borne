#pragma once

#include "library/game.h"

#include <cstddef>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <unordered_set>

class HttpClient;

namespace borne {
  // Covers from GameTDB, kept for good in $XDG_CACHE_HOME/borne/covers/<game ID>.png. A game GameTDB
  // has no cover for, or whose download failed, is asked again a day later. GameTDB is slow, so only
  // a few downloads run at once.
  class CoverStore {
  public:
    explicit CoverStore(HttpClient& http);

    // The picture to show for the game now: the user's own, a cached one, or empty. When there is
    // none yet, the download is queued and `changed` runs once it is there.
    std::filesystem::path coverFor(const Game& game, const std::filesystem::path& folder, const std::function<void()>& changed);

  private:
    struct Request {
      std::string gameId;
      std::vector<std::string> urls;
    };

    void startNext();

    HttpClient& m_http;
    std::filesystem::path m_directory;
    std::string m_language;
    std::deque<Request> m_queue;
    std::unordered_set<std::string> m_pending;
    std::size_t m_running = 0;
    std::function<void()> m_changed;
  };
} // namespace borne
