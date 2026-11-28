#include "check.h"
#include "library/covers.h"

#include <filesystem>
#include <fstream>
#include <glib.h>

using borne::Game;
using borne::gameTdbUrls;
using borne::ownCover;

namespace {
  Game disc(std::string system, std::string id, std::string country) {
    Game game;
    game.system = std::move(system);
    game.gameId = std::move(id);
    game.country = std::move(country);
    return game;
  }

  std::string url(const std::string& region, const std::string& id) {
    return "https://art.gametdb.com/wii/cover/" + region + "/" + id + ".png";
  }
} // namespace

int main() {
  const Game german = disc("gamecube", "GO7D69", "Germany");
  auto urls = gameTdbUrls(german, "de");
  CHECK(urls.size() == 3 && urls[0] == url("DE", "GO7D69") && urls[1] == url("EN", "GO7D69") && urls[2] == url("US", "GO7D69"));

  const Game european = disc("gamecube", "GTEP01", "Europe");
  urls = gameTdbUrls(european, "de");
  CHECK(urls.size() == 3 && urls[0] == url("DE", "GTEP01"));
  urls = gameTdbUrls(european, "sv");
  CHECK(urls.size() == 2 && urls[0] == url("EN", "GTEP01") && urls[1] == url("US", "GTEP01"));

  const Game american = disc("wii", "GALE01", "USA");
  urls = gameTdbUrls(american, "de");
  CHECK(urls.size() == 2 && urls[0] == url("US", "GALE01") && urls[1] == url("EN", "GALE01"));

  const Game taiwanese = disc("wii", "RSBW01", "Japan");
  CHECK(gameTdbUrls(taiwanese, "")[0] == url("ZH", "RSBW01"));
  CHECK(gameTdbUrls(Game{}, "de").empty());
  CHECK(gameTdbUrls(disc("switch", "0100BA8001DC6000", ""), "de").empty());

  char pattern[] = "/tmp/borne-covers-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  std::filesystem::create_directories(root / "covers");
  Game game;
  game.file = root / "Game (Disc 1).iso";
  CHECK(ownCover(game, root).empty());
  std::ofstream(root / "Game (Disc 1).jpg");
  CHECK(ownCover(game, root) == root / "Game (Disc 1).jpg");
  std::ofstream(root / "covers" / "Game (Disc 1).webp");
  CHECK(ownCover(game, root) == root / "covers" / "Game (Disc 1).webp");
  std::filesystem::remove_all(root);
  return 0;
}
