#pragma once

#include "launch/eden_setup.h"
#include "ui/controls/flex.h"
#include "ui/controls/scroll_view.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>

namespace borne {
  // The folders of the games, and Eden's keys and firmware.
  class SettingsPage final : public Flex {
  public:
    struct Callbacks {
      std::function<void()> back;
      // Lets the user pick another folder for the system's games.
      std::function<void(const std::string& system)> chooseFolder;
      // Back to ~/Games/<system>.
      std::function<void(const std::string& system)> resetFolder;
      std::function<void()> installKeys;
      std::function<void()> installFirmware;
    };

    explicit SettingsPage(Callbacks callbacks);

    // The folder of each system, and whether the settings chose it.
    void setFolders(std::map<std::string, std::pair<std::filesystem::path, bool>> folders);
    void setEden(EdenStatus status);
    // What became of the last installation; `failed` shows it as an error.
    void setMessage(std::string message, bool failed);
    // While an installation runs, its buttons rest.
    void setBusy(bool busy);
    // Rebuilds what changed; call before the frame is laid out.
    void sync();

  private:
    void rebuild();

    Callbacks m_callbacks;
    ScrollViewState m_scrollState;
    Flex* m_body = nullptr;
    std::map<std::string, std::pair<std::filesystem::path, bool>> m_folders;
    EdenStatus m_eden;
    std::string m_message;
    bool m_failed = false;
    bool m_busy = false;
    bool m_stale = true;
  };
} // namespace borne
