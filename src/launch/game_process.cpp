#include "launch/game_process.h"

#include <csignal>

namespace {
  constexpr guint kKillAfterSeconds = 10;
} // namespace

borne::GameProcess::GameProcess(const std::vector<std::string>& command, const std::string& activationToken, Exited exited)
    : m_exited(std::move(exited)) {
  std::vector<const char*> argv;
  for (const auto& argument : command) {
    argv.push_back(argument.c_str());
  }
  argv.push_back(nullptr);
  GSubprocessLauncher* launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
  // Dolphin and Eden take a "user" folder in the working directory for a portable installation.
  g_subprocess_launcher_set_cwd(launcher, g_get_home_dir());
  // The emulator's window takes the focus with the token of the launch that started it.
  if (activationToken.empty()) {
    g_subprocess_launcher_unsetenv(launcher, "XDG_ACTIVATION_TOKEN");
  } else {
    g_subprocess_launcher_setenv(launcher, "XDG_ACTIVATION_TOKEN", activationToken.c_str(), TRUE);
  }
  GError* error = nullptr;
  m_process = g_subprocess_launcher_spawnv(launcher, argv.data(), &error);
  g_object_unref(launcher);
  if (!m_process) {
    m_error = error ? error->message : "cannot start the emulator";
    g_clear_error(&error);
    return;
  }
  m_cancellable = g_cancellable_new();
  g_subprocess_wait_async(m_process, m_cancellable, &GameProcess::onExit, this);
}

borne::GameProcess::~GameProcess() {
  if (m_killTimer != 0) {
    g_source_remove(m_killTimer);
  }
  if (m_cancellable) {
    g_cancellable_cancel(m_cancellable);
    g_object_unref(m_cancellable);
  }
  if (m_process) {
    g_object_unref(m_process);
  }
}

void borne::GameProcess::stop() {
  if (!m_process || m_killTimer != 0) {
    return;
  }
  g_subprocess_send_signal(m_process, SIGTERM);
  m_killTimer = g_timeout_add_seconds(
      kKillAfterSeconds,
      [](gpointer data) -> gboolean {
        auto* self = static_cast<GameProcess*>(data);
        self->m_killTimer = 0;
        g_subprocess_force_exit(self->m_process);
        return G_SOURCE_REMOVE;
      },
      this
  );
}

void borne::GameProcess::onExit(GObject* source, GAsyncResult* result, gpointer data) {
  GError* error = nullptr;
  const bool waited = g_subprocess_wait_finish(G_SUBPROCESS(source), result, &error);
  if (!waited && g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
    // The process object is going away; `data` may be gone already.
    g_clear_error(&error);
    return;
  }
  g_clear_error(&error);
  auto* self = static_cast<GameProcess*>(data);
  if (self->m_killTimer != 0) {
    g_source_remove(self->m_killTimer);
    self->m_killTimer = 0;
  }
  const int status = g_subprocess_get_if_exited(self->m_process) ? g_subprocess_get_exit_status(self->m_process)
                                                                   : 128 + g_subprocess_get_term_sig(self->m_process);
  if (self->m_exited) {
    self->m_exited(status);
  }
}
