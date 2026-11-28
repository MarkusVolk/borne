#include "check.h"
#include "launch/eden_setup.h"

#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <string>
#include <vector>

namespace {
  void writeZip(const std::filesystem::path& file, const std::vector<std::string>& names) {
    archive* writer = archive_write_new();
    archive_write_set_format_zip(writer);
    archive_write_open_filename(writer, file.c_str());
    for (const auto& name : names) {
      const std::string data = "nca " + name;
      archive_entry* entry = archive_entry_new();
      archive_entry_set_pathname(entry, name.c_str());
      archive_entry_set_size(entry, static_cast<la_int64_t>(data.size()));
      archive_entry_set_filetype(entry, AE_IFREG);
      archive_entry_set_perm(entry, 0644);
      archive_write_header(writer, entry);
      archive_write_data(writer, data.data(), data.size());
      archive_entry_free(entry);
    }
    archive_write_close(writer);
    archive_write_free(writer);
  }
} // namespace

int main() {
  char pattern[] = "/tmp/borne-eden-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  const auto data = root / "eden";
  const auto registered = data / "nand" / "system" / "Contents" / "registered";

  auto status = borne::edenStatus(data);
  CHECK(!status.keys && status.firmware == 0);

  std::filesystem::create_directories(root / "picked");
  std::ofstream(root / "picked" / "prod.keys") << "a";
  std::ofstream(root / "picked" / "title.keys") << "b";
  std::ofstream(root / "picked" / "notes.txt") << "c";
  const std::vector<std::filesystem::path> picked{root / "picked" / "prod.keys", root / "picked" / "title.keys", root / "picked" / "notes.txt"};
  auto keys = borne::installEdenKeys(data, picked);
  CHECK(keys && *keys == 2);
  CHECK(!std::filesystem::exists(data / "keys" / "notes.txt"));
  const std::vector<std::filesystem::path> wrong{root / "picked" / "notes.txt"};
  CHECK(!borne::installEdenKeys(data, wrong));
  writeZip(root / "keys.zip", {"ProdKeys/prod.keys", "ProdKeys/title.keys", "ProdKeys/readme.txt"});
  std::filesystem::remove_all(data / "keys");
  const std::vector<std::filesystem::path> zipped{root / "keys.zip"};
  keys = borne::installEdenKeys(data, zipped);
  CHECK(keys && *keys == 2);
  CHECK(std::filesystem::exists(data / "keys" / "prod.keys") && !std::filesystem::exists(data / "keys" / "readme.txt"));

  std::filesystem::create_directories(root / "fw" / "sub");
  std::ofstream(root / "fw" / "a.nca") << "1";
  std::ofstream(root / "fw" / "sub" / "b.cnmt.NCA") << "2";
  std::ofstream(root / "fw" / "readme.txt") << "3";
  const std::vector<std::filesystem::path> folder{root / "fw"};
  auto firmware = borne::installEdenFirmware(data, folder);
  CHECK(firmware && *firmware == 2);
  status = borne::edenStatus(data);
  CHECK(status.keys && status.firmware == 2);

  std::filesystem::create_directories(root / "empty");
  const std::vector<std::filesystem::path> empty{root / "empty"};
  CHECK(!borne::installEdenFirmware(data, empty));
  CHECK(borne::edenStatus(data).firmware == 2);

  writeZip(root / "fw.zip", {"Firmware/x.nca", "Firmware/y.cnmt.nca", "Firmware/info.txt"});
  const std::vector<std::filesystem::path> zip{root / "fw.zip"};
  firmware = borne::installEdenFirmware(data, zip);
  CHECK(firmware && *firmware == 2);
  CHECK(std::filesystem::exists(registered / "x.nca") && !std::filesystem::exists(registered / "a.nca"));
  std::ifstream in(registered / "y.cnmt.nca");
  std::string text;
  std::getline(in, text);
  CHECK(text == "nca Firmware/y.cnmt.nca");

  writeZip(root / "none.zip", {"readme.txt"});
  const std::vector<std::filesystem::path> noneZip{root / "none.zip"};
  CHECK(!borne::installEdenFirmware(data, noneZip));
  CHECK(borne::edenStatus(data).firmware == 2);
  std::ofstream(root / "plain.bin") << "x";
  const std::vector<std::filesystem::path> plain{root / "plain.bin"};
  CHECK(!borne::installEdenFirmware(data, plain));
  const std::vector<std::filesystem::path> picked2{root / "fw" / "a.nca", root / "fw" / "readme.txt"};
  firmware = borne::installEdenFirmware(data, picked2);
  CHECK(firmware && *firmware == 1 && borne::edenStatus(data).firmware == 1);

  std::filesystem::remove_all(root);
  return 0;
}
