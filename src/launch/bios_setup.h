#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace borne {
  // PCSX2's BIOS folder, which pcsx2-qt and pcsx2-nogui share.
  std::filesystem::path ps2BiosFolder();
  // How many BIOS images, files of 4 MiB, the folder holds.
  std::size_t ps2BiosCount(const std::filesystem::path& folder);
  // Copies the BIOS images among `files`, and those in zip files among them, into the folder, with
  // the files that belong to them (.nvm, .mec, .rom1 and the like). Returns how many images were copied.
  std::expected<std::size_t, std::string> installPs2Bios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files);

  // shadPS4's folder for the system modules of the PS4's firmware, which some games need.
  std::filesystem::path ps4ModuleFolder();
  // How many modules, .sprx files, the folder holds.
  std::size_t ps4ModuleCount(const std::filesystem::path& folder);
  // Copies the .sprx files among `files`, and those in zip files among them, into the folder.
  // Returns how many were copied.
  std::expected<std::size_t, std::string> installPs4Modules(const std::filesystem::path& folder, std::span<const std::filesystem::path> files);

  // GooseStation's BIOS folder, where it picks the image for a game's region itself.
  std::filesystem::path psxBiosFolder();
  // The PlayStation BIOS images, .bin files of 512 KiB, in the folder, sorted by name.
  std::vector<std::filesystem::path> psxBiosImages(const std::filesystem::path& folder);
  // Copies the PlayStation BIOS images among `files`, and those in zip files among them, into the
  // folder. Returns how many were copied.
  std::expected<std::size_t, std::string> installPsxBios(const std::filesystem::path& folder, std::span<const std::filesystem::path> files);
} // namespace borne
