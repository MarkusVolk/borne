#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  // An INI file edited in place: the lines Borne does not touch, comments included, stay as they are.
  class IniFile {
  public:
    // A missing file reads as empty. `separator` is what stands between key and value when Borne
    // writes one: " = " for Dolphin, "=" for Eden.
    IniFile(const std::filesystem::path& path, std::string separator);

    // Sets the key, adding the section and the key at its end when they are not there.
    void set(std::string_view section, std::string_view key, std::string_view value);
    // Drops every key of the section; its header and comments stay.
    void clearSection(std::string_view section);
    std::string text() const;
    bool save() const;

  private:
    struct Line {
      std::string text;
      // The section the line belongs to; empty before the first header.
      std::string section;
      std::string key;
    };

    std::filesystem::path m_path;
    std::string m_separator;
    std::vector<Line> m_lines;
  };
} // namespace borne
