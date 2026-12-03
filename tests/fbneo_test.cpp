#include "check.h"
#include "launch/fbneo_setup.h"
#include "library/fbneo.h"

#include <filesystem>
#include <fstream>
#include <glib.h>
#include <sstream>

namespace {
  std::string read(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
  }
} // namespace

int main() {
  const auto games = borne::parseFbneoGameList(
      "This list contains all games supported by FinalBurn Neo.\n"
      "+---+\n"
      "|name|status|full name|parent|year|company|hardware|remarks|\n"
      "|mslug||Metal Slug - Super Vehicle-001||1996|Nazca|Neo Geo MVS||\n"
      "|005a|D NW|005 (earlier version?)|005|1981|Sega|G80 Raster||\n"
      "|neogeo||Neo Geo||1990|SNK|Neo Geo|BIOS only|\n"
      "|md_sonic||Sonic The Hedgehog (USA, Europe)||1991|Sega|Sega Megadrive||\n"
      "|mslug||Metal Slug (again)||1996|Nazca|Neo Geo MVS||\n");
  CHECK(games.size() == 4 && !games.contains("name"));
  CHECK(games.at("mslug").title == "Metal Slug - Super Vehicle-001" && !games.at("mslug").hidden);
  CHECK(games.at("005a").hidden && games.at("neogeo").hidden && !games.at("md_sonic").hidden);

  CHECK(borne::fbneoRomset("arcade", "/r/mslug.zip") == "mslug");
  CHECK(borne::fbneoRomset("megadrive", "/r/md/sonic.7z") == "md_sonic");

  const auto root = std::filesystem::path(g_get_tmp_dir()) / std::format("borne-fbneo-{}", g_get_monotonic_time());
  const auto ini = root / "fbneo" / "config" / "fbneo.ini";
  std::filesystem::create_directories(ini.parent_path() / "games");
  std::ofstream(ini) << "nIniVersion 0x7fffff\nszAppRomPaths[0] roms/\nbVidFullscreen 0\n";
  std::ofstream(ini.parent_path() / "games" / "mslug.ini") << "input\n";
  CHECK(borne::writeFbneoConfig(ini, "/games/arcade", true));
  CHECK(read(ini) == "nIniVersion 0x7fffff\nbVidFullscreen 0\nszAppRomPaths[0] /games/arcade/\n");
  CHECK(!std::filesystem::exists(ini.parent_path() / "games" / "mslug.ini"));
  std::ofstream(ini.parent_path() / "games" / "mslug.ini") << "input\n";
  CHECK(borne::writeFbneoConfig(ini, "/games/arcade/", true));
  CHECK(std::filesystem::exists(ini.parent_path() / "games" / "mslug.ini"));
  CHECK(read(ini).ends_with("szAppRomPaths[0] /games/arcade/\n"));
  CHECK(borne::writeFbneoConfig(ini, "/games/arcade", false));
  CHECK(!std::filesystem::exists(ini.parent_path() / "games" / "mslug.ini"));

  std::filesystem::remove_all(root);
  return 0;
}
