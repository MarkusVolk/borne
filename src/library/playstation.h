#pragma once

#include "library/game.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace borne {
  // What PARAM.SFO tells about a PS3 or PSP game.
  struct PsfTitle {
    std::string title;
    // The serial, like BLES01396, NPUB30217 or ULUS10566.
    std::string titleId;
    // On the PS3 DG for a disc, HG for a game installed from a package, GD for an update or other game data.
    std::string category;
  };

  std::optional<PsfTitle> parseParamSfo(std::string_view data);
  std::optional<PsfTitle> readParamSfo(const std::filesystem::path& file);

  // A folder a PS3 disc was copied into: it holds PS3_GAME/PARAM.SFO.
  bool isPs3DiscFolder(const std::filesystem::path& folder);

  // PARAM.SFO of an ISO 9660 disc image (2048 byte or raw CD sectors), in <gameFolder> - PS3_GAME on a PS3 disc, PSP_GAME on a UMD; its
  // ICON0.PNG is written to <iconFolder>/<serial>.png. Empty when the image holds no such game.
  std::optional<PsfTitle> readDiscImage(const std::filesystem::path& image, std::string_view gameFolder, const std::filesystem::path& iconFolder);

  // The serial of a PlayStation disc, like SLUS-20448, from the BOOT2 (PS2) or BOOT (PS1) line of
  // SYSTEM.CNF: cdrom0:\\SLUS_204.48;1 gives SLUS-20448. Empty when there is none.
  std::string parseSystemCnf(std::string_view text);
  // Whether the file is an ISO 9660 disc image, of 2048 byte or raw CD sectors.
  bool isIso9660(const std::filesystem::path& image);
  // That serial from SYSTEM.CNF of a disc image of 2048 byte or raw CD sectors.
  std::string discSerial(const std::filesystem::path& image);
  // A serial in [brackets] of a file or folder name, as Redump's names and many collections carry it.
  std::string serialFromName(std::string_view name);
  // A PS2 disc's serial: from SYSTEM.CNF, else from its file name.
  std::string ps2Serial(const std::filesystem::path& image);

  // The file with the data of a PS1 disc: the first file of a cue sheet, the .img of a CloneCD
  // .ccd, the first disc of an .m3u playlist, or the image itself. Empty when a sheet names none.
  std::filesystem::path psxDataFile(const std::filesystem::path& image);
  // A cue sheet for a disc image named .iso, which Mednafen cannot load on its own: of raw CD
  // sectors in their mode, else of 2048 byte sectors. It names the image without a folder, as
  // Mednafen refuses a sheet that points elsewhere.
  std::string isoCueSheet(const std::filesystem::path& iso);
  // That sheet in `folder`, next to a link to the image; returns the sheet. Throws when it fails.
  std::filesystem::path writeIsoSheet(const std::filesystem::path& iso, const std::filesystem::path& folder);

  // Where the icons taken from disc images are kept, in Borne's cache folder.
  std::filesystem::path iconCacheFolder(const std::filesystem::path& cacheFolder);
  // The picture a PlayStation game brings along: ICON0.PNG of a disc folder or an installed game, or
  // the one taken from its disc image. Empty when there is none.
  std::filesystem::path gameIcon(const Game& game, const std::filesystem::path& iconFolder);
} // namespace borne
