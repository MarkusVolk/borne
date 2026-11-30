#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace borne {
  // The firmware version RPCS3 has installed, like 4.90; empty without firmware.
  std::string ps3FirmwareVersion(const std::filesystem::path& rpcs3Folder);
  // The version in the text of dev_flash/vsh/etc/version.txt; empty when it names none.
  std::string parsePs3FirmwareVersion(std::string_view text);

  // Installs a PS3UPDAT.PUP with rpcs3-nogui. Returns the version installed now, or why there is none.
  std::expected<std::string, std::string> installPs3Firmware(const std::filesystem::path& rpcs3Folder, const std::filesystem::path& pup);

  // Installs the .pkg files among `files` with rpcs3-nogui and copies the .rap licenses among them, and
  // those next to the packages, to dev_hdd0/home/00000001/exdata, where RPCS3 looks for them.
  // Returns how many packages were installed, or why not all were.
  std::expected<std::size_t, std::string> installPs3Packages(const std::filesystem::path& rpcs3Folder, std::span<const std::filesystem::path> files);
} // namespace borne
