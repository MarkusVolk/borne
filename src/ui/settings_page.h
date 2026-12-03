#pragma once

#include "launch/eden_setup.h"
#include "ui/controls/flex.h"
#include "ui/controls/scroll_view.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>

namespace borne {
  // The folders of the games, Eden's keys and firmware, RPCS3's firmware and games, the BIOS of PCSX2 and GooseStation, and shadPS4's system modules.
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
      std::function<void()> installPs3Firmware;
      std::function<void()> installPs3Games;
      std::function<void()> installPs2Bios;
      std::function<void()> installPsxBios;
      std::function<void()> installPs4Modules;
    };

    explicit SettingsPage(Callbacks callbacks);

    // The folder of each system, and whether the settings chose it.
    void setFolders(std::map<std::string, std::pair<std::filesystem::path, bool>> folders);
    void setEden(EdenStatus status);
    // The PS3 firmware version RPCS3 has; empty without.
    void setPs3Firmware(std::string version);
    // How many PS2 BIOS images PCSX2's BIOS folder holds.
    void setPs2Bios(std::size_t count);
    // How many PlayStation BIOS images GooseStation's BIOS folder holds.
    void setPsxBios(std::size_t count);
    // How many PS4 system modules shadPS4's folder holds.
    void setPs4Modules(std::size_t count);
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
    std::string m_ps3Firmware;
    std::size_t m_ps2Bios = 0;
    std::size_t m_psxBios = 0;
    std::size_t m_ps4Modules = 0;
    std::string m_message;
    bool m_failed = false;
    bool m_busy = false;
    bool m_stale = true;
  };
} // namespace borne
