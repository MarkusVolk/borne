#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  // GameTDB's database of Switch games, switchtdb.zip: the product codes and regions of the boxed
  // and the eShop games under each of their titles; GameTDB draws a case for an eShop game. A
  // Switch file carries no ID that could be read without the console's keys, so a game is found by
  // the title of its file name.
  class SwitchTdb {
  public:
    // Reads the zip GameTDB hands out; false when it holds no Switch game.
    bool load(const std::filesystem::path& zip);
    // Adds the games of switchtdb.xml.
    void addXml(std::string_view xml);
    bool empty() const { return m_titles.empty(); }
    // The cover addresses for a game's file name, the best first: western releases before Japanese
    // and Korean ones, a box before an eShop case, the release for all regions or for Europe in the
    // language of the desktop, then English and American covers. Empty when no game has that title.
    std::vector<std::string> coverUrls(std::string_view stem, std::string_view language) const;

    // The address of GameTDB's Switch database.
    static constexpr const char* kUrl = "https://www.gametdb.com/switchtdb.zip";

  private:
    struct Release {
      std::string id;
      std::string region;
      bool boxed;
    };
    std::map<std::string, std::vector<Release>> m_titles;
  };
} // namespace borne
