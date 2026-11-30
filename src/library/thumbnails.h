#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace borne {
  // The picture names of one libretro-thumbnails collection, and the game they belong to.
  class ThumbnailIndex {
  public:
    // Takes the names of a directory listing; those not ending in .png are left out.
    void add(std::string_view file);
    bool empty() const { return m_names.empty(); }
    // The picture name for a game's file name, without .png: the name itself with the characters
    // the collection replaces, else the same game under a name that differs in region, version
    // or article, preferring the release for the world, Europe and the USA. A title of several
    // names, "A / B", is looked for under each of them. Empty when none fits.
    std::string match(std::string_view stem) const;

  private:
    std::string loosely(std::string_view title) const;

    std::set<std::string> m_names;
    std::map<std::string, std::vector<std::string>> m_loose;
  };

  // The name of a game as the collection writes it: characters a file name cannot hold become _.
  std::string thumbnailName(std::string_view title);
  // The letters and digits of a title before its first group, lower case, without "the" and
  // without "Disney's".
  std::string looseTitle(std::string_view title);
  // The paths of a GitHub tree listing in JSON.
  std::vector<std::string> treePaths(const std::string& json);
  // The sha of the entry named `path` in a GitHub tree listing; empty when it is not there.
  std::string treeSha(const std::string& json, std::string_view path);
  // The kinds of pictures of a collection Borne uses, in turn: the box, else the title screen.
  inline constexpr std::string_view kBoxarts = "Named_Boxarts";
  inline constexpr std::string_view kTitles = "Named_Titles";
  // The address of a picture of that kind in the collection.
  std::string thumbnailUrl(std::string_view collection, std::string_view kind, std::string_view name);
} // namespace borne
