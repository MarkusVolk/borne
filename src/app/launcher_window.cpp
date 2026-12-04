#include "app/launcher_window.h"

#include "app/worker.h"
#include "core/input/key_modifiers.h"
#include "core/log.h"
#include "core/ui_phase.h"
#include "fs/xdg_dirs.h"
#include "launch/bios_setup.h"
#include "launch/emulators.h"
#include "launch/eden_setup.h"
#include "launch/fbneo_setup.h"
#include "launch/game_process.h"
#include "launch/pad_config.h"
#include "launch/rpcs3_setup.h"
#include "library/playstation.h"
#include "library/scanner.h"
#include "library/systems.h"
#include "net/cover_store.h"
#include "platform/file_portal.h"
#include "render/render_context.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "ui/controls/spinner.h"
#include "ui/controls/virtual_grid_view.h"
#include "ui/game_tile.h"
#include "ui/palette.h"
#include "ui/settings_page.h"
#include "ui/style.h"
#include "wayland/wayland_connection.h"

#include <format>
#include <map>
#include <glib.h>
#include <linux/input-event-codes.h>
#include <stdexcept>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  const Logger kLog("window");
  constexpr float kSidebarWidth = 232.0F;
  constexpr float kHeaderHeight = 56.0F;
  constexpr float kTileMinWidth = 190.0F;
  constexpr float kTileHeight = 330.0F;

  std::string folded(std::string_view text) {
    char* value = g_utf8_casefold(text.data(), static_cast<gssize>(text.size()));
    std::string result(value);
    g_free(value);
    return result;
  }
} // namespace

namespace borne {
  class GameGridAdapter final : public VirtualGridAdapter {
  public:
    GameGridAdapter(const std::vector<Game>& games, const std::vector<std::size_t>& results) : m_games(games), m_results(results) {}

    void setRenderer(Renderer* renderer) { m_renderer = renderer; }
    void setCover(std::function<std::filesystem::path(const Game&)> cover) { m_cover = std::move(cover); }
    void setOnActivate(std::function<void(const Game&)> callback) { m_onActivate = std::move(callback); }
    void setOnCoverLoaded(std::function<void()> callback) { m_onCoverLoaded = std::move(callback); }

    std::size_t itemCount() const override { return m_results.size(); }
    std::unique_ptr<Node> createTile() override { return std::make_unique<GameTile>(m_onCoverLoaded); }
    void bindTile(Node& tile, std::size_t index, bool selected, bool hovered) override {
      if (index >= m_results.size() || !m_renderer) {
        return;
      }
      const Game& game = m_games[m_results[index]];
      const System* system = findSystem(game.system);
      if (system) {
        static_cast<GameTile&>(tile).bind(game, *system, m_cover ? m_cover(game) : std::filesystem::path(), selected, hovered, *m_renderer);
      }
    }
    void onActivate(std::size_t index) override {
      if (index < m_results.size() && m_onActivate) {
        m_onActivate(m_games[m_results[index]]);
      }
    }
    std::string itemTooltip(std::size_t index) const override {
      return index < m_results.size() ? m_games[m_results[index]].file.filename().string() : std::string();
    }

  private:
    const std::vector<Game>& m_games;
    const std::vector<std::size_t>& m_results;
    Renderer* m_renderer = nullptr;
    std::function<std::filesystem::path(const Game&)> m_cover;
    std::function<void(const Game&)> m_onActivate;
    std::function<void()> m_onCoverLoaded;
  };
} // namespace borne

borne::LauncherWindow::LauncherWindow(Services services)
    : m_services(services), m_surface(services.connection), m_settings(services.settings.settings()) {
  m_adapter = std::make_unique<GameGridAdapter>(m_games, m_results);
  m_adapter->setOnActivate([this](const Game& game) { launch(game); });
  m_adapter->setOnCoverLoaded([this] { requestUpdate(); });
  m_adapter->setCover([this](const Game& game) {
    std::weak_ptr<int> alive = m_alive;
    return m_services.covers.coverFor(game, folderOf(game.system), [this, alive] {
      if (!alive.expired() && m_grid) {
        m_grid->notifyDataChanged();
        requestUpdate();
      }
    });
  });
  m_surface.setRenderContext(&m_services.renderer);
  m_surface.setAnimationManager(&m_services.animations);
  m_surface.setPrepareFrameCallback([this](bool, bool) { prepare(); });
  m_surface.setUpdateCallback([] {});
  m_surface.setConfigureCallback([this](std::uint32_t, std::uint32_t) { m_surface.requestLayout(); });
  m_dispatcher.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t shape) {
    m_services.connection.extension<DesktopIntegration>().setCursorShape(serial, shape);
  });
  if (!m_surface.initialize(
          nullptr, {.width = 1280U, .height = 800U, .minWidth = 640, .minHeight = 420, .title = "Borne", .appId = "de.flk.Borne"}
      )) {
    throw std::runtime_error("cannot create the window");
  }
  syncFullscreen();
  m_dispatcher.setTextInputContext(m_surface.wlSurface(), &m_services.textInput);
  scan();
}

borne::LauncherWindow::~LauncherWindow() = default;

void borne::LauncherWindow::requestUpdate() { m_surface.requestLayout(); }

std::filesystem::path borne::LauncherWindow::folderOf(const std::string& system) const {
  if (const auto found = m_settings.folders.find(system); found != m_settings.folders.end()) {
    return found->second;
  }
  const System* known = findSystem(system);
  return known ? defaultFolder(*known) : std::filesystem::path();
}

// ── Library ──────────────────────────────────────────────────────────────────

void borne::LauncherWindow::scan() {
  if (m_scanning) {
    return;
  }
  m_scanning = true;
  requestUpdate();
  std::filesystem::path cache, installedPs3;
  std::map<std::string, std::filesystem::path> folders;
  for (const auto& system : systems()) {
    folders[std::string(system.id)] = folderOf(std::string(system.id));
  }
  try {
    cache = cacheHome() / "borne" / "library.json";
    installedPs3 = rpcs3ConfigFolder() / "dev_hdd0" / "game";
  } catch (const std::exception& error) {
    kLog.warn("{}", error.what());
  }
  std::weak_ptr<int> alive = m_alive;
  runInThread<LibraryScan>(
      [folders = std::move(folders), cache, installedPs3] { return scanLibrary(folders, cache, readDiscWithDolphinTool, installedPs3); },
      [this, alive](LibraryScan result) {
        if (alive.expired()) {
          return;
        }
        for (const auto& problem : result.problems) {
          kLog.warn("{}", problem);
        }
        m_games = std::move(result.games);
        m_scanning = false;
        m_resultsStale = true;
        m_sidebarStale = true;
        kLog.info("{} games", m_games.size());
        requestUpdate();
      }
  );
}

void borne::LauncherWindow::rebuildResults() {
  m_results.clear();
  const std::string query = folded(m_query);
  for (std::size_t i = 0; i < m_games.size(); ++i) {
    const Game& game = m_games[i];
    if (!m_system.empty() && game.system != m_system) {
      continue;
    }
    if (!query.empty() && folded(game.title).find(query) == std::string::npos) {
      continue;
    }
    m_results.push_back(i);
  }
  if (m_grid) {
    m_grid->notifyDataChanged();
    // In the sidebar no game is marked.
    m_grid->setSelectedIndex(m_results.empty() || m_sidebarFocus ? std::nullopt : std::optional<std::size_t>(0));
    m_grid->scrollToIndex(0, true);
  }
  m_resultsStale = false;
}

// ── Actions ──────────────────────────────────────────────────────────────────

void borne::LauncherWindow::selectSystem(std::string system) {
  m_system = std::move(system);
  m_onSettings = false;
  m_resultsStale = true;
  m_sidebarStale = true;
  requestUpdate();
}

void borne::LauncherWindow::setQuery(std::string query) {
  if (query == m_query) {
    return;
  }
  m_query = std::move(query);
  m_resultsStale = true;
  requestUpdate();
}

void borne::LauncherWindow::toggleFullscreen() {
  m_settings.fullscreen = !m_settings.fullscreen;
  m_services.settings.save(m_settings);
  syncFullscreen();
  m_sidebarStale = true;
  requestUpdate();
}

void borne::LauncherWindow::syncFullscreen() {
  // Borne fills the screen as its games do.
  if (m_surface.fullscreen() != m_settings.fullscreen) {
    m_surface.toggleFullscreen();
  }
}

bool borne::LauncherWindow::action(const std::string& name, const std::string& parameter) {
  if (name == "search") {
    if (m_search) {
      m_search->setValue(parameter);
    }
    setQuery(parameter);
  } else if (name == "system") {
    if (!parameter.empty() && !findSystem(parameter)) {
      return false;
    }
    selectSystem(parameter);
  } else if (name == "launch") {
    // A file of the library, or the selected game without one.
    if (parameter.empty()) {
      if (const auto selected = m_grid ? m_grid->selectedIndex() : std::nullopt; selected && *selected < m_results.size()) {
        launch(m_games[m_results[*selected]]);
        return true;
      }
      return false;
    }
    const auto found = std::ranges::find(m_games, std::filesystem::path(parameter), &Game::file);
    if (found == m_games.end()) {
      return false;
    }
    launch(*found);
  } else if (name == "stop") {
    stopGame();
  } else if (name == "reload") {
    scan();
  } else if (name == "settings") {
    showSettings();
  } else if (name == "games") {
    showGames();
  } else if (name == "fullscreen") {
    if (m_settings.fullscreen != (parameter != "false")) {
      toggleFullscreen();
    }
  } else {
    return false;
  }
  return true;
}

void borne::LauncherWindow::launch(const Game& game) {
  if (m_process || !m_playingTitle.empty()) {
    return;
  }
  // The pads as the emulator will find them, in the order they were plugged in.
  auto pads = m_services.gamepads.pads();
  if (pads.size() > kMaxPlayers) {
    pads.resize(kMaxPlayers);
  }
  std::filesystem::path edenConfig;
  std::string rpcs3Input;
  try {
    edenConfig = edenConfigFile();
    const System* system = findSystem(game.system);
    if (system && system->emulator == Emulator::Dolphin && !pads.empty() && !writeDolphinPads(dolphinConfigFolder(), pads)) {
      kLog.warn("cannot write Dolphin's controller settings");
    }
    if (system && system->emulator == Emulator::Eden && !writeEdenPads(edenConfig, pads)) {
      kLog.warn("cannot write {}", edenConfig.string());
    }
    if (system && system->emulator == Emulator::Rpcs3 && !pads.empty()) {
      if (writeRpcs3Pads(rpcs3ConfigFolder(), pads)) {
        rpcs3Input = kRpcs3InputConfig;
      } else {
        kLog.warn("cannot write RPCS3's input configuration");
      }
    }
    if (system && system->emulator == Emulator::Fbneo &&
        !writeFbneoConfig(fbneoConfigFile(), game.file.parent_path(), !pads.empty())) {
      kLog.warn("cannot write FinalBurn Neo's settings");
    }
    if (system && system->emulator == Emulator::Mednafen && !writeMednafenSettings(mednafenConfigFile(), mednafenSettings(pads.size()))) {
      kLog.warn("cannot write {}", mednafenConfigFile().string());
    }
    if (system && system->emulator == Emulator::GooseStation &&
        !writeGooseStationPads(goosestationDataFolder() / "settings.ini", pads)) {
      kLog.warn("cannot write GooseStation's settings");
    }
  } catch (const std::exception& error) {
    kLog.warn("{}", error.what());
  }
  // The largest display, which a fullscreen game is most likely to fill.
  int screenWidth = 0, screenHeight = 0;
  for (const auto& output : m_services.connection.outputs()) {
    if (output.width * output.height > screenWidth * screenHeight) {
      screenWidth = output.width;
      screenHeight = output.height;
    }
  }
  const auto command = launchCommand(
      game,
      {.fullscreen = m_settings.fullscreen,
       .pads = pads.size(),
       .edenConfig = edenConfig,
       .rpcs3InputConfig = rpcs3Input,
       .screenWidth = screenWidth,
       .screenHeight = screenHeight,
       .gliden64 = hasGliden64()}
  );
  if (command.empty()) {
    return;
  }
  m_notice.clear();
  m_stopping = false;
  m_playingTitle = game.title;
  kLog.info("starting {}", game.file.string());
  std::weak_ptr<int> alive = m_alive;
  // The token lets the emulator's window take the focus from this one.
  m_services.connection.extension<DesktopIntegration>().requestActivation(
      m_surface.wlSurface(), m_services.connection.lastInputSerial(), "", [this, alive, command, title = game.title](std::string token) {
        if (alive.expired()) {
          return;
        }
        m_process = std::make_unique<GameProcess>(command, token, [this, alive](int status) {
          if (!alive.expired()) {
            gameExited(status);
          }
        });
        if (!m_process->started()) {
          m_notice = std::format("{} did not start: {}", title, m_process->error());
          m_process.reset();
          m_playingTitle.clear();
        }
        requestUpdate();
      }
  );
  requestUpdate();
}

void borne::LauncherWindow::stopGame() {
  if (m_process) {
    kLog.info("stopping {}", m_playingTitle);
    m_stopping = true;
    m_process->stop();
    requestUpdate();
  }
}

void borne::LauncherWindow::gameExited(int status) {
  kLog.info("{} ended with status {}", m_playingTitle, status);
  // An emulator asked to quit may say so in its status; that is no failure.
  if (status != 0 && !m_stopping) {
    m_notice = std::format("{} ended with status {}. The emulator's output is in the journal.", m_playingTitle, status);
  }
  // The process object is still in its own callback.
  std::weak_ptr<int> alive = m_alive;
  runLater([this, alive] {
    if (!alive.expired()) {
      m_process.reset();
      requestUpdate();
    }
  });
  m_playingTitle.clear();
  requestUpdate();
}

void borne::LauncherWindow::moveSystem(int delta) {
  const auto list = systems();
  long current = 0;
  for (std::size_t i = 0; i < list.size(); ++i) {
    if (list[i].id == m_system) {
      current = static_cast<long>(i) + 1;
    }
  }
  const long next = std::clamp(current + delta, 0L, static_cast<long>(list.size()));
  if (next != current) {
    selectSystem(next == 0 ? std::string() : std::string(list[static_cast<std::size_t>(next - 1)].id));
  }
}

void borne::LauncherWindow::focusSidebar() {
  m_sidebarFocus = true;
  if (m_grid) {
    m_grid->setSelectedIndex(std::nullopt);
  }
  requestUpdate();
}

void borne::LauncherWindow::focusGrid() {
  m_sidebarFocus = false;
  if (m_grid && !m_results.empty() && !m_grid->selectedIndex()) {
    m_grid->setSelectedIndex(0);
  }
  requestUpdate();
}

bool borne::LauncherWindow::sidebarFocused() const { return m_sidebarFocus && m_grid && !m_grid->selectedIndex(); }

void borne::LauncherWindow::stepSystem(int delta) {
  // All Games, then each system, round.
  const auto list = systems();
  const long count = static_cast<long>(list.size()) + 1;
  long current = 0;
  for (std::size_t i = 0; i < list.size(); ++i) {
    if (list[i].id == m_system) {
      current = static_cast<long>(i) + 1;
    }
  }
  const long next = ((current + delta) % count + count) % count;
  selectSystem(next == 0 ? std::string() : std::string(list[static_cast<std::size_t>(next - 1)].id));
}

void borne::LauncherWindow::gamepad(Gamepads::Command command) {
  using Command = Gamepads::Command;
  if (m_process || !m_playingTitle.empty()) {
    if (command == Command::Quit) {
      stopGame();
    }
    return;
  }
  if (!m_focused || !m_grid) {
    return;
  }
  if (m_onSettings) {
    if (command == Command::Back) {
      showGames();
    }
    return;
  }
  if (sidebarFocused()) {
    switch (command) {
    case Command::Up:
      moveSystem(-1);
      break;
    case Command::Down:
      moveSystem(1);
      break;
    case Command::Right:
    case Command::Accept:
    case Command::Back:
      focusGrid();
      break;
    case Command::Previous:
      stepSystem(-1);
      break;
    case Command::Next:
      stepSystem(1);
      break;
    default:
      break;
    }
    return;
  }
  m_sidebarFocus = false;
  const int columns = static_cast<int>(std::max<std::size_t>(m_grid->layoutColumnCount(), 1));
  const bool firstColumn = m_results.empty() || m_grid->selectedIndex().value_or(0) % static_cast<std::size_t>(columns) == 0;
  switch (command) {
  case Command::Up:
    moveSelection(-columns);
    break;
  case Command::Down:
    moveSelection(columns);
    break;
  case Command::Left:
    if (firstColumn) {
      focusSidebar();
    } else {
      moveSelection(-1);
    }
    break;
  case Command::Right:
    moveSelection(1);
    break;
  case Command::Accept:
    action("launch", "");
    break;
  case Command::Back:
    if (!m_query.empty()) {
      action("search", "");
    } else if (!m_system.empty()) {
      selectSystem("");
    }
    break;
  case Command::Previous:
    stepSystem(-1);
    break;
  case Command::Next:
    stepSystem(1);
    break;
  case Command::Quit:
    break;
  }
}

void borne::LauncherWindow::moveSelection(int delta) {
  if (!m_grid || m_results.empty()) {
    return;
  }
  const auto current = static_cast<long>(m_grid->selectedIndex().value_or(0));
  const long last = static_cast<long>(m_results.size()) - 1;
  m_grid->setSelectedIndex(static_cast<std::size_t>(std::clamp(current + delta, 0L, last)));
  requestUpdate();
}

// ── Settings ─────────────────────────────────────────────────────────────────

void borne::LauncherWindow::showSettings() {
  m_onSettings = true;
  m_sidebarStale = true;
  syncSettingsPage();
  requestUpdate();
}

void borne::LauncherWindow::showGames() {
  m_onSettings = false;
  m_sidebarStale = true;
  requestUpdate();
}

void borne::LauncherWindow::syncSettingsPage() {
  if (!m_settingsPage) {
    return;
  }
  std::map<std::string, std::pair<std::filesystem::path, bool>> folders;
  for (const auto& system : systems()) {
    const std::string id(system.id);
    folders[id] = {folderOf(id), m_settings.folders.contains(id)};
  }
  m_settingsPage->setFolders(std::move(folders));
  try {
    m_settingsPage->setEden(edenStatus(edenDataFolder()));
    m_settingsPage->setPs3Firmware(ps3FirmwareVersion(rpcs3ConfigFolder()));
    m_settingsPage->setPs2Bios(ps2BiosCount(ps2BiosFolder()));
    m_settingsPage->setPsxBios(psxBiosImages(psxBiosFolder()).size());
    m_settingsPage->setPs4Modules(ps4ModuleCount(ps4ModuleFolder()));
  } catch (const std::exception& error) {
    m_settingsPage->setMessage(error.what(), true);
  }
}

void borne::LauncherWindow::chooseFolder(const std::string& system) {
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFolder(m_surface.portalHandle(), folderOf(system), "Game Folder", [this, alive, system](std::vector<std::filesystem::path> paths) {
    if (alive.expired() || paths.empty()) {
      return;
    }
    m_settings.folders[system] = paths.front();
    m_services.settings.save(m_settings);
    syncSettingsPage();
    scan();
  });
}

void borne::LauncherWindow::resetFolder(const std::string& system) {
  m_settings.folders.erase(system);
  m_services.settings.save(m_settings);
  syncSettingsPage();
  scan();
}

void borne::LauncherWindow::install(std::function<std::expected<std::string, std::string>()> work, bool rescan) {
  m_installing = true;
  m_settingsPage->setBusy(true);
  requestUpdate();
  std::weak_ptr<int> alive = m_alive;
  runInThread<std::expected<std::string, std::string>>(std::move(work), [this, alive, rescan](std::expected<std::string, std::string> result) {
    if (alive.expired()) {
      return;
    }
    m_installing = false;
    m_settingsPage->setBusy(false);
    if (result) {
      m_settingsPage->setMessage(*result, false);
    } else {
      kLog.warn("{}", result.error());
      m_settingsPage->setMessage(result.error(), true);
    }
    syncSettingsPage();
    if (rescan) {
      scan();
    }
    requestUpdate();
  });
}

void borne::LauncherWindow::installKeys() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "Eden Keys", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([files] { return installEdenKeys(edenDataFolder(), files).transform([](std::size_t n) { return std::format("{} key files installed", n); }); });
  });
}

void borne::LauncherWindow::installFirmware() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "Eden Firmware", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([files] {
      return installEdenFirmware(edenDataFolder(), files).transform([](std::size_t n) { return std::format("{} firmware files installed", n); });
    });
  });
}

void borne::LauncherWindow::installPs3Firmware() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "PS3 Firmware", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([pup = files.front()] {
      return borne::installPs3Firmware(rpcs3ConfigFolder(), pup).transform([](const std::string& version) { return std::format("Firmware {} installed", version); });
    });
  });
}

void borne::LauncherWindow::installPs3Games() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "PS3 Packages", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install(
        [files] {
          return installPs3Packages(rpcs3ConfigFolder(), files).transform([](std::size_t n) {
            return n == 0 ? std::string("Licenses copied") : std::format("{} games installed", n);
          });
        },
        true
    );
  });
}

void borne::LauncherWindow::installPs4Modules() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "PS4 system modules", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([files] {
      return borne::installPs4Modules(ps4ModuleFolder(), files).transform([](std::size_t n) { return std::format("{} system modules installed", n); });
    });
  });
}

void borne::LauncherWindow::installPsxBios() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "PlayStation BIOS", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([files] {
      return borne::installPsxBios(psxBiosFolder(), files).transform([](std::size_t n) { return std::format("{} BIOS images installed", n); });
    });
  });
}

void borne::LauncherWindow::installPs2Bios() {
  if (m_installing) {
    return;
  }
  std::weak_ptr<int> alive = m_alive;
  m_services.portal.openFiles(m_surface.portalHandle(), g_get_home_dir(), "PS2 BIOS", [this, alive](std::vector<std::filesystem::path> files) {
    if (alive.expired() || files.empty() || m_installing) {
      return;
    }
    install([files] {
      return borne::installPs2Bios(ps2BiosFolder(), files).transform([](std::size_t n) { return std::format("{} BIOS images installed", n); });
    });
  });
}

// ── Scene ────────────────────────────────────────────────────────────────────

void borne::LauncherWindow::build() {
  m_root = ui::row({.align = FlexAlign::Stretch, .fill = colorSpecFromRole(ColorRole::Surface)});
  m_root->setAnimationManager(&m_services.animations);
  m_surface.setSceneRoot(m_root.get());
  m_dispatcher.setSceneRoot(m_root.get());

  auto sidebar = ui::column({
      .align = FlexAlign::Stretch,
      .gap = 2.0F,
      .paddingV = Style::spaceMd,
      .paddingH = Style::spaceSm,
      .fill = colorSpecFromRole(ColorRole::SurfaceContainerLow),
      .width = kSidebarWidth,
  });
  sidebar->addChild(ui::input({
      .out = &m_search,
      .placeholder = "Search games",
      .clearButtonEnabled = true,
      .onChange = [this](const std::string& text) { setQuery(text); },
  }));
  sidebar->addChild(ui::separator({.spacing = Style::spaceSm}));
  const auto systemButton = [this](std::string id, std::string_view title, std::string_view glyph) {
    Button* button = nullptr;
    auto node = ui::button({
        .out = &button,
        .text = std::string(title),
        .glyph = std::string(glyph),
        .contentAlign = ButtonContentAlign::Start,
        .variant = ButtonVariant::Ghost,
        .onClick = [this, id] { selectSystem(id); },
    });
    button->setBadgeInline(true);
    m_systemButtons.emplace_back(std::move(id), button);
    return node;
  };
  sidebar->addChild(ui::scrollView({
      .out = &m_systemScroll,
      .state = &m_systemScrollState,
      .scrollbarVisible = false,
      .flexGrow = 1.0F,
      .configure = [](ScrollView& view) {
        view.clearFill();
        view.clearBorder();
      },
  }));
  Flex* systemList = m_systemScroll->content();
  systemList->setDirection(FlexDirection::Vertical);
  systemList->setAlign(FlexAlign::Stretch);
  systemList->setGap(2.0F);
  systemList->addChild(systemButton("", "All Games", "layout-grid"));
  for (const auto& system : systems()) {
    systemList->addChild(systemButton(std::string(system.id), system.title, system.glyph));
  }
  sidebar->addChild(ui::button({
      .out = &m_settingsButton,
      .text = "Settings",
      .glyph = "settings",
      .contentAlign = ButtonContentAlign::Start,
      .variant = ButtonVariant::Ghost,
      .onClick = [this] { showSettings(); },
  }));
  sidebar->addChild(ui::button({
      .text = "Scan Again",
      .glyph = "refresh",
      .contentAlign = ButtonContentAlign::Start,
      .variant = ButtonVariant::Ghost,
      .tooltip = "Look for new games in the folders",
      .onClick = [this] { scan(); },
  }));
  m_root->addChild(std::move(sidebar));

  auto content = ui::column({.out = &m_gamesPage, .align = FlexAlign::Stretch, .flexGrow = 1.0F});
  content->addChild(ui::row(
      {.align = FlexAlign::Center, .gap = Style::spaceSm, .paddingH = Style::spaceLg, .height = kHeaderHeight},
      ui::label({
          .out = &m_title,
          .fontSize = Style::fontSizeHeader,
          .fontWeight = FontWeight::Bold,
          .color = colorSpecFromRole(ColorRole::OnSurface),
          .maxLines = 1,
          .configure = [](Label& label) { label.setUseMarkup(false); },
      }),
      ui::label({
          .out = &m_count,
          .fontSize = Style::fontSizeCaption,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
          .maxLines = 1,
          .flexGrow = 1.0F,
          .configure = [](Label& label) { label.setUseMarkup(false); },
      }),
      ui::button({
          .out = &m_fullscreenButton,
          .text = "Fullscreen",
          .glyph = "maximize",
          .variant = ButtonVariant::Outline,
          .tooltip = "Borne and its games in fullscreen",
          .onClick = [this] { toggleFullscreen(); },
      })
  ));
  // The margin is the box's, as a Flex has padding only.
  content->addChild(ui::column(
      {.out = &m_playing,
       .align = FlexAlign::Stretch,
       .configure = [](Flex& box) { box.setPadding(0.0F, Style::spaceLg, Style::spaceMd, Style::spaceLg); }},
      ui::row(
          {.align = FlexAlign::Center,
           .gap = Style::spaceMd,
           .padding = Style::spaceMd,
           .fill = colorSpecFromRole(ColorRole::SecondaryContainer),
           .styleRadius = Style::radiusLg},
          ui::label({
              .out = &m_playingText,
              .fontSize = Style::fontSizeBody,
              .color = colorSpecFromRole(ColorRole::OnSecondaryContainer),
              .maxLines = 2,
              .ellipsize = TextEllipsize::End,
              .flexGrow = 1.0F,
              .configure = [](Label& label) { label.setUseMarkup(false); },
          }),
          ui::button({
              .out = &m_stopButton,
              .text = "Stop",
              .glyph = "player-stop",
              .variant = ButtonVariant::Primary,
              .tooltip = "Quit the emulator",
              .onClick = [this] { stopGame(); },
          })
      )
  ));
  content->addChild(ui::column(
      {.out = &m_gridBox,
       .align = FlexAlign::Stretch,
       .flexGrow = 1.0F,
       .configure = [](Flex& box) { box.setPadding(0.0F, Style::spaceLg, Style::spaceLg, Style::spaceLg); }},
      ui::virtualGridView({
          .out = &m_grid,
          .state = &m_scrollState,
          .minCellWidth = kTileMinWidth,
          .cellHeight = kTileHeight,
          .squareCells = false,
          .columnGap = Style::spaceSm,
          .rowGap = Style::spaceSm,
          .adapter = m_adapter.get(),
          .flexGrow = 1.0F,
          .configure = [](VirtualGridView& view) { view.setFillWidth(true); },
      })
  ));
  content->addChild(ui::column(
      {.out = &m_status, .align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = Style::spaceMd, .flexGrow = 1.0F},
      ui::spinner({.out = &m_spinner, .spinnerSize = 32.0F}),
      ui::label({
          .out = &m_statusText,
          .fontSize = Style::fontSizeBody,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
          .textAlign = TextAlign::Center,
          .configure = [](Label& label) { label.setUseMarkup(false); },
      })
  ));
  m_root->addChild(std::move(content));
  auto settings = std::make_unique<SettingsPage>(SettingsPage::Callbacks{
      .back = [this] { runLater([this, alive = std::weak_ptr<int>(m_alive)] { if (!alive.expired()) showGames(); }); },
      .chooseFolder = [this](const std::string& system) { chooseFolder(system); },
      .resetFolder = [this](const std::string& system) { runLater([this, system, alive = std::weak_ptr<int>(m_alive)] { if (!alive.expired()) resetFolder(system); }); },
      .installKeys = [this] { installKeys(); },
      .installFirmware = [this] { installFirmware(); },
      .installPs3Firmware = [this] { installPs3Firmware(); },
      .installPs3Games = [this] { installPs3Games(); },
      .installPs2Bios = [this] { installPs2Bios(); },
      .installPsxBios = [this] { installPsxBios(); },
      .installPs4Modules = [this] { installPs4Modules(); },
  });
  settings->setFlexGrow(1.0F);
  settings->setVisible(false);
  settings->setParticipatesInLayout(false);
  m_settingsPage = settings.get();
  m_root->addChild(std::move(settings));
}

void borne::LauncherWindow::syncSidebar() {
  for (auto& [id, button] : m_systemButtons) {
    const bool selected = !m_onSettings && id == m_system;
    button->setVariant(selected ? ButtonVariant::Secondary : ButtonVariant::Ghost);
    button->setSelected(selected);
    const auto count = id.empty() ? m_games.size()
                                  : static_cast<std::size_t>(std::ranges::count(m_games, id, &Game::system));
    button->setBadge(count > 0 && !id.empty() ? std::to_string(count) : std::string());
    if (selected && m_systemScroll) {
      m_systemScroll->requestScrollIntoView(button);
    }
  }
  m_fullscreenButton->setVariant(m_settings.fullscreen ? ButtonVariant::Secondary : ButtonVariant::Outline);
  m_settingsButton->setVariant(m_onSettings ? ButtonVariant::Secondary : ButtonVariant::Ghost);
  m_settingsButton->setSelected(m_onSettings);
  m_sidebarStale = false;
}

void borne::LauncherWindow::prepare() {
  if (!m_surface.isRunning() || !m_services.renderer.makeCurrent(m_surface.renderTarget())) {
    return;
  }
  UiPhaseScope phase(UiPhase::Layout);
  if (!m_root) {
    build();
  }
  auto& renderer = m_surface.renderTarget().renderer();
  m_adapter->setRenderer(&renderer);
  if (m_sidebarStale) {
    syncSidebar();
  }
  if (m_resultsStale && !m_scanning) {
    rebuildResults();
  }

  const System* system = findSystem(m_system);
  const std::string title = !m_query.empty() ? "Search" : system ? std::string(system->title) : "All Games";
  m_title->setText(title);
  m_count->setText(m_scanning ? std::string() : m_results.size() == 1 ? "1 game" : std::format("{} games", m_results.size()));
  m_surface.setTitle(std::format("{} — Borne", title));

  const bool playing = !m_playingTitle.empty();
  const bool showBanner = playing || !m_notice.empty();
  m_playing->setVisible(showBanner);
  m_playing->setParticipatesInLayout(showBanner);
  m_stopButton->setVisible(playing && m_process != nullptr);
  m_stopButton->setParticipatesInLayout(playing && m_process != nullptr);
  m_playingText->setText(
      playing ? (m_stopping ? std::format("Stopping {}…", m_playingTitle) : std::format("Playing {}", m_playingTitle)) : m_notice
  );

  const bool showGrid = !m_scanning && !m_results.empty();
  m_gridBox->setVisible(showGrid);
  m_gridBox->setParticipatesInLayout(showGrid);
  m_status->setVisible(!showGrid);
  m_status->setParticipatesInLayout(!showGrid);
  m_spinner->setVisible(m_scanning);
  if (m_scanning) {
    m_spinner->start();
    m_statusText->setText("Looking for games…");
  } else {
    m_spinner->stop();
    std::string folders;
    for (const auto& known : systems()) {
      if (system && system != &known) {
        continue;
      }
      folders += std::format("\n{}: {}", known.title, folderOf(std::string(known.id)).string());
    }
    m_statusText->setText(!m_query.empty() ? "No game matches the search." : "No games here. Borne looks for them in" + folders);
  }

  m_gamesPage->setVisible(!m_onSettings);
  m_gamesPage->setParticipatesInLayout(!m_onSettings);
  m_settingsPage->setVisible(m_onSettings);
  m_settingsPage->setParticipatesInLayout(m_onSettings);
  if (m_onSettings) {
    m_settingsPage->sync();
    m_surface.setTitle("Settings — Borne");
  }

  const auto width = static_cast<float>(m_surface.width()), height = static_cast<float>(m_surface.height());
  m_root->arrange(renderer, {0, 0, width, height});
}

// ── Input ────────────────────────────────────────────────────────────────────

void borne::LauncherWindow::keyboard(const KeyboardEvent& event) {
  const bool searching = m_search && m_dispatcher.focusedArea() == m_search->inputArea();
  if (event.pressed && !event.preedit) {
    const std::uint32_t sym = event.sym;
    if (event.modifiers == KeyMod::Ctrl && (sym == XKB_KEY_f || sym == XKB_KEY_F)) {
      m_dispatcher.setFocus(m_search->inputArea());
      requestUpdate();
      return;
    }
    if (event.modifiers == KeyMod::Ctrl && (sym == XKB_KEY_q || sym == XKB_KEY_Q || sym == XKB_KEY_w || sym == XKB_KEY_W)) {
      close();
      return;
    }
    if (m_onSettings && event.modifiers == 0 && sym == XKB_KEY_Escape) {
      showGames();
      return;
    }
    if (searching && event.modifiers == 0 && (sym == XKB_KEY_Down || sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter)) {
      // Leave the field for the games it found.
      m_dispatcher.setFocus(nullptr);
      requestUpdate();
      return;
    }
    if (!searching && !m_onSettings && event.modifiers == 0 && m_grid && sidebarFocused()) {
      switch (sym) {
      case XKB_KEY_Up:
        moveSystem(-1);
        return;
      case XKB_KEY_Down:
        moveSystem(1);
        return;
      case XKB_KEY_Home:
        moveSystem(-static_cast<int>(systems().size()) - 1);
        return;
      case XKB_KEY_End:
        moveSystem(static_cast<int>(systems().size()) + 1);
        return;
      case XKB_KEY_Right:
      case XKB_KEY_Return:
      case XKB_KEY_KP_Enter:
      case XKB_KEY_Escape:
        focusGrid();
        return;
      default:
        break;
      }
    }
    if (!searching && !m_onSettings && event.modifiers == 0 && m_grid) {
      m_sidebarFocus = false;
      const int columns = static_cast<int>(std::max<std::size_t>(m_grid->layoutColumnCount(), 1));
      const int page = static_cast<int>(std::max<std::size_t>(m_grid->pageItemStride(), 1));
      switch (sym) {
      case XKB_KEY_Left:
        // From the first column on into the sidebar.
        if (m_results.empty() || m_grid->selectedIndex().value_or(0) % static_cast<std::size_t>(columns) == 0) {
          focusSidebar();
        } else {
          moveSelection(-1);
        }
        return;
      case XKB_KEY_Right:
        moveSelection(1);
        return;
      case XKB_KEY_Up:
        moveSelection(-columns);
        return;
      case XKB_KEY_Down:
        moveSelection(columns);
        return;
      case XKB_KEY_Page_Up:
        moveSelection(-page);
        return;
      case XKB_KEY_Page_Down:
        moveSelection(page);
        return;
      case XKB_KEY_Home:
        moveSelection(-static_cast<int>(m_results.size()));
        return;
      case XKB_KEY_End:
        moveSelection(static_cast<int>(m_results.size()));
        return;
      case XKB_KEY_Return:
      case XKB_KEY_KP_Enter:
        action("launch", "");
        return;
      case XKB_KEY_slash:
        m_dispatcher.setFocus(m_search->inputArea());
        requestUpdate();
        return;
      default:
        break;
      }
    }
  }
  if (InputArea* focused = m_dispatcher.focusedArea(); focused && focused->capturesAllKeys()) {
    focused->dispatchKey(event.sym, event.utf32, event.modifiers, event.pressed, event.preedit);
  } else {
    m_dispatcher.keyEvent(event.sym, event.utf32, event.modifiers, event.pressed, event.preedit);
  }
  requestUpdate();
}

void borne::LauncherWindow::pointer(const PointerEvent& event) {
  if (event.surface != m_surface.wlSurface()) {
    return;
  }
  const auto x = static_cast<float>(event.sx), y = static_cast<float>(event.sy);
  switch (event.type) {
  case PointerEvent::Type::Enter:
    m_dispatcher.pointerEnter(x, y, event.serial);
    break;
  case PointerEvent::Type::Leave:
    m_dispatcher.pointerLeave();
    break;
  case PointerEvent::Type::Motion:
    m_dispatcher.pointerMotion(x, y, event.serial);
    break;
  case PointerEvent::Type::Button: {
    const bool taken = m_dispatcher.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
    // Without server decorations the empty header moves the window.
    if (!taken && event.pressed && event.button == BTN_LEFT && !m_surface.serverDecorated() && y < kHeaderHeight) {
      m_surface.beginMove(event.serial);
    }
    break;
  }
  case PointerEvent::Type::Axis:
    m_dispatcher.pointerAxis(
        x, y, event.axis, event.axisSource, event.axisValue, event.axisDiscrete, event.axisValue120, event.axisLines,
        event.axisGestureSerial
    );
    break;
  }
  requestUpdate();
}

void borne::LauncherWindow::focus(wl_surface* surface, bool entered) {
  if (surface != m_surface.wlSurface()) {
    return;
  }
  m_focused = entered;
  if (entered) {
    m_dispatcher.setTextInputContext(m_surface.wlSurface(), &m_services.textInput);
  }
  requestUpdate();
}
