#pragma once

#include "app/settings.h"
#include "input/gamepads.h"
#include "library/game.h"
#include "platform/desktop_integration.h"
#include "render/scene/input_dispatcher.h"
#include "ui/controls/scroll_view.h"

#include <expected>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class AnimationManager;
class Button;
class Flex;
class Input;
class Label;
class RenderContext;
class Spinner;
class TextInputService;
class VirtualGridView;
class WaylandConnection;
struct KeyboardEvent;
struct PointerEvent;

namespace borne {
  class CoverStore;
  class FilePortal;
  class SettingsPage;
  class GameGridAdapter;
  class GameProcess;

  struct Services {
    WaylandConnection& connection;
    RenderContext& renderer;
    TextInputService& textInput;
    AnimationManager& animations;
    SettingsStore& settings;
    CoverStore& covers;
    Gamepads& gamepads;
    FilePortal& portal;
  };

  // The launcher: the systems and the search on the left, the games that match as covers on the right.
  class LauncherWindow {
  public:
    explicit LauncherWindow(Services services);
    ~LauncherWindow();
    LauncherWindow(const LauncherWindow&) = delete;
    LauncherWindow& operator=(const LauncherWindow&) = delete;

    // Runs a named action ("search", "system", "launch", "stop", "reload", "settings", "games"); false when there is none of that name.
    bool action(const std::string& name, const std::string& parameter);
    bool running() const { return m_surface.isRunning(); }
    void close() { m_surface.close(); }
    wl_surface* surface() const { return m_surface.wlSurface(); }

    void keyboard(const KeyboardEvent& event);
    void pointer(const PointerEvent& event);
    void focus(wl_surface* surface, bool entered);
    // A command from a gamepad: while a game runs only Quit, else only while the window has the focus.
    void gamepad(Gamepads::Command command);

  private:
    void scan();
    void prepare();
    void build();
    void rebuildResults();
    void syncSidebar();
    void requestUpdate();
    void selectSystem(std::string system);
    void setQuery(std::string query);
    void toggleFullscreen();
    void syncFullscreen();
    void launch(const Game& game);
    void stopGame();
    void gameExited(int status);
    void moveSelection(int delta);
    void showSettings();
    void showGames();
    void syncSettingsPage();
    void chooseFolder(const std::string& system);
    void resetFolder(const std::string& system);
    void installKeys();
    void installFirmware();
    void installPs3Firmware();
    void installPs3Games();
    void installPs2Bios();
    void installPsxBios();
    void installPs4Modules();
    // Runs an installation in a thread; it returns what to tell the user. `rescan` looks for games afterwards.
    void install(std::function<std::expected<std::string, std::string>()> work, bool rescan = false);
    void stepSystem(int delta);
    // The keys and the pad move in the sidebar: up and down choose the system, without going round.
    void moveSystem(int delta);
    void focusSidebar();
    void focusGrid();
    // Whether the keys and the pad act on the sidebar; clicking a game hands them back to the grid.
    bool sidebarFocused() const;
    std::filesystem::path folderOf(const std::string& system) const;

    Services m_services;
    WindowSurface m_surface;
    InputDispatcher m_dispatcher;
    std::unique_ptr<Node> m_root;
    std::unique_ptr<GameGridAdapter> m_adapter;
    ScrollViewState m_scrollState;

    Input* m_search = nullptr;
    std::vector<std::pair<std::string, Button*>> m_systemButtons;
    Label* m_title = nullptr;
    Label* m_count = nullptr;
    Button* m_fullscreenButton = nullptr;
    Flex* m_playing = nullptr;
    Label* m_playingText = nullptr;
    Button* m_stopButton = nullptr;
    Flex* m_gridBox = nullptr;
    VirtualGridView* m_grid = nullptr;
    Flex* m_status = nullptr;
    Spinner* m_spinner = nullptr;
    Label* m_statusText = nullptr;
    Flex* m_gamesPage = nullptr;
    SettingsPage* m_settingsPage = nullptr;
    Button* m_settingsButton = nullptr;
    bool m_sidebarFocus = false;
    // The systems scroll when the window is too low for all of them.
    ScrollView* m_systemScroll = nullptr;
    ScrollViewState m_systemScrollState;

    Settings m_settings;
    std::vector<Game> m_games;
    std::vector<std::size_t> m_results;
    std::string m_query;
    std::string m_system;
    bool m_scanning = false;
    bool m_resultsStale = true;
    bool m_sidebarStale = true;
    // A word about the last game that ended badly, shown until the next one starts.
    std::string m_notice;
    std::unique_ptr<GameProcess> m_process;
    std::string m_playingTitle;
    bool m_stopping = false;
    bool m_focused = false;
    bool m_onSettings = false;
    bool m_installing = false;
    std::shared_ptr<int> m_alive = std::make_shared<int>(0);
  };
} // namespace borne
