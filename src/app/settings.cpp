#include "app/settings.h"

#include "fs/xdg_dirs.h"
#include "library/systems.h"

#include <format>
#include <glib.h>
#include <sstream>
#include <toml++/toml.hpp>

namespace {
  std::filesystem::path expandHome(const std::string& path) {
    if (path == "~") {
      return g_get_home_dir();
    }
    if (path.starts_with("~/")) {
      return std::filesystem::path(g_get_home_dir()) / path.substr(2);
    }
    return path;
  }
} // namespace

borne::SettingsStore::SettingsStore() {
  try {
    m_directory = configHome() / "borne";
  } catch (const std::exception& error) {
    m_issues.emplace_back(error.what());
    return;
  }
  read(m_directory / "config.toml");
  read(m_directory / "settings.toml");
}

void borne::SettingsStore::read(const std::filesystem::path& path) {
  std::error_code missing;
  if (!std::filesystem::exists(path, missing)) {
    return;
  }
  toml::table table;
  try {
    table = toml::parse_file(path.string());
  } catch (const toml::parse_error& error) {
    m_issues.push_back(std::format("{}:{}: {}", path.string(), error.source().begin.line, std::string_view(error.description())));
    return;
  }
  if (const auto* folders = table["folders"].as_table()) {
    for (const auto& [key, value] : *folders) {
      const auto folder = value.value<std::string>();
      if (!findSystem(key.str())) {
        m_issues.push_back(std::format("{}: no system named \"{}\"", path.string(), key.str()));
      } else if (!folder || folder->empty()) {
        m_issues.push_back(std::format("{}: the folder of {} is not a path", path.string(), key.str()));
      } else {
        m_settings.folders[std::string(key.str())] = expandHome(*folder);
      }
    }
  }
  if (const auto value = table["play"]["fullscreen"].value<bool>()) {
    m_settings.fullscreen = *value;
  }
}

void borne::SettingsStore::save(const Settings& settings) {
  m_settings = settings;
  if (m_directory.empty()) {
    return;
  }
  toml::table folders;
  for (const auto& [system, folder] : settings.folders) {
    folders.insert(system, folder.string());
  }
  toml::table table{
      {"folders", std::move(folders)},
      {"play", toml::table{{"fullscreen", settings.fullscreen}}},
  };
  std::ostringstream text;
  text << "# Written by Borne. Your own defaults belong in config.toml next to this file.\n" << table << "\n";
  std::error_code error;
  std::filesystem::create_directories(m_directory, error);
  g_file_set_contents((m_directory / "settings.toml").c_str(), text.str().c_str(), -1, nullptr);
}
