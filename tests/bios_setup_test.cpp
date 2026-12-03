#include "check.h"
#include "launch/bios_setup.h"

#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <string>
#include <vector>

namespace {
  void writeZip(const std::filesystem::path& file, const std::vector<std::pair<std::string, std::string>>& entries) {
    archive* writer = archive_write_new();
    archive_write_set_format_zip(writer);
    archive_write_open_filename(writer, file.c_str());
    for (const auto& [name, data] : entries) {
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
  char pattern[] = "/tmp/borne-ps2-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  const auto bios = root / "PCSX2" / "bios";
  const std::string image(4 * 1024 * 1024, 'B');

  std::ofstream(root / "scph39001.bin", std::ios::binary) << image;
  std::ofstream(root / "scph39001.NVM", std::ios::binary) << "nvm";
  std::ofstream(root / "notes.txt") << "text";
  writeZip(root / "bios.zip", {{"SCPH-70004.BIN", image}, {"SCPH-70004.MEC", "mec"}, {"__MACOSX/._SCPH-70004.BIN", "fork"}, {"readme.txt", "x"}});

  CHECK(borne::ps2BiosCount(bios) == 0);
  const std::vector<std::filesystem::path> files{root / "scph39001.bin", root / "scph39001.NVM", root / "notes.txt", root / "bios.zip"};
  const auto installed = borne::installPs2Bios(bios, files);
  CHECK(installed && *installed == 2);
  CHECK(borne::ps2BiosCount(bios) == 2);
  CHECK(std::filesystem::exists(bios / "scph39001.NVM") && std::filesystem::exists(bios / "SCPH-70004.MEC"));
  CHECK(!std::filesystem::exists(bios / "notes.txt") && !std::filesystem::exists(bios / "readme.txt"));
  CHECK(!std::filesystem::exists(bios / "._SCPH-70004.BIN"));

  const std::vector<std::filesystem::path> nothing{root / "notes.txt"};
  CHECK(!borne::installPs2Bios(bios, nothing));

  const auto firmware = root / "goosestation" / "bios";
  std::ofstream(root / "SCPH1001.BIN", std::ios::binary) << std::string(512 * 1024, 'P');
  writeZip(root / "psx.zip", {{"scph5500.bin", std::string(512 * 1024, 'J')}, {"scph5500.txt", "x"}});
  const std::vector<std::filesystem::path> psxFiles{root / "SCPH1001.BIN", root / "psx.zip", root / "scph39001.bin"};
  const auto psxInstalled = borne::installPsxBios(firmware, psxFiles);
  CHECK(psxInstalled && *psxInstalled == 2);
  CHECK((borne::psxBiosImages(firmware) == std::vector{firmware / "SCPH1001.BIN", firmware / "scph5500.bin"}));

  const auto modules = root / "shadPS4" / "sys_modules";
  std::ofstream(root / "libSceNgs2.sprx", std::ios::binary) << "module";
  writeZip(root / "modules.zip", {{"sys_modules/libSceFont.sprx", "font"}, {"sys_modules/readme.txt", "x"}});
  const std::vector<std::filesystem::path> moduleFiles{root / "libSceNgs2.sprx", root / "modules.zip", root / "notes.txt"};
  const auto modulesInstalled = borne::installPs4Modules(modules, moduleFiles);
  CHECK(modulesInstalled && *modulesInstalled == 2);
  CHECK(borne::ps4ModuleCount(modules) == 2 && !std::filesystem::exists(modules / "readme.txt"));
  CHECK(!borne::installPs4Modules(modules, std::vector<std::filesystem::path>{root / "notes.txt"}));

  std::filesystem::remove_all(root);
  return 0;
}
