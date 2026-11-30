#include "library/playstation.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <fstream>
#include <glib.h>

namespace {
  // PARAM.SFO is small; a larger file is something else.
  constexpr std::size_t kMaxSfoSize = 64 * 1024;
  constexpr std::size_t kMaxIconSize = 4 * 1024 * 1024;
  constexpr std::uint16_t kUtf8 = 0x0204;
  constexpr std::uint16_t kUtf8Special = 0x0004;

  std::uint32_t read32(std::string_view data, std::size_t at) {
    const auto byte = [&data, at](std::size_t i) { return static_cast<std::uint32_t>(static_cast<unsigned char>(data[at + i])); };
    return byte(0) | (byte(1) << 8) | (byte(2) << 16) | (byte(3) << 24);
  }

  std::uint16_t read16(std::string_view data, std::size_t at) {
    return static_cast<std::uint16_t>(static_cast<unsigned char>(data[at]) | (static_cast<unsigned char>(data[at + 1]) << 8));
  }

  constexpr std::size_t kSector = 2048;

  // An ISO 9660 disc in a file: of 2048 byte sectors, or raw CD sectors of 2352 bytes whose user data
  // begins after the sync and header, at 16 (mode 1) or 24 (mode 2).
  struct IsoImage {
    std::ifstream in;
    std::size_t sectorSize = kSector;
    std::size_t dataOffset = 0;
  };

  // A file or folder on the disc.
  struct IsoEntry {
    std::uint32_t lba = 0;
    std::uint32_t size = 0;
    bool folder = false;
  };

  std::string readAt(std::ifstream& in, std::uint64_t offset, std::size_t size) {
    std::string data(size, '\0');
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    in.read(data.data(), static_cast<std::streamsize>(size));
    data.resize(static_cast<std::size_t>(in.gcount()));
    return data;
  }

  // `size` bytes of user data from sector `lba` on.
  std::string readData(IsoImage& image, std::uint32_t lba, std::size_t size) {
    if (image.sectorSize == kSector) {
      return readAt(image.in, std::uint64_t{lba} * kSector, size);
    }
    std::string data;
    for (std::uint64_t sector = lba; data.size() < size; ++sector) {
      const std::string part = readAt(image.in, sector * image.sectorSize + image.dataOffset, std::min(kSector, size - data.size()));
      if (part.empty()) {
        break;
      }
      data += part;
    }
    return data;
  }

  // The entry the 33 bytes and more of a directory record describe.
  IsoEntry recordEntry(std::string_view record) {
    return {.lba = read32(record, 2), .size = read32(record, 10), .folder = (record[25] & 2) != 0};
  }

  // The root folder of the primary volume descriptor, at sector 16; nothing when the image is no
  // ISO 9660 disc in one of the sector layouts.
  std::optional<IsoEntry> isoRoot(IsoImage& image) {
    struct Layout {
      std::size_t sectorSize;
      std::size_t dataOffset;
    };
    static constexpr std::array<Layout, 3> kLayouts{{{kSector, 0}, {2352, 24}, {2352, 16}}};
    for (const Layout& layout : kLayouts) {
      image.sectorSize = layout.sectorSize;
      image.dataOffset = layout.dataOffset;
      const std::string descriptor = readData(image, 16, kSector);
      if (descriptor.size() >= 190 && descriptor[0] == 1 && descriptor.substr(1, 5) == "CD001") {
        return recordEntry(std::string_view(descriptor).substr(156, 34));
      }
    }
    return std::nullopt;
  }

  // An entry of a folder by its name, upper case and without the ;1 version of files.
  std::optional<IsoEntry> isoChild(IsoImage& image, const IsoEntry& folder, std::string_view name) {
    // Folders of the game discs are small; a large one is a damaged image.
    if (!folder.folder || folder.size > (1U << 20)) {
      return std::nullopt;
    }
    const std::string records = readData(image, folder.lba, folder.size);
    for (std::size_t at = 0; at + 33 < records.size();) {
      const auto length = static_cast<unsigned char>(records[at]);
      if (length == 0) {
        // Records do not cross sectors; the rest of this one is padding.
        at = (at / kSector + 1) * kSector;
        continue;
      }
      const std::string_view record = std::string_view(records).substr(at, length);
      const std::size_t nameLength = static_cast<unsigned char>(record.size() > 32 ? record[32] : 0);
      if (record.size() >= 33 + nameLength) {
        std::string_view entryName = record.substr(33, nameLength);
        entryName = entryName.substr(0, entryName.find(';'));
        if (entryName.size() == name.size() && std::ranges::equal(entryName, name, [](char a, char b) { return g_ascii_toupper(a) == b; })) {
          return recordEntry(record);
        }
      }
      at += length;
    }
    return std::nullopt;
  }

  std::string readIsoFile(IsoImage& image, const std::optional<IsoEntry>& file, std::size_t limit) {
    return file && !file->folder && file->size <= limit ? readData(image, file->lba, file->size) : std::string();
  }
} // namespace

std::optional<borne::PsfTitle> borne::parseParamSfo(std::string_view data) {
  if (data.size() < 20 || data.substr(0, 4) != std::string_view("\0PSF", 4)) {
    return std::nullopt;
  }
  const std::uint32_t keys = read32(data, 8);
  const std::uint32_t values = read32(data, 12);
  const std::uint32_t count = read32(data, 16);
  if (count > (data.size() - 20) / 16) {
    return std::nullopt;
  }
  PsfTitle title;
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::size_t index = 20 + std::size_t{i} * 16;
    const std::size_t keyAt = std::size_t{keys} + read16(data, index);
    const std::uint16_t format = read16(data, index + 2);
    const std::uint32_t length = read32(data, index + 4);
    const std::size_t valueAt = std::size_t{values} + read32(data, index + 12);
    if (keyAt >= data.size() || valueAt > data.size() || length > data.size() - valueAt ||
        (format != kUtf8 && format != kUtf8Special)) {
      continue;
    }
    const std::string_view rest = data.substr(keyAt);
    const std::string_view key = rest.substr(0, rest.find('\0'));
    std::string value(data.substr(valueAt, length));
    value.erase(std::ranges::find(value, '\0'), value.end());
    if (key == "TITLE") {
      // Long titles are broken onto two lines for the PS3's menu.
      std::ranges::replace(value, '\n', ' ');
      title.title = std::move(value);
    } else if (key == "TITLE_ID" || (key == "DISC_ID" && title.titleId.empty())) {
      // The PSP names its serial DISC_ID.
      title.titleId = std::move(value);
    } else if (key == "CATEGORY") {
      title.category = std::move(value);
    }
  }
  if (title.titleId.empty()) {
    return std::nullopt;
  }
  return title;
}

std::optional<borne::PsfTitle> borne::readParamSfo(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) {
    return std::nullopt;
  }
  std::string data(kMaxSfoSize + 1, '\0');
  in.read(data.data(), static_cast<std::streamsize>(data.size()));
  data.resize(static_cast<std::size_t>(in.gcount()));
  return data.size() > kMaxSfoSize ? std::nullopt : parseParamSfo(data);
}

bool borne::isPs3DiscFolder(const std::filesystem::path& folder) {
  std::error_code error;
  return std::filesystem::is_regular_file(folder / "PS3_GAME" / "PARAM.SFO", error);
}

std::optional<borne::PsfTitle> borne::readDiscImage(const std::filesystem::path& image, std::string_view gameFolder, const std::filesystem::path& iconFolder) {
  IsoImage disc{.in = std::ifstream(image, std::ios::binary)};
  const auto root = disc.in ? isoRoot(disc) : std::nullopt;
  const auto folder = root ? isoChild(disc, *root, gameFolder) : std::nullopt;
  if (!folder) {
    return std::nullopt;
  }
  auto title = parseParamSfo(readIsoFile(disc, isoChild(disc, *folder, "PARAM.SFO"), kMaxSfoSize));
  if (!title) {
    return std::nullopt;
  }
  if (const std::string picture = readIsoFile(disc, isoChild(disc, *folder, "ICON0.PNG"), kMaxIconSize); !picture.empty()) {
    std::error_code error;
    std::filesystem::create_directories(iconFolder, error);
    const auto icon = iconFolder / (title->titleId + ".png");
    g_file_set_contents(icon.c_str(), picture.data(), static_cast<gssize>(picture.size()), nullptr);
  }
  return title;
}

std::string borne::parseSystemCnf(std::string_view text) {
  auto boot = text.find("BOOT2");
  if (boot == std::string_view::npos) {
    boot = text.find("BOOT");
  }
  if (boot == std::string_view::npos) {
    return {};
  }
  std::string_view line = text.substr(boot);
  line = line.substr(0, line.find_first_of("\r\n"));
  const auto slash = line.find_last_of("\\:/");
  if (slash == std::string_view::npos) {
    return {};
  }
  std::string serial;
  for (const char c : line.substr(slash + 1)) {
    if (c == ';') {
      break;
    }
    if (c != '.') {
      serial += c == '_' ? '-' : static_cast<char>(g_ascii_toupper(c));
    }
  }
  // Four letters, a dash, five digits.
  const bool shaped = serial.size() == 10 && serial[4] == '-' &&
                      std::ranges::all_of(serial.substr(0, 4), [](char c) { return g_ascii_isalpha(c); }) &&
                      std::ranges::all_of(serial.substr(5), [](char c) { return g_ascii_isdigit(c); });
  return shaped ? serial : std::string();
}

bool borne::isIso9660(const std::filesystem::path& image) {
  IsoImage disc{.in = std::ifstream(image, std::ios::binary)};
  return disc.in && isoRoot(disc);
}

std::string borne::discSerial(const std::filesystem::path& image) {
  IsoImage disc{.in = std::ifstream(image, std::ios::binary)};
  const auto root = disc.in ? isoRoot(disc) : std::nullopt;
  return root ? parseSystemCnf(readIsoFile(disc, isoChild(disc, *root, "SYSTEM.CNF"), 4096)) : std::string();
}

std::string borne::serialFromName(std::string_view name) {
  for (std::size_t at = name.find('['); at != std::string_view::npos; at = name.find('[', at + 1)) {
    const auto end = name.find(']', at);
    if (end != std::string_view::npos && end - at == 11) {
      if (auto serial = parseSystemCnf(std::format("BOOT = cdrom:\\{};1", name.substr(at + 1, 10))); !serial.empty()) {
        return serial;
      }
    }
  }
  return {};
}

std::string borne::ps2Serial(const std::filesystem::path& image) {
  auto serial = discSerial(image);
  return serial.empty() ? serialFromName(image.stem().string()) : serial;
}

std::filesystem::path borne::psxDataFile(const std::filesystem::path& image) {
  std::string extension = image.extension().string();
  std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(c)); });
  if (extension == ".ccd") {
    return std::filesystem::path(image).replace_extension(".img");
  }
  if (extension != ".cue" && extension != ".m3u") {
    return image;
  }
  // The first file a cue sheet names, or the first disc of a playlist.
  std::ifstream in(image);
  std::string line;
  while (std::getline(in, line)) {
    std::string_view text = line;
    text.remove_prefix(std::min(text.find_first_not_of(" \t"), text.size()));
    while (!text.empty() && (text.back() == '\r' || text.back() == ' ')) {
      text.remove_suffix(1);
    }
    if (extension == ".m3u") {
      if (!text.empty() && !text.starts_with('#')) {
        return psxDataFile(image.parent_path() / text);
      }
    } else if (text.starts_with("FILE ")) {
      text.remove_prefix(5);
      if (text.starts_with('"')) {
        text = text.substr(1, text.find('"', 1) - 1);
      } else {
        text = text.substr(0, text.find(' '));
      }
      return image.parent_path() / text;
    }
  }
  return {};
}

std::string borne::isoCueSheet(const std::filesystem::path& iso) {
  // Raw CD sectors begin with the sync pattern and give their mode in byte 15.
  std::ifstream in(iso, std::ios::binary);
  const std::string head = readAt(in, 0, 16);
  constexpr std::string_view kSync("\x00\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\x00", 12);
  const bool raw = head.size() == 16 && head.starts_with(kSync) && (head[15] == 1 || head[15] == 2);
  const std::string track = raw ? std::format("MODE{}/2352", static_cast<int>(head[15])) : std::string("MODE1/2048");
  return std::format("FILE \"{}\" BINARY\n  TRACK 01 {}\n    INDEX 01 00:00:00\n", iso.filename().string(), track);
}

std::filesystem::path borne::writeIsoSheet(const std::filesystem::path& iso, const std::filesystem::path& folder) {
  std::filesystem::create_directories(folder);
  const auto link = folder / iso.filename();
  std::error_code error;
  std::filesystem::remove(link, error);
  std::filesystem::create_symlink(iso, link);
  const auto sheet = std::filesystem::path(link).replace_extension(".cue");
  std::ofstream out(sheet, std::ios::trunc);
  out << isoCueSheet(iso);
  if (!out) {
    throw std::runtime_error(std::format("cannot write {}", sheet.string()));
  }
  return sheet;
}

std::filesystem::path borne::iconCacheFolder(const std::filesystem::path& cacheFolder) { return cacheFolder / "icons"; }

std::filesystem::path borne::gameIcon(const Game& game, const std::filesystem::path& iconFolder) {
  std::error_code error;
  for (const auto& candidate : {game.file / "PS3_GAME" / "ICON0.PNG", game.file / "ICON0.PNG"}) {
    if (std::filesystem::is_regular_file(candidate, error)) {
      return candidate;
    }
  }
  if (game.gameId.empty()) {
    return {};
  }
  auto taken = iconFolder / (game.gameId + ".png");
  return std::filesystem::is_regular_file(taken, error) ? taken : std::filesystem::path();
}
