#include "check.h"
#include "library/scanner.h"

#include <filesystem>
#include <fstream>
#include <glib.h>

using borne::Game;
using borne::parseDolphinHeader;
using borne::scanLibrary;

int main() {
  Game header;
  CHECK(parseDolphinHeader(R"({"country":"Germany","game_id":"GO7D69","internal_name":"","region":"PAL","revision":0})", header));
  CHECK(header.gameId == "GO7D69" && header.country == "Germany");
  CHECK(!parseDolphinHeader("not json", header));
  CHECK(!parseDolphinHeader(R"({"region":"PAL"})", header));

  char pattern[] = "/tmp/borne-scan-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  const auto cube = root / "cube", nx = root / "nx";
  std::filesystem::create_directories(cube / "Sports" / "covers");
  std::filesystem::create_directories(nx);
  std::ofstream(cube / "Zelda (Germany).ISO") << "disc";
  std::ofstream(cube / "Sports" / "1080 Avalanche.iso") << "disc";
  std::ofstream(cube / "Sports" / "covers" / "1080 Avalanche.iso") << "not a game";
  std::ofstream(cube / "notes.txt") << "text";
  std::ofstream(cube / "broken.iso") << "bad";
  std::ofstream(cube / ".hidden.iso") << "disc";
  std::ofstream(nx / "Game [0100BA8001DC6000][v0].nsp") << "base";
  std::ofstream(nx / "Game Update [0100BA8001DC6800][v65536].nsp") << "update";
  std::ofstream(nx / "Game DLC [0100BA8001DC7001].nsp") << "dlc";
  const auto sfc = root / "snes";
  std::filesystem::create_directories(sfc);
  std::ofstream(sfc / "7th Saga, The (U) [!].smc") << "rom";
  const std::map<std::string, std::filesystem::path> folders{{"gamecube", cube}, {"switch", nx}, {"wii", root / "missing"}, {"snes", sfc}};

  int reads = 0;
  const auto reader = [&reads](const std::filesystem::path& file, Game& game) {
    ++reads;
    if (file.filename() == "broken.iso") {
      return false;
    }
    game.gameId = "GAME01";
    game.country = "Europe";
    return true;
  };
  const auto cache = root / "cache" / "library.json";
  auto scan = scanLibrary(folders, cache, reader);
  CHECK(scan.games.size() == 4);
  CHECK(scan.problems.size() == 1);
  CHECK(reads == 3);
  CHECK(scan.games[0].title == "1080 Avalanche" && scan.games[0].system == "gamecube" && scan.games[0].gameId == "GAME01");
  CHECK(scan.games[1].title == "7th Saga, The" && scan.games[1].system == "snes" && scan.games[1].gameId.empty());
  CHECK(scan.games[2].title == "Game" && scan.games[2].system == "switch" && scan.games[2].gameId == "0100BA8001DC6000");
  CHECK(scan.games[3].title == "Zelda");

  // Unchanged files come from the cache; only the broken one is read again.
  scan = scanLibrary(folders, cache, reader);
  CHECK(scan.games.size() == 4 && reads == 4);
  CHECK(scan.games[0].gameId == "GAME01");

  std::filesystem::remove_all(root);
  return 0;
}
