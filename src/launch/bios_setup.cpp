#include "launch/bios_setup.h"

#include "fs/xdg_dirs.h"
#include "launch/emulators.h"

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
} // namespace

std::filesystem::path borne::ps2BiosFolder() { return configHome() / "PCSX2" / "bios"; }

std::size_t borne::ps2BiosCount(const std::filesystem::path& folder) { return images(kPs2, folder).size(); }

std::expected<std::size_t, std::string> borne::installPs2Bios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files) {
  return install(kPs2, folder, files);
}

std::filesystem::path borne::psxBiosFolder() { return goosestationDataFolder() / "bios"; }

std::vector<std::filesystem::path> borne::psxBiosImages(const std::filesystem::path& folder) { return images(kPsx, folder); }

std::expected<std::size_t, std::string> borne::installPsxBios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files) {
  return install(kPsx, folder, files);
}
