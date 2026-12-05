#pragma once

#include "library/game.h"
#include "library/switch_tdb.h"
#include "library/thumbnails.h"

#include <cstddef>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

class HttpClient;

namespace borne {
  // Longest edge, in pixels, of a cover as a tile shows it and as the store keeps a downloaded one.
  inline constexpr int kCoverPixels = 384;

  // Covers from the web, kept for good in $XDG_CACHE_HOME/borne/covers: GameTDB's by disc ID for
  // GameCube and Wii, GameTDB's by title for Switch, libretro-thumbnails' by name for the systems
  // that have a collection there, the box or else the title screen. PSP games bring their own icon and get libretro-thumbnails'
  // only without one; PS3 games show their icon until the box is there, or when there is none.
  // A game without a cover, or whose download failed, is asked again a day later. Only a few
  // downloads run at once. A download is kept shrunk to kCoverPixels as WebP; one kept from
  // before is shrunk the first time it is shown.
  class CoverStore {
  public:
    explicit CoverStore(HttpClient& http);

    // The picture to show for the game now: the user's own, a cached one, or empty. When there is
    // none yet, the download is queued and `changed` runs once it is there.
    std::filesystem::path coverFor(const Game& game, const std::filesystem::path& folder, const std::function<void()>& changed);

  private:
    struct Request {
      std::filesystem::path file;
      // GameTDB's addresses, tried in turn.
      std::vector<std::string> urls;
      // Or the libretro-thumbnails collection, the kind of picture and the name to look up there.
      std::string collection;
      std::string_view kind = kBoxarts;
      std::string stem;
      // Or the Switch game of that name in GameTDB's database.
      bool switchTdb = false;
    };
    struct Collection {
      ThumbnailIndex index;
      bool loading = false;
      bool loaded = false;
      std::vector<Request> waiting;
    };

    void startNext();
    void download(Request request, std::vector<std::string> urls, int links);
    void finished(const Request& request, bool ok);
    // Without a box the title screen is looked for; without that the game has no cover.
    void fallBack(Request request);
    void loadCollection(const std::string& collection, std::string_view kind);
    void collectionLoaded(const std::string& key, const std::vector<std::string>& files);
    void shrink(std::filesystem::path file);
    void shrinkNext();
    void loadSwitchTdb();
    void switchTdbLoaded(const std::filesystem::path& zip);
    void switchTdbRead(SwitchTdb tdb);

    HttpClient& m_http;
    std::filesystem::path m_directory;
    std::string m_language;
    std::deque<Request> m_queue;
    std::unordered_set<std::string> m_pending;
    std::map<std::string, Collection> m_collections;
    SwitchTdb m_switchTdb;
    bool m_switchTdbLoading = false;
    bool m_switchTdbLoaded = false;
    std::vector<Request> m_switchTdbWaiting;
    // What a thread hands back only reaches the store while it is there.
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    std::size_t m_running = 0;
    std::function<void()> m_changed;
    std::deque<std::filesystem::path> m_shrinkQueue;
    std::size_t m_shrinking = 0;
  };
} // namespace borne
