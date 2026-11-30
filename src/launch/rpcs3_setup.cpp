#include "launch/rpcs3_setup.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <glib.h>
#include <set>
#include <sstream>
#include <vector>

namespace {
  std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(c)); });
    return text;
  }

  bool hasExtension(const std::filesystem::path& file, std::string_view extension) { return lower(file.extension().string()) == extension; }

  // rpcs3-nogui without a window, for an installation; why it failed is in its RPCS3.log.
  std::string runRpcs3(const char* option, const std::filesystem::path& file) {
    gchar* program = g_find_program_in_path("rpcs3-nogui");
    if (!program) {
      return "RPCS3 is not installed";
    }
    g_free(program);
    const std::string path = file.string();
    const char* argv[] = {"rpcs3-nogui", option, path.c_str(), nullptr};
    int status = 0;
    GError* error = nullptr;
    const bool ran = g_spawn_sync(
        nullptr, const_cast<char**>(argv), nullptr,
        static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL), nullptr, nullptr, nullptr,
        nullptr, &status, &error
    );
    std::string problem;
    if (!ran) {
      problem = std::format("RPCS3 did not start: {}", error->message);
    } else if (!g_spawn_check_wait_status(status, nullptr)) {
      problem = std::format("{}: RPCS3 could not install it", file.filename().string());
    }
    g_clear_error(&error);
    return problem;
  }

  std::filesystem::path versionFile(const std::filesystem::path& rpcs3Folder) { return rpcs3Folder / "dev_flash" / "vsh" / "etc" / "version.txt"; }
} // namespace

std::string borne::parsePs3FirmwareVersion(std::string_view text) {
  // release:04.9000:
  constexpr std::string_view kRelease = "release:";
  const auto at = text.find(kRelease);
  if (at == std::string_view::npos) {
    return {};
  }
  std::string_view number = text.substr(at + kRelease.size());
  number = number.substr(0, number.find(':'));
  const auto dot = number.find('.');
  if (dot == std::string_view::npos || dot == 0 || number.size() < dot + 3) {
    return {};
  }
  std::string_view major = number.substr(0, dot);
  while (major.size() > 1 && major.front() == '0') {
    major.remove_prefix(1);
  }
  const std::string_view minor = number.substr(dot + 1, 2);
  const auto digits = [](std::string_view part) { return std::ranges::all_of(part, [](char c) { return g_ascii_isdigit(c); }); };
  if (!digits(major) || !digits(minor)) {
    return {};
  }
  return std::format("{}.{}", major, minor);
}

std::string borne::ps3FirmwareVersion(const std::filesystem::path& rpcs3Folder) {
  std::ifstream in(versionFile(rpcs3Folder));
  std::stringstream text;
  text << in.rdbuf();
  return parsePs3FirmwareVersion(text.str());
}

std::expected<std::string, std::string> borne::installPs3Firmware(const std::filesystem::path& rpcs3Folder, const std::filesystem::path& pup) {
  if (auto problem = runRpcs3("--installfw", pup); !problem.empty()) {
    return std::unexpected(std::move(problem));
  }
  return ps3FirmwareVersion(rpcs3Folder);
}

std::expected<std::size_t, std::string> borne::installPs3Packages(const std::filesystem::path& rpcs3Folder, std::span<const std::filesystem::path> files) {
  std::vector<std::filesystem::path> packages;
  std::set<std::filesystem::path> licenses;
  std::error_code error;
  for (const auto& file : files) {
    if (hasExtension(file, ".pkg")) {
      packages.push_back(file);
      for (const auto& entry : std::filesystem::directory_iterator(file.parent_path(), error)) {
        if (entry.is_regular_file(error) && hasExtension(entry.path(), ".rap")) {
          licenses.insert(entry.path());
        }
      }
    } else if (hasExtension(file, ".rap")) {
      licenses.insert(file);
    }
  }
  if (packages.empty() && licenses.empty()) {
    return std::unexpected("Pick .pkg files, and their .rap files if they do not lie next to them");
  }

  // RPCS3 wants the extension in lower case.
  const auto exdata = rpcs3Folder / "dev_hdd0" / "home" / "00000001" / "exdata";
  std::filesystem::create_directories(exdata, error);
  for (const auto& license : licenses) {
    auto target = exdata / license.stem();
    target += ".rap";
    if (!std::filesystem::copy_file(license, target, std::filesystem::copy_options::overwrite_existing, error)) {
      return std::unexpected(std::format("{}: {}", license.filename().string(), error.message()));
    }
  }

  for (const auto& package : packages) {
    if (auto problem = runRpcs3("--installpkg", package); !problem.empty()) {
      return std::unexpected(std::move(problem));
    }
  }
  return packages.size();
}
