#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>

namespace borne {
  struct EdenStatus {
    // prod.keys is there; without it Eden cannot read a game.
    bool keys = false;
    // The firmware files in the system NAND; none means no firmware.
    std::size_t firmware = 0;
  };

  // Eden's data folder, $XDG_DATA_HOME/eden.
  std::filesystem::path edenDataFolder();
  EdenStatus edenStatus(const std::filesystem::path& data);

  // Copies the key files among `files`, those ending in .keys and key_retail.bin, into keys/, and
  // those inside zip files among them.
  // Returns how many were copied, or why none was.
  std::expected<std::size_t, std::string> installEdenKeys(const std::filesystem::path& data, std::span<const std::filesystem::path> files);

  // Replaces the firmware with the .nca files among `sources`: picked files, the files of a folder
  // and its subfolders, or the contents of a zip file. The firmware there stays when they hold no
  // .nca file. Returns how many were installed.
  std::expected<std::size_t, std::string> installEdenFirmware(const std::filesystem::path& data, std::span<const std::filesystem::path> sources);
} // namespace borne
