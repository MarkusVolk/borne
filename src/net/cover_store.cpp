#include "net/cover_store.h"

#include "core/log.h"
#include "fs/xdg_dirs.h"
#include "library/covers.h"
#include "library/playstation.h"
#include "library/systems.h"
#include "net/http_client.h"

#include <chrono>
#include <format>
#include <fstream>
#include <sstream>

namespace {
  const Logger kLog("covers");
  constexpr std::size_t kParallel = 4;
  constexpr auto kRetryMissing = std::chrono::hours(24);
  // The list of a collection's pictures is asked for again after a month.
  constexpr auto kListAge = std::chrono::hours(24 * 30);
  constexpr int kMaxLinks = 2;
  constexpr const char* kGitHubApi = "https://api.github.com/repos/libretro-thumbnails/";

  bool fresh(const std::filesystem::path& file, std::chrono::hours age) {
    std::error_code error;
    const auto written = std::filesystem::last_write_time(file, error);
    return !error && std::filesystem::file_time_type::clock::now() - written < age;
  }

  std::string readAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
  }

  HttpRequest gitHubRequest(std::string url) {
    HttpRequest request;
    request.url = std::move(url);
    request.headers = {"Accept: application/vnd.github+json"};
    request.followRedirects = true;
    return request;
  }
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
  const System* system = findSystem(game.system);
  if (!system) {
    return {};
  }
  // PlayStation games bring their own icon.
  if (system->emulator == Emulator::Rpcs3 || system->emulator == Emulator::Ppsspp) {
    if (auto icon = gameIcon(game, iconCacheFolder(m_directory.parent_path())); !icon.empty() || system->thumbnails.empty()) {
      return icon;
    }
  }
  Request request;
  if (system->emulator == Emulator::Dolphin && !game.gameId.empty()) {
    request.file = m_directory / (game.gameId + ".png");
    request.urls = gameTdbUrls(game, m_language);
  } else if (!system->thumbnails.empty()) {
    request.file = m_directory / game.system / (game.file.stem().string() + ".png");
    request.collection = std::string(system->thumbnails);
    request.stem = game.file.stem().string();
    if (const auto found = m_collections.find(request.collection); found != m_collections.end() && found->second.loaded &&
                                                                   found->second.index.empty()) {
      // The collection's list could not be had this time.
      return {};
    }
  } else {
    return {};
  }
  std::error_code error;
  if (std::filesystem::is_regular_file(request.file, error)) {
    return request.file;
  }
  auto missing = request.file;
  missing += ".missing";
  if (fresh(missing, kRetryMissing)) {
    return {};
  }
  if (request.urls.empty() && request.collection.empty()) {
    return {};
  }
  if (m_pending.insert(request.file.string()).second) {
    m_changed = changed;
    m_queue.push_back(std::move(request));
    startNext();
  }
  return {};
}

void borne::CoverStore::startNext() {
  while (m_running < kParallel && !m_queue.empty()) {
    Request request = std::move(m_queue.front());
    m_queue.pop_front();
    if (request.collection.empty()) {
      auto urls = request.urls;
      download(std::move(request), std::move(urls), 0);
      continue;
    }
    auto& collection = m_collections[request.collection];
    if (!collection.loaded) {
      const std::string name = request.collection;
      collection.waiting.push_back(std::move(request));
      if (!collection.loading) {
        loadCollection(name);
      }
      continue;
    }
    const std::string name = collection.index.match(request.stem);
    if (name.empty()) {
      finished(request, false);
      continue;
    }
    const std::string collectionName = request.collection;
    download(std::move(request), {thumbnailUrl(collectionName, name)}, 0);
  }
}

void borne::CoverStore::download(Request request, std::vector<std::string> urls, int links) {
  ++m_running;
  std::error_code error;
  std::filesystem::create_directories(request.file.parent_path(), error);
  const auto file = request.file;
  m_http.download(std::move(urls), file, [this, request = std::move(request), links](bool ok) mutable {
    --m_running;
    if (ok && !request.collection.empty()) {
      // A picture of the collection may be a link: its text names the picture it stands for.
      const std::string data = readAll(request.file);
      if (!data.starts_with("\x89PNG")) {
        std::error_code ignored;
        std::filesystem::remove(request.file, ignored);
        if (links < kMaxLinks && data.size() < 512 && data.ends_with(".png")) {
          std::string target = data.substr(data.rfind('/') + 1);
          target.resize(target.size() - 4);
          const std::string url = thumbnailUrl(request.collection, target);
          download(std::move(request), {url}, links + 1);
          return;
        }
        ok = false;
      }
    }
    finished(request, ok);
    startNext();
  });
}

void borne::CoverStore::finished(const Request& request, bool ok) {
  m_pending.erase(request.file.string());
  if (ok) {
    if (m_changed) {
      m_changed();
    }
    return;
  }
  // Without a cover or without a network: either way not again for a while.
  auto missing = request.file;
  missing += ".missing";
  std::error_code error;
  std::filesystem::create_directories(missing.parent_path(), error);
  std::ofstream{missing};
}

void borne::CoverStore::loadCollection(const std::string& name) {
  auto& collection = m_collections[name];
  collection.loading = true;
  const auto list = m_directory / "lists" / (name + ".txt");
  if (fresh(list, kListAge)) {
    std::vector<std::string> files;
    std::ifstream in(list);
    for (std::string line; std::getline(in, line);) {
      files.push_back(line);
    }
    collectionLoaded(name, files);
    return;
  }
  m_http.request(gitHubRequest(std::format("{}{}/git/trees/master", kGitHubApi, name)), [this, name, list](HttpResponse top) {
    const std::string sha = top.status == 200 ? treeSha(top.body, "Named_Boxarts") : std::string();
    if (sha.empty()) {
      kLog.warn("no list of {}: status {}", name, top.status);
      collectionLoaded(name, {});
      return;
    }
    m_http.request(gitHubRequest(std::format("{}{}/git/trees/{}", kGitHubApi, name, sha)), [this, name, list](HttpResponse boxarts) {
      const auto files = boxarts.status == 200 ? treePaths(boxarts.body) : std::vector<std::string>();
      if (!files.empty()) {
        std::error_code error;
        std::filesystem::create_directories(list.parent_path(), error);
        std::ofstream out(list);
        for (const auto& file : files) {
          out << file << '\n';
        }
      } else {
        kLog.warn("no list of {}: status {}", name, boxarts.status);
      }
      collectionLoaded(name, files);
    });
  });
}

void borne::CoverStore::collectionLoaded(const std::string& name, const std::vector<std::string>& files) {
  auto& collection = m_collections[name];
  for (const auto& file : files) {
    collection.index.add(file);
  }
  collection.loading = false;
  collection.loaded = true;
  auto waiting = std::move(collection.waiting);
  collection.waiting.clear();
  for (auto& request : waiting) {
    if (collection.index.empty()) {
      // Asked again at the next start, not marked: the list was missing, not the cover.
      m_pending.erase(request.file.string());
    } else {
      m_queue.push_back(std::move(request));
    }
  }
  startNext();
}
