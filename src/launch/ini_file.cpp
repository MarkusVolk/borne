#include "launch/ini_file.h"

#include <fstream>
#include <glib.h>

namespace {
  std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
      text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
      text.remove_suffix(1);
    }
    return text;
  }
} // namespace

borne::IniFile::IniFile(const std::filesystem::path& path, std::string separator) : m_path(path), m_separator(std::move(separator)) {
  std::ifstream in(path);
  std::string line;
  std::string section;
  while (std::getline(in, line)) {
    const auto content = trim(line);
    if (content.starts_with('[') && content.ends_with(']')) {
      section = std::string(content.substr(1, content.size() - 2));
      m_lines.push_back({.text = line, .section = section, .key = {}});
      continue;
    }
    std::string key;
    if (!content.starts_with(';') && !content.starts_with('#')) {
      if (const auto equals = content.find('='); equals != std::string_view::npos) {
        key = std::string(trim(content.substr(0, equals)));
      }
    }
    m_lines.push_back({.text = line, .section = section, .key = std::move(key)});
  }
}

void borne::IniFile::set(std::string_view section, std::string_view key, std::string_view value) {
  std::string text = std::string(key) + m_separator + std::string(value);
  std::size_t last = m_lines.size();
  bool found = false;
  for (std::size_t i = 0; i < m_lines.size(); ++i) {
    if (m_lines[i].section != section) {
      continue;
    }
    found = true;
    last = i;
    if (m_lines[i].key == key) {
      m_lines[i].text = std::move(text);
      return;
    }
  }
  if (!found) {
    if (!m_lines.empty() && !trim(m_lines.back().text).empty()) {
      m_lines.push_back({.text = "", .section = m_lines.back().section, .key = {}});
    }
    m_lines.push_back({.text = "[" + std::string(section) + "]", .section = std::string(section), .key = {}});
    m_lines.push_back({.text = std::move(text), .section = std::string(section), .key = std::string(key)});
    return;
  }
  // After the section's last key, so blank lines between sections stay between them.
  while (last > 0 && m_lines[last].key.empty() && trim(m_lines[last].text).empty()) {
    --last;
  }
  m_lines.insert(m_lines.begin() + static_cast<std::ptrdiff_t>(last) + 1,
                 {.text = std::move(text), .section = std::string(section), .key = std::string(key)});
}

void borne::IniFile::clearSection(std::string_view section) {
  std::erase_if(m_lines, [section](const Line& line) { return line.section == section && !line.key.empty(); });
}

std::string borne::IniFile::text() const {
  std::string out;
  for (const auto& line : m_lines) {
    out += line.text;
    out += '\n';
  }
  return out;
}

bool borne::IniFile::save() const {
  std::error_code error;
  std::filesystem::create_directories(m_path.parent_path(), error);
  const std::string content = text();
  return g_file_set_contents(m_path.c_str(), content.c_str(), static_cast<gssize>(content.size()), nullptr);
}
