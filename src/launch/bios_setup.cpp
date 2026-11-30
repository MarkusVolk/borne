#include "launch/bios_setup.h"

#include "fs/xdg_dirs.h"

#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <format>
#include <fstream>
#include <glib.h>
#include <string_view>

namespace {
  constexpr std::array<std::string_view, 7> kPs2Files{".bin", ".rom0", ".rom1", ".rom2", ".erom", ".nvm", ".mec"};
  constexpr std::array<std::string_view, 1> kPsxFiles{".bin"};

  std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(c)); });
    return text;
  }

  // What a console's BIOS consists of: its images and the files that come with them.
  struct BiosKind {
    std::uintmax_t imageSize;
    std::span<const std::string_view> extensions;
    std::string_view missing;

    bool wants(const std::filesystem::path& name) const { return std::ranges::contains(extensions, lower(name.extension().string())); }
    bool isImage(const std::filesystem::path& name, std::uintmax_t size) const { return size == imageSize && lower(name.extension().string()) == ".bin"; }
  };

  const BiosKind kPs2{4 * 1024 * 1024, kPs2Files, "Pick a PS2 BIOS, a .bin file of 4 MiB, or a zip file with one"};
  const BiosKind kPsx{512 * 1024, kPsxFiles, "Pick a PlayStation BIOS, a .bin file of 512 KiB, or a zip file with one"};

  bool isZip(const std::filesystem::path& file) { return lower(file.extension().string()) == ".zip"; }

  // The BIOS files in a zip file; macOS's resource forks next to them are left out.
  std::expected<std::size_t, std::string> extractZip(const BiosKind& kind, const std::filesystem::path& zip, const std::filesystem::path& folder) {
    archive* reader = archive_read_new();
    archive_read_support_format_zip(reader);
    if (archive_read_open_filename(reader, zip.c_str(), 1 << 16) != ARCHIVE_OK) {
      archive_read_free(reader);
      return std::unexpected(std::format("{}: not a zip file", zip.filename().string()));
    }
    std::size_t images = 0;
    std::string problem;
    archive_entry* entry = nullptr;
    while (problem.empty() && archive_read_next_header(reader, &entry) == ARCHIVE_OK) {
      const std::filesystem::path path = archive_entry_pathname(entry);
      const auto name = path.filename();
      if (archive_entry_filetype(entry) != AE_IFREG || !kind.wants(name) || path.string().starts_with("__MACOSX") ||
          name.string().starts_with("._")) {
        continue;
      }
      std::ofstream out(folder / name, std::ios::binary | std::ios::trunc);
      const void* block = nullptr;
      size_t size = 0;
      la_int64_t offset = 0;
      std::uintmax_t written = 0;
      int status = ARCHIVE_OK;
      while ((status = archive_read_data_block(reader, &block, &size, &offset)) == ARCHIVE_OK) {
        out.write(static_cast<const char*>(block), static_cast<std::streamsize>(size));
        written += size;
      }
      if (status != ARCHIVE_EOF || !out) {
        problem = std::format("{}: {}", name.string(), archive_error_string(reader) ? archive_error_string(reader) : "cannot write it");
      } else if (kind.isImage(name, written)) {
        ++images;
      }
    }
    archive_read_free(reader);
    if (!problem.empty()) {
      return std::unexpected(problem);
    }
    return images;
  }

  std::expected<std::size_t, std::string> install(const BiosKind& kind, const std::filesystem::path& folder, std::span<const std::filesystem::path> files) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    std::size_t images = 0;
    for (const auto& file : files) {
      if (isZip(file)) {
        auto extracted = extractZip(kind, file, folder);
        if (!extracted) {
          return extracted;
        }
        images += *extracted;
      } else if (kind.wants(file.filename())) {
        if (!std::filesystem::copy_file(file, folder / file.filename(), std::filesystem::copy_options::overwrite_existing, error)) {
          return std::unexpected(std::format("{}: {}", file.filename().string(), error.message()));
        }
        images += kind.isImage(file.filename(), std::filesystem::file_size(file, error)) ? 1 : 0;
      }
    }
    if (images == 0) {
      return std::unexpected(std::string(kind.missing));
    }
    return images;
  }

  std::vector<std::filesystem::path> images(const BiosKind& kind, const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> found;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
      if (entry.is_regular_file(error) && kind.isImage(entry.path().filename(), entry.file_size(error))) {
        found.push_back(entry.path());
      }
    }
    std::ranges::sort(found);
    return found;
  }

  // The region of a PlayStation model number: SCPH-1000, 3000, 5500, 7000, 9000 and 100 are
  // Japanese, SCPH-1001, 5501, 7001, 7003 and 101 North American, SCPH-1002, 5502, 5552, 7002 and
  // 102 European.
  char psxRegion(const std::filesystem::path& image) {
    std::string digits;
    for (const char c : image.stem().string()) {
      if (g_ascii_isdigit(c)) {
        digits += c;
      }
    }
    if (digits.empty()) {
      return 0;
    }
    if (digits.ends_with('0')) {
      return 'j';
    }
    return (digits.ends_with('1') || digits.ends_with('3')) ? 'n' : digits.ends_with('2') ? 'e' : 0;
  }
} // namespace

std::filesystem::path borne::ps2BiosFolder() { return configHome() / "PCSX2" / "bios"; }

std::size_t borne::ps2BiosCount(const std::filesystem::path& folder) { return images(kPs2, folder).size(); }

std::expected<std::size_t, std::string> borne::installPs2Bios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files) {
  return install(kPs2, folder, files);
}

std::filesystem::path borne::psxBiosFolder() { return std::filesystem::path(g_get_home_dir()) / ".mednafen" / "firmware"; }

std::vector<std::filesystem::path> borne::psxBiosImages(const std::filesystem::path& folder) { return images(kPsx, folder); }

std::expected<std::size_t, std::string> borne::installPsxBios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files) {
  return install(kPsx, folder, files);
}

borne::PsxBios borne::psxBiosByRegion(std::span<const std::filesystem::path> images) {
  PsxBios bios;
  for (const auto& image : images) {
    const char region = psxRegion(image);
    auto& slot = region == 'j' ? bios.jp : region == 'n' ? bios.na : region == 'e' ? bios.eu : bios.na;
    if (slot.empty() && region != 0) {
      slot = image;
    }
  }
  // Mednafen picks the image by the game's region; one of another region boots it all the same.
  std::filesystem::path any = !bios.na.empty() ? bios.na : !bios.eu.empty() ? bios.eu : bios.jp;
  if (any.empty() && !images.empty()) {
    any = images.front();
  }
  for (auto* slot : {&bios.jp, &bios.na, &bios.eu}) {
    if (slot->empty()) {
      *slot = any;
    }
  }
  return bios;
}
