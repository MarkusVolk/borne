#include "launch/eden_setup.h"

#include "fs/xdg_dirs.h"

#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <format>
#include <fstream>
#include <glib.h>
#include <vector>

namespace {
  std::filesystem::path registeredFolder(const std::filesystem::path& data) { return data / "nand" / "system" / "Contents" / "registered"; }

  bool isNca(const std::string& name) {
    std::string lower = name;
    std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(c)); });
    return lower.ends_with(".nca");
  }

  bool isKeyFile(const std::string& name) { return name.ends_with(".keys") || name == "key_retail.bin"; }

  archive* openZip(const std::filesystem::path& source) {
    archive* reader = archive_read_new();
    archive_read_support_format_zip(reader);
    if (archive_read_open_filename(reader, source.c_str(), 1 << 16) != ARCHIVE_OK) {
      archive_read_free(reader);
      return nullptr;
    }
    return reader;
  }

  // Writes the data of the entry the reader stands at to `file`; empty on success, else why not.
  std::string extractEntry(archive* reader, const std::filesystem::path& file) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    const void* block = nullptr;
    size_t size = 0;
    la_int64_t offset = 0;
    int status = ARCHIVE_OK;
    while ((status = archive_read_data_block(reader, &block, &size, &offset)) == ARCHIVE_OK) {
      out.write(static_cast<const char*>(block), static_cast<std::streamsize>(size));
    }
    if (status != ARCHIVE_EOF) {
      return std::format("{}: {}", file.filename().string(), archive_error_string(reader));
    }
    return out ? std::string() : std::format("{}: cannot be written", file.filename().string());
  }

  bool isZip(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    char magic[4] = {};
    in.read(magic, sizeof(magic));
    return in.gcount() == 4 && magic[0] == 'P' && magic[1] == 'K' && magic[2] == 3 && magic[3] == 4;
  }

  // Empties the firmware folder of its .nca files, keeping anything else Eden put there.
  std::expected<void, std::string> clearFirmware(const std::filesystem::path& folder) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
      return std::unexpected(std::format("{}: {}", folder.string(), error.message()));
    }
    std::vector<std::filesystem::path> old;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
      if (isNca(entry.path().filename().string())) {
        old.push_back(entry.path());
      }
    }
    for (const auto& file : old) {
      std::filesystem::remove(file, error);
    }
    return {};
  }

  std::expected<std::size_t, std::string> firmwareFromFiles(const std::filesystem::path& target, std::span<const std::filesystem::path> sources) {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto& source : sources) {
      if (!std::filesystem::is_directory(source, error)) {
        if (isNca(source.filename().string())) {
          files.push_back(source);
        }
        continue;
      }
      for (auto it = std::filesystem::recursive_directory_iterator(source, std::filesystem::directory_options::skip_permission_denied, error);
           !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
        if (it->is_regular_file(error) && isNca(it->path().filename().string())) {
          files.push_back(it->path());
        }
      }
    }
    if (files.empty()) {
      return std::unexpected("No .nca file among them");
    }
    if (auto cleared = clearFirmware(target); !cleared) {
      return std::unexpected(cleared.error());
    }
    for (const auto& file : files) {
      std::filesystem::copy_file(file, target / file.filename(), std::filesystem::copy_options::overwrite_existing, error);
      if (error) {
        return std::unexpected(std::format("{}: {}", file.filename().string(), error.message()));
      }
    }
    return files.size();
  }

  std::expected<std::size_t, std::string> firmwareFromZip(const std::filesystem::path& target, const std::filesystem::path& source) {
    // A first pass only counts, so a zip without firmware leaves the installed one alone.
    archive* reader = openZip(source);
    if (!reader) {
      return std::unexpected(std::format("{} cannot be read", source.filename().string()));
    }
    std::size_t found = 0;
    archive_entry* entry = nullptr;
    while (archive_read_next_header(reader, &entry) == ARCHIVE_OK) {
      if (archive_entry_filetype(entry) == AE_IFREG && isNca(archive_entry_pathname(entry))) {
        ++found;
      }
    }
    archive_read_free(reader);
    if (found == 0) {
      return std::unexpected(std::format("{} has no .nca files", source.filename().string()));
    }
    if (auto cleared = clearFirmware(target); !cleared) {
      return std::unexpected(cleared.error());
    }
    reader = openZip(source);
    if (!reader) {
      return std::unexpected(std::format("{} cannot be read", source.filename().string()));
    }
    std::size_t written = 0;
    std::string problem;
    while (problem.empty() && archive_read_next_header(reader, &entry) == ARCHIVE_OK) {
      if (archive_entry_filetype(entry) == AE_IFREG && isNca(archive_entry_pathname(entry))) {
        problem = extractEntry(reader, target / std::filesystem::path(archive_entry_pathname(entry)).filename());
        ++written;
      }
    }
    archive_read_free(reader);
    if (!problem.empty()) {
      return std::unexpected(problem);
    }
    return written;
  }

  std::expected<std::size_t, std::string> keysFromZip(const std::filesystem::path& folder, const std::filesystem::path& source) {
    archive* reader = openZip(source);
    if (!reader) {
      return std::unexpected(std::format("{} cannot be read", source.filename().string()));
    }
    std::size_t written = 0;
    std::string problem;
    archive_entry* entry = nullptr;
    while (problem.empty() && archive_read_next_header(reader, &entry) == ARCHIVE_OK) {
      const auto name = std::filesystem::path(archive_entry_pathname(entry)).filename().string();
      if (archive_entry_filetype(entry) == AE_IFREG && isKeyFile(name)) {
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        problem = extractEntry(reader, folder / name);
        ++written;
      }
    }
    archive_read_free(reader);
    if (!problem.empty()) {
      return std::unexpected(problem);
    }
    return written;
  }
} // namespace

std::filesystem::path borne::edenDataFolder() { return dataHome() / "eden"; }

borne::EdenStatus borne::edenStatus(const std::filesystem::path& data) {
  EdenStatus status;
  std::error_code error;
  status.keys = std::filesystem::is_regular_file(data / "keys" / "prod.keys", error);
  for (const auto& entry : std::filesystem::directory_iterator(registeredFolder(data), error)) {
    if (isNca(entry.path().filename().string())) {
      ++status.firmware;
    }
  }
  return status;
}

std::expected<std::size_t, std::string> borne::installEdenKeys(const std::filesystem::path& data, std::span<const std::filesystem::path> files) {
  const auto folder = data / "keys";
  std::error_code error;
  std::size_t copied = 0;
  for (const auto& file : files) {
    const std::string name = file.filename().string();
    if (!isKeyFile(name)) {
      if (isZip(file)) {
        auto extracted = keysFromZip(folder, file);
        if (!extracted) {
          return extracted;
        }
        copied += *extracted;
      }
      continue;
    }
    std::filesystem::create_directories(folder, error);
    std::filesystem::copy_file(file, folder / name, std::filesystem::copy_options::overwrite_existing, error);
    if (error) {
      return std::unexpected(std::format("{}: {}", name, error.message()));
    }
    ++copied;
  }
  if (copied == 0) {
    return std::unexpected("No key file among them: prod.keys, title.keys or key_retail.bin, or a zip file with them");
  }
  return copied;
}

std::expected<std::size_t, std::string> borne::installEdenFirmware(const std::filesystem::path& data, std::span<const std::filesystem::path> sources) {
  if (sources.size() == 1 && isZip(sources.front())) {
    return firmwareFromZip(registeredFolder(data), sources.front());
  }
  return firmwareFromFiles(registeredFolder(data), sources);
}
