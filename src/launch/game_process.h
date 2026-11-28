#pragma once

#include <functional>
#include <gio/gio.h>
#include <string>
#include <vector>

namespace borne {
  // A running emulator. Its output goes where Borne's goes.
  class GameProcess {
  public:
    // The exit status as the shell gives it; 0 for a clean exit.
    using Exited = std::function<void(int status)>;

    GameProcess(const std::vector<std::string>& command, const std::string& activationToken, Exited exited);
    ~GameProcess();
    GameProcess(const GameProcess&) = delete;
    GameProcess& operator=(const GameProcess&) = delete;

    bool started() const { return m_process != nullptr; }
    const std::string& error() const { return m_error; }
    // Asks the emulator to quit, as closing its window does; it is killed when it has not after ten seconds.
    void stop();

  private:
    static void onExit(GObject* source, GAsyncResult* result, gpointer data);

    GSubprocess* m_process = nullptr;
    GCancellable* m_cancellable = nullptr;
    guint m_killTimer = 0;
    std::string m_error;
    Exited m_exited;
  };
} // namespace borne
