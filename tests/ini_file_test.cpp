#include "check.h"
#include "launch/ini_file.h"

#include <filesystem>
#include <fstream>
#include <glib.h>

int main() {
  char pattern[] = "/tmp/borne-ini-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  const auto file = root / "a.ini";
  std::ofstream(file) << "; comment\n[One]\nKey = old\nOther = 1\n\n[Two]\nX=1\n";

  borne::IniFile ini(file, " = ");
  ini.set("One", "Key", "new");
  ini.set("One", "Added", "2");
  ini.set("Three", "Y", "3");
  CHECK(ini.text() == "; comment\n[One]\nKey = new\nOther = 1\nAdded = 2\n\n[Two]\nX=1\n\n[Three]\nY = 3\n");

  ini.clearSection("One");
  ini.set("One", "Only", "yes");
  CHECK(ini.text() == "; comment\n[One]\nOnly = yes\n\n[Two]\nX=1\n\n[Three]\nY = 3\n");
  CHECK(ini.save());
  CHECK(borne::IniFile(file, " = ").text() == ini.text());

  borne::IniFile empty(root / "sub" / "b.ini", "=");
  empty.set("Controls", "player_0_connected", "true");
  CHECK(empty.text() == "[Controls]\nplayer_0_connected=true\n");
  CHECK(empty.save() && std::filesystem::exists(root / "sub" / "b.ini"));

  std::filesystem::remove_all(root);
  return 0;
}
