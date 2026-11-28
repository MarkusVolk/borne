#include "app/settings.h"
#include "check.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <glib.h>

int main() {
  char pattern[] = "/tmp/borne-settings-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  setenv("XDG_CONFIG_HOME", root.c_str(), 1);
  std::filesystem::create_directories(root / "borne");
  std::ofstream(root / "borne" / "config.toml") << "[folders]\ngamecube = \"~/cube\"\natari = \"/a\"\n[play]\nfullscreen = false\n";

  borne::SettingsStore store;
  CHECK(store.issues().size() == 1);
  CHECK(store.settings().folders.size() == 1);
  CHECK(store.settings().folders.at("gamecube") == std::filesystem::path(g_get_home_dir()) / "cube");
  CHECK(!store.settings().fullscreen);

  auto changed = store.settings();
  changed.folders["switch"] = "/games/switch";
  changed.fullscreen = true;
  store.save(changed);
  borne::SettingsStore again;
  CHECK(again.settings() == changed);

  std::filesystem::remove_all(root);
  return 0;
}
