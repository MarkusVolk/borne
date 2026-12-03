#include "check.h"
#include "launch/pad_config.h"
#include "launch/rpcs3_setup.h"
#include "library/covers.h"
#include "library/playstation.h"
#include "library/scanner.h"
#include "library/title.h"

#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <utility>
#include <vector>

namespace {
  void put32(std::string& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
      out += static_cast<char>((value >> (8 * i)) & 0xFF);
    }
  }

  void put16(std::string& out, std::uint16_t value) {
    out += static_cast<char>(value & 0xFF);
    out += static_cast<char>(value >> 8);
  }

  // A PARAM.SFO with UTF-8 values, as the PS3 writes it.
  std::string paramSfo(const std::vector<std::pair<std::string, std::string>>& entries) {
    std::string keys, values, index;
    for (const auto& [key, value] : entries) {
      const std::uint32_t room = static_cast<std::uint32_t>(value.size() + 1 + 3) & ~3U;
      put16(index, static_cast<std::uint16_t>(keys.size()));
      put16(index, 0x0204);
      put32(index, static_cast<std::uint32_t>(value.size() + 1));
      put32(index, room);
      put32(index, static_cast<std::uint32_t>(values.size()));
      keys += key;
      keys += '\0';
      values += value;
      values.append(room - value.size(), '\0');
    }
    while (keys.size() % 4 != 0) {
      keys += '\0';
    }
    std::string out("\0PSF", 4);
    put32(out, 0x101);
    put32(out, static_cast<std::uint32_t>(20 + index.size()));
    put32(out, static_cast<std::uint32_t>(20 + index.size() + keys.size()));
    put32(out, static_cast<std::uint32_t>(entries.size()));
    return out + index + keys + values;
  }

  void writeFile(const std::filesystem::path& file, const std::string& data) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << data;
  }

  void writeIso(const std::filesystem::path& file, const std::vector<std::pair<std::string, std::string>>& files) {
    std::filesystem::create_directories(file.parent_path());
    archive* writer = archive_write_new();
    archive_write_set_format_iso9660(writer);
    archive_write_open_filename(writer, file.c_str());
    for (const auto& [name, data] : files) {
      archive_entry* entry = archive_entry_new();
      archive_entry_set_pathname(entry, name.c_str());
      archive_entry_set_filetype(entry, AE_IFREG);
      archive_entry_set_perm(entry, 0644);
      archive_entry_set_size(entry, static_cast<la_int64_t>(data.size()));
      archive_write_header(writer, entry);
      archive_write_data(writer, data.data(), data.size());
      archive_entry_free(entry);
    }
    archive_write_close(writer);
    archive_write_free(writer);
  }
} // namespace

int main() {
  const auto sfo = paramSfo({{"CATEGORY", "DG"}, {"TITLE", "Genji\nDays of the Blade"}, {"TITLE_ID", "BCES00002"}});
  const auto title = borne::parseParamSfo(sfo);
  CHECK(title && title->title == "Genji Days of the Blade" && title->titleId == "BCES00002" && title->category == "DG");
  CHECK(!borne::parseParamSfo("not a PARAM.SFO at all"));
  CHECK(!borne::parseParamSfo(paramSfo({{"TITLE", "No Serial"}})));
  CHECK(!borne::parseParamSfo(sfo.substr(0, 30)));

  CHECK(borne::parsePs3FirmwareVersion("release:04.9000:\nbuild:68372,20221214:\n") == "4.90");
  CHECK(borne::parsePs3FirmwareVersion("release:4.8:") == "");
  CHECK(borne::parsePs3FirmwareVersion("nothing") == "");

  borne::Pad pad;
  pad.name = "DualSense Wireless Controller";
  pad.dolphinIndex = 1;
  const std::vector<borne::Pad> pads{pad};
  const std::string config = borne::rpcs3InputConfig(pads);
  CHECK(config.starts_with("Player 1 Input:\n  Handler: SDL\n  Device: \"DualSense Wireless Controller 2\"\n"));
  CHECK(config.contains("Player 4 Input:\n  Handler: \"Null\"\n"));

  char pattern[] = "/tmp/borne-playstation-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);

  // A disc folder, a disc image and, among RPCS3's installed games, a game and an update.
  const auto games = root / "ps3";
  writeFile(games / "Genji" / "PS3_GAME" / "PARAM.SFO", sfo);
  writeFile(games / "Genji" / "PS3_GAME" / "USRDIR" / "EBOOT.BIN", "boot");
  writeFile(games / "Genji" / "PS3_GAME" / "USRDIR" / "data.iso", "inside the game, no disc");
  writeIso(games / "Souls.iso", {{"PS3_GAME/PARAM.SFO", paramSfo({{"CATEGORY", "DG"}, {"TITLE", "DARK SOULS"}, {"TITLE_ID", "BLES01396"}})},
                                 {"PS3_GAME/ICON0.PNG", "icon"}});
  writeFile(games / "empty.iso", "no image");
  const auto installed = root / "dev_hdd0" / "game";
  writeFile(installed / "NPUB30217" / "PARAM.SFO", paramSfo({{"CATEGORY", "HG"}, {"TITLE", "Dragon's Lair"}, {"TITLE_ID", "NPUB30217"}}));
  writeFile(installed / "NPUB30217" / "ICON0.PNG", "icon");
  writeFile(installed / "BLES01396" / "PARAM.SFO", paramSfo({{"CATEGORY", "GD"}, {"TITLE", "DARK SOULS"}, {"TITLE_ID", "BLES01396"}}));
  std::filesystem::create_directories(installed / "TEST12345");

  // UMDs, and images that keep the title of their file name.
  const auto umds = root / "psp";
  writeIso(umds / "0566 - Dissidia.iso", {{"PSP_GAME/PARAM.SFO", paramSfo({{"CATEGORY", "UG"}, {"DISC_ID", "ULUS10566"}, {"TITLE", "DISSIDIA duodecim"}})},
                                          {"PSP_GAME/ICON0.PNG", "icon"}});
  writeFile(umds / "Patapon 3 (USA).cso", "compressed");
  writeFile(umds / "Patched (English).iso", "no image");
  writeFile(umds / "Game" / "PSP" / "GAME" / "ULUS10566" / "PARAM.PBP", "add-on");

  // PS2: an ISO with SYSTEM.CNF, a raw image named after its serial, and the .cue next to it.
  const auto ps2 = root / "ps2";
  writeIso(ps2 / "Agent Under Fire.iso", {{"SYSTEM.CNF", "BOOT2 = cdrom0:\\SLUS_204.48;1\r\nVER = 1.00\r\n"}});
  writeFile(ps2 / "Crash (USA) [SLUS-20238].bin", "raw sectors");
  writeFile(ps2 / "Crash (USA) [SLUS-20238].cue", "FILE");
  writeFile(ps2 / "Gran Turismo (USA) (Track 2).bin", "music");
  writeFile(ps2 / "covers" / "SLUS-20448.jpg", "cover");

  const auto cache = root / "cache" / "library.json";
  const auto noDisc = [](const std::filesystem::path&, borne::Game&) { return false; };
  auto scan = borne::scanLibrary({{"ps3", games}, {"psp", umds}}, cache, noDisc, installed);
  CHECK(scan.games.size() == 6);
  CHECK(scan.problems.size() == 2);
  CHECK(scan.games[0].title == "DARK SOULS" && scan.games[0].gameId == "BLES01396" && scan.games[0].file == games / "Souls.iso");
  CHECK(scan.games[1].title == "DISSIDIA duodecim" && scan.games[1].gameId == "ULUS10566" && scan.games[1].system == "psp");
  CHECK(scan.games[2].title == "Dragon's Lair" && scan.games[2].file == installed / "NPUB30217");
  CHECK(scan.games[3].title == "Genji Days of the Blade" && scan.games[3].gameId == "BCES00002" && scan.games[3].file == games / "Genji");
  CHECK(scan.games[4].title == "Patapon 3" && scan.games[4].gameId.empty());
  CHECK(scan.games[5].title == "Patched" && scan.games[5].system == "psp");

  const auto icons = borne::iconCacheFolder(cache.parent_path());
  CHECK(borne::gameIcon(scan.games[0], icons) == icons / "BLES01396.png");
  CHECK(borne::gameIcon(scan.games[1], icons) == icons / "ULUS10566.png");
  CHECK(borne::gameIcon(scan.games[2], icons) == installed / "NPUB30217" / "ICON0.PNG");
  CHECK(borne::gameIcon(scan.games[3], icons).empty());
  CHECK(borne::gameIcon(scan.games[4], icons).empty());

  CHECK(borne::parseSystemCnf("BOOT2 = cdrom0:\\SCES_524.12;1") == "SCES-52412");
  CHECK(borne::parseSystemCnf("BOOT = cdrom:\\SLPS_123.45;1") == "SLPS-12345");
  CHECK(borne::parseSystemCnf("BOOT2 = cdrom0:\\GAME.ELF;1").empty());
  CHECK(borne::serialFromName("Tekken (U) [SLUS-00006]") == "SLUS-00006");
  CHECK(borne::serialFromName("Tekken [U]").empty());
  auto ps2Scan = borne::scanLibrary({{"ps2", ps2}}, root / "cache2" / "library.json", noDisc);
  CHECK(ps2Scan.games.size() == 2);
  CHECK(ps2Scan.games[0].title == "Agent Under Fire" && ps2Scan.games[0].gameId == "SLUS-20448");
  CHECK(ps2Scan.games[1].title == "Crash" && ps2Scan.games[1].gameId == "SLUS-20238");
  CHECK(borne::ownCover(ps2Scan.games[0], ps2) == ps2 / "covers" / "SLUS-20448.jpg");

  // PS1: a cue sheet with its .bin, an ISO named in capitals, a disc with a CloneCD sheet next to
  // its cue sheet, a CHD and a cue sheet whose image is missing.
  const auto psx = root / "psx";
  writeFile(psx / "Crash Bandicoot (USA)" / "Crash Bandicoot (USA).cue", "FILE \"Crash Bandicoot (USA).bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n");
  writeIso(psx / "Crash Bandicoot (USA)" / "Crash Bandicoot (USA).bin", {{"SYSTEM.CNF", "BOOT = cdrom:\\SCUS_949.00;1\r\n"}});
  writeIso(psx / "ratchet and clank" / "RATCHET.ISO", {{"README.TXT", "no SYSTEM.CNF"}});
  writeFile(psx / "Broken" / "broken.iso", std::string(40000, '\0'));
  writeFile(psx / "Air Combat [SLUS-00001]" / "Air Combat.ccd", "[CloneCD]");
  writeFile(psx / "Air Combat [SLUS-00001]" / "Air Combat.cue", "FILE Air.img BINARY\n");
  writeFile(psx / "Air Combat [SLUS-00001]" / "Air.img", "raw");
  writeFile(psx / "Spyro the Dragon [SCUS-94228].chd", "MComprHD");
  writeFile(psx / "Tekken [SLUS-00006]" / "Tekken.cue", "FILE \"Tekken.bin\" BINARY\n");
  auto psxScan = borne::scanLibrary({{"psx", psx}}, root / "cache3" / "library.json", noDisc);
  CHECK(psxScan.games.size() == 4);
  CHECK(psxScan.problems.size() == 2);
  CHECK(std::ranges::count_if(psxScan.problems, [](const std::string& p) { return p.contains("broken.iso: not a disc image"); }) == 1);
  CHECK(std::ranges::count_if(psxScan.problems, [](const std::string& p) { return p.contains("Tekken.bin is missing"); }) == 1);
  CHECK(psxScan.games[0].title == "Air Combat" && psxScan.games[0].gameId == "SLUS-00001" && psxScan.games[0].file.extension() == ".cue");
  CHECK(psxScan.games[1].title == "Crash Bandicoot" && psxScan.games[1].gameId == "SCUS-94900");
  CHECK(psxScan.games[3].title == borne::titleFromFileName("ratchet and clank") && psxScan.games[3].gameId.empty());
  CHECK(psxScan.games[2].title == "Spyro the Dragon" && psxScan.games[2].gameId == "SCUS-94228");
  writeFile(psx / "Final Fantasy VII.m3u", "# discs\nFF7 (Disc 1).cue\nFF7 (Disc 2).cue\n");
  writeFile(psx / "FF7 (Disc 1).cue", "FILE \"FF7 (Disc 1).bin\" BINARY\n");
  CHECK(borne::psxDataFile(psx / "Final Fantasy VII.m3u") == psx / "FF7 (Disc 1).bin");

  // PS4: a game's folder, its update next to it, and a folder without eboot.bin.
  const auto ps4 = root / "ps4";
  writeFile(ps4 / "CUSA00001" / "eboot.bin", "boot");
  writeFile(ps4 / "CUSA00001" / "sce_sys" / "param.sfo", paramSfo({{"CATEGORY", "gd"}, {"TITLE", "Bloodborne"}, {"TITLE_ID", "CUSA00001"}}));
  writeFile(ps4 / "CUSA00001" / "sce_sys" / "icon0.png", "icon");
  writeFile(ps4 / "CUSA00001-UPDATE" / "eboot.bin", "boot");
  writeFile(ps4 / "CUSA00001-UPDATE" / "sce_sys" / "param.sfo", paramSfo({{"CATEGORY", "gp"}, {"TITLE", "Bloodborne"}, {"TITLE_ID", "CUSA00001"}}));
  writeFile(ps4 / "Saves" / "sce_sys" / "param.sfo", paramSfo({{"CATEGORY", "gd"}, {"TITLE", "Not a game"}, {"TITLE_ID", "CUSA99999"}}));
  auto ps4Scan = borne::scanLibrary({{"ps4", ps4}}, root / "cache4" / "library.json", noDisc);
  CHECK(ps4Scan.games.size() == 1 && ps4Scan.problems.empty());
  CHECK(ps4Scan.games[0].title == "Bloodborne" && ps4Scan.games[0].gameId == "CUSA00001" && ps4Scan.games[0].file == ps4 / "CUSA00001");
  CHECK(borne::gameIcon(ps4Scan.games[0], root / "icons") == ps4 / "CUSA00001" / "sce_sys" / "icon0.png");
  CHECK(borne::isPs4Game("gd") && borne::isPs4Game("gde") && !borne::isPs4Game("gp") && !borne::isPs4Game("ac"));

  // From the cache the second time, with the same result.
  scan = borne::scanLibrary({{"ps3", games}, {"psp", umds}}, cache, noDisc, installed);
  CHECK(scan.games.size() == 6 && scan.games[3].gameId == "BCES00002" && scan.games[1].gameId == "ULUS10566");

  std::filesystem::remove_all(root);
  return 0;
}
