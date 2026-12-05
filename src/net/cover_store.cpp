#include "net/cover_store.h"

#include "app/worker.h"
#include "core/log.h"
#include "fs/xdg_dirs.h"
#include "library/covers.h"
#include "library/playstation.h"
#include "library/systems.h"
#include "net/http_client.h"
#include "render/codecs/image_encoder.h"
#include "render/core/image_decoder.h"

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
  // GameTDB's Switch database is fetched again after a week.
  constexpr auto kSwitchTdbAge = std::chrono::hours(24 * 7);
  constexpr int kMaxLinks = 2;
  constexpr std::size_t kParallelShrinks = 2;
  constexpr int kWebpQuality = 90;
  constexpr const char* kGitHubApi = "https://api.github.com/repos/libretro-thumbnails/";

  // Each kind of picture of a collection has its own list.
  std::string listKey(std::string_view collection, std::string_view kind) { return std::format("{}/{}", collection, kind); }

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

  // Where the cover is kept once shrunk.
  std::filesystem::path shrunkPath(const std::filesystem::path& file) {
    auto small = file;
    return small.replace_extension(".webp");
  }

  // Writes the cover at kCoverPixels as WebP next to the download, which it replaces.
  bool shrinkFile(const std::filesystem::path& file) {
    std::error_code ignored;
    auto image = loadImageFile(file.string(), borne::kCoverPixels);
    if (!image) {
      kLog.warn("cannot read cover {}: {}", file.string(), image.error());
      return false;
    }
    std::string error;
    const auto bytes = encodeWebp(image->rgba.data(), image->width, image->height, kWebpQuality, &error);
    if (bytes.empty()) {
      kLog.warn("cannot encode cover {}: {}", file.string(), error);
      return false;
    }
    const auto small = shrunkPath(file);
    auto part = small;
    part += ".part";
    {
      std::ofstream out(part, std::ios::binary | std::ios::trunc);
      if (!out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        std::filesystem::remove(part, ignored);
        return false;
      }
    }
    std::filesystem::rename(part, small, ignored);
    if (ignored) {
      return false;
    }
    std::filesystem::remove(file, ignored);
    return true;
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
  // PlayStation games bring their own icon: a PSP game keeps it, a PS3 game shows it until its box is there.
  std::filesystem::path icon;
  if (system->emulator == Emulator::Rpcs3 || system->emulator == Emulator::Ppsspp || system->emulator == Emulator::ShadPS4) {
    icon = gameIcon(game, iconCacheFolder(m_directory.parent_path()));
    if ((system->emulator == Emulator::Ppsspp && !icon.empty()) || system->thumbnails.empty()) {
      return icon;
    }
  }
  Request request;
  if (system->emulator == Emulator::Dolphin && !game.gameId.empty()) {
    request.file = m_directory / (game.gameId + ".png");
    request.urls = gameTdbUrls(game, m_language);
  } else if (system->emulator == Emulator::Eden) {
    if (m_switchTdbLoaded && m_switchTdb.empty()) {
      return {};
    }
    request.file = m_directory / game.system / (game.file.stem().string() + ".jpg");
    request.stem = game.file.stem().string();
    request.switchTdb = true;
  } else if (!system->thumbnails.empty()) {
    request.file = m_directory / game.system / (game.file.stem().string() + ".png");
    request.collection = std::string(system->thumbnails);
    // PS3 folders and installed games are named by their serial, romsets by a short name; their title says more.
    request.stem = (system->emulator == Emulator::Rpcs3 || system->emulator == Emulator::Fbneo || system->emulator == Emulator::ShadPS4)
                       ? game.title
                       : game.file.stem().string();
    if (const auto found = m_collections.find(listKey(request.collection, kBoxarts));
        found != m_collections.end() && found->second.loaded && found->second.index.empty()) {
      // The collection's list could not be had this time.
      return icon;
    }
  } else {
    return {};
  }
  std::error_code error;
  if (auto small = shrunkPath(request.file); std::filesystem::is_regular_file(small, error)) {
    return small;
  }
  if (std::filesystem::is_regular_file(request.file, error)) {
    // A download from before covers were shrunk: shown once it is.
    if (m_pending.insert(request.file.string()).second) {
      m_changed = changed;
      shrink(request.file);
    }
    return icon;
  }
  auto missing = request.file;
  missing += ".missing";
  if (fresh(missing, kRetryMissing)) {
    return icon;
  }
  if (request.urls.empty() && request.collection.empty() && !request.switchTdb) {
    return icon;
  }
  if (m_pending.insert(request.file.string()).second) {
    m_changed = changed;
    m_queue.push_back(std::move(request));
    startNext();
  }
  return icon;
}

void borne::CoverStore::startNext() {
  while (m_running < kParallel && !m_queue.empty()) {
    Request request = std::move(m_queue.front());
    m_queue.pop_front();
    if (request.switchTdb) {
      if (!m_switchTdbLoaded) {
        m_switchTdbWaiting.push_back(std::move(request));
        if (!m_switchTdbLoading) {
          loadSwitchTdb();
        }
        continue;
      }
      auto urls = m_switchTdb.coverUrls(request.stem, m_language);
      if (urls.empty()) {
        finished(request, false);
      } else {
        download(std::move(request), std::move(urls), 0);
      }
      continue;
    }
    if (request.collection.empty()) {
      auto urls = request.urls;
      download(std::move(request), std::move(urls), 0);
      continue;
    }
    auto& collection = m_collections[listKey(request.collection, request.kind)];
    if (!collection.loaded) {
      const std::string name = request.collection;
      const std::string_view kind = request.kind;
      collection.waiting.push_back(std::move(request));
      if (!collection.loading) {
        loadCollection(name, kind);
      }
      continue;
    }
    const std::string name = collection.index.match(request.stem);
    if (name.empty()) {
      fallBack(std::move(request));
      continue;
    }
    std::string url = thumbnailUrl(request.collection, request.kind, name);
    download(std::move(request), {std::move(url)}, 0);
  }
}

void borne::CoverStore::fallBack(Request request) {
  if (request.kind == kBoxarts) {
    request.kind = kTitles;
    m_queue.push_back(std::move(request));
  } else {
    finished(request, false);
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
          const std::string url = thumbnailUrl(request.collection, request.kind, target);
          download(std::move(request), {url}, links + 1);
          return;
        }
        ok = false;
      }
    }
    if (!ok && !request.collection.empty()) {
      fallBack(std::move(request));
    } else {
      finished(request, ok);
    }
    startNext();
  });
}

void borne::CoverStore::finished(const Request& request, bool ok) {
  if (ok) {
    shrink(request.file);
    return;
  }
  m_pending.erase(request.file.string());
  // Without a cover or without a network: either way not again for a while.
  auto missing = request.file;
  missing += ".missing";
  std::error_code error;
  std::filesystem::create_directories(missing.parent_path(), error);
  std::ofstream{missing};
}

void borne::CoverStore::shrink(std::filesystem::path file) {
  m_shrinkQueue.push_back(std::move(file));
  shrinkNext();
}

void borne::CoverStore::shrinkNext() {
  while (m_shrinking < kParallelShrinks && !m_shrinkQueue.empty()) {
    auto file = std::move(m_shrinkQueue.front());
    m_shrinkQueue.pop_front();
    ++m_shrinking;
    runInThread<bool>(
        [file] { return shrinkFile(file); },
        [this, alive = std::weak_ptr<bool>(m_alive), file](bool ok) {
          if (alive.expired()) {
            return;
          }
          --m_shrinking;
          if (ok) {
            m_pending.erase(file.string());
            if (m_changed) {
              m_changed();
            }
          } else {
            // A download that cannot be used is fetched again once its retry is due.
            std::error_code ignored;
            std::filesystem::remove(file, ignored);
            Request request;
            request.file = file;
            finished(request, false);
          }
          shrinkNext();
        }
    );
  }
}

void borne::CoverStore::loadCollection(const std::string& name, std::string_view kind) {
  const std::string key = listKey(name, kind);
  auto& collection = m_collections[key];
  collection.loading = true;
  const auto list = m_directory / "lists" / (kind == kBoxarts ? name + ".txt" : std::format("{}.{}.txt", name, kind));
  if (fresh(list, kListAge)) {
    std::vector<std::string> files;
    std::ifstream in(list);
    for (std::string line; std::getline(in, line);) {
      files.push_back(line);
    }
    collectionLoaded(key, files);
    return;
  }
  m_http.request(gitHubRequest(std::format("{}{}/git/trees/master", kGitHubApi, name)), [this, key, kind, list](HttpResponse top) {
    const std::string sha = top.status == 200 ? treeSha(top.body, kind) : std::string();
    if (sha.empty()) {
      kLog.warn("no list of {}: status {}", key, top.status);
      collectionLoaded(key, {});
      return;
    }
    const std::string name = key.substr(0, key.rfind('/'));
    m_http.request(gitHubRequest(std::format("{}{}/git/trees/{}", kGitHubApi, name, sha)), [this, key, list](HttpResponse pictures) {
      const auto files = pictures.status == 200 ? treePaths(pictures.body) : std::vector<std::string>();
      if (!files.empty()) {
        std::error_code error;
        std::filesystem::create_directories(list.parent_path(), error);
        std::ofstream out(list);
        for (const auto& file : files) {
          out << file << '\n';
        }
      } else {
        kLog.warn("no list of {}: status {}", key, pictures.status);
      }
      collectionLoaded(key, files);
    });
  });
}

void borne::CoverStore::collectionLoaded(const std::string& key, const std::vector<std::string>& files) {
  auto& collection = m_collections[key];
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

void borne::CoverStore::loadSwitchTdb() {
  m_switchTdbLoading = true;
  const auto zip = m_directory / "lists" / "switchtdb.zip";
  if (fresh(zip, kSwitchTdbAge)) {
    switchTdbLoaded(zip);
    return;
  }
  std::error_code error;
  std::filesystem::create_directories(zip.parent_path(), error);
  auto part = zip;
  part += ".part";
  m_http.download(SwitchTdb::kUrl, part, [this, zip, part](bool ok) {
    std::error_code ignored;
    if (ok) {
      std::filesystem::rename(part, zip, ignored);
    } else {
      // The one fetched before still serves.
      kLog.warn("no Switch database from GameTDB");
      std::filesystem::remove(part, ignored);
    }
    switchTdbLoaded(zip);
  });
}

void borne::CoverStore::switchTdbLoaded(const std::filesystem::path& zip) {
  // Reading its 24000 games takes a while.
  runInThread<std::shared_ptr<SwitchTdb>>(
      [zip] {
        auto tdb = std::make_shared<SwitchTdb>();
        tdb->load(zip);
        return tdb;
      },
      [this, alive = std::weak_ptr<bool>(m_alive)](std::shared_ptr<SwitchTdb> tdb) {
        if (!alive.expired()) {
          switchTdbRead(std::move(*tdb));
        }
      }
  );
}

void borne::CoverStore::switchTdbRead(SwitchTdb tdb) {
  m_switchTdb = std::move(tdb);
  m_switchTdbLoading = false;
  m_switchTdbLoaded = true;
  auto waiting = std::move(m_switchTdbWaiting);
  m_switchTdbWaiting.clear();
  for (auto& request : waiting) {
    if (m_switchTdb.empty()) {
      // Asked again at the next start, not marked: the database was missing, not the cover.
      m_pending.erase(request.file.string());
    } else {
      m_queue.push_back(std::move(request));
    }
  }
  startNext();
}
