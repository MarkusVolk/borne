#include "net/cover_store.h"

#include "fs/xdg_dirs.h"
#include "library/covers.h"
#include "net/http_client.h"

#include <chrono>
#include <fstream>

namespace {
  constexpr std::size_t kParallel = 4;
  constexpr auto kRetryMissing = std::chrono::hours(24);
} // namespace

borne::CoverStore::CoverStore(HttpClient& http) : m_http(http), m_language(desktopLanguage()) {
  try {
    m_directory = cacheHome() / "borne" / "covers";
  } catch (const std::exception&) {
    m_directory = std::filesystem::temp_directory_path() / "borne-covers";
  }
}

std::filesystem::path borne::CoverStore::coverFor(const Game& game, const std::filesystem::path& folder, const std::function<void()>& changed) {
  if (auto own = ownCover(game, folder); !own.empty()) {
    return own;
  }
  if (game.gameId.empty()) {
    return {};
  }
  const auto cached = m_directory / (game.gameId + ".png");
  std::error_code error;
  if (std::filesystem::is_regular_file(cached, error)) {
    return cached;
  }
  const auto missing = m_directory / (game.gameId + ".missing");
  const auto asked = std::filesystem::last_write_time(missing, error);
  if (!error && std::filesystem::file_time_type::clock::now() - asked < kRetryMissing) {
    return {};
  }
  if (m_pending.insert(game.gameId).second) {
    auto urls = gameTdbUrls(game, m_language);
    if (urls.empty()) {
      return {};
    }
    m_changed = changed;
    m_queue.push_back({.gameId = game.gameId, .urls = std::move(urls)});
    startNext();
  }
  return {};
}

void borne::CoverStore::startNext() {
  while (m_running < kParallel && !m_queue.empty()) {
    Request request = std::move(m_queue.front());
    m_queue.pop_front();
    ++m_running;
    std::error_code error;
    std::filesystem::create_directories(m_directory, error);
    const auto file = m_directory / (request.gameId + ".png");
    m_http.download(std::move(request.urls), file, [this, id = request.gameId](bool ok) {
      --m_running;
      m_pending.erase(id);
      if (ok) {
        if (m_changed) {
          m_changed();
        }
      } else {
        // Without a cover or without a network: either way not again for a while.
        std::ofstream(m_directory / (id + ".missing"));
      }
      startNext();
    });
  }
}
