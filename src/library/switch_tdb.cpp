#include "library/switch_tdb.h"

#include "library/covers.h"
#include "library/thumbnails.h"

#include <archive.h>
#include <archive_entry.h>
#include <glib.h>

#include <algorithm>
#include <array>
#include <format>
#include <tuple>

namespace {
  // What the parser keeps of the <game> it is in.
  struct Entry {
    std::string title;
    std::string id;
    std::string region;
    bool boxed;
  };
  struct Parse {
    std::vector<Entry> entries;
    std::vector<std::string> path;
    std::string id;
    std::string type;
    std::string region;
    std::vector<std::string> names;
    std::string text;
  };

  bool inGame(const Parse& parse) { return parse.path.size() >= 2 && parse.path[1] == "game"; }

  void started(GMarkupParseContext*, const char* element, const char**, const char**, gpointer data, GError**) {
    auto& parse = *static_cast<Parse*>(data);
    parse.path.emplace_back(element);
    parse.text.clear();
    if (parse.path.size() == 2 && parse.path[1] == "game") {
      parse.id.clear();
      parse.type.clear();
      parse.region.clear();
      parse.names.clear();
    }
  }

  void ended(GMarkupParseContext*, const char* element, gpointer data, GError**) {
    auto& parse = *static_cast<Parse*>(data);
    const std::string_view name(element);
    if (inGame(parse) && parse.path.size() == 3) {
      if (name == "id") {
        parse.id = parse.text;
      } else if (name == "type") {
        parse.type = parse.text;
      } else if (name == "region") {
        parse.region = parse.text;
      }
    } else if (inGame(parse) && parse.path.size() == 4 && parse.path[2] == "locale" && name == "title") {
      parse.names.push_back(parse.text);
    } else if (parse.path.size() == 2 && name == "game" && (parse.type == "Switch" || parse.type == "eShop") && !parse.id.empty()) {
      for (const auto& title : parse.names) {
        parse.entries.push_back({title, parse.id, parse.region, parse.type == "Switch"});
      }
    }
    parse.path.pop_back();
    parse.text.clear();
  }

  void text(GMarkupParseContext*, const char* text, gsize size, gpointer data, GError**) {
    auto& parse = *static_cast<Parse*>(data);
    if (inGame(parse)) {
      parse.text.append(text, size);
    }
  }

  // Where a release's covers are filed, the best first.
  std::vector<std::string_view> regionCodes(std::string_view region, std::string_view european) {
    std::vector<std::string_view> codes;
    if ((region == "ALL" || region == "PAL") && !european.empty()) {
      codes.push_back(european);
    }
    if (region == "PAL") {
      codes.push_back("EN");
    } else if (region == "NTSC-J") {
      codes.push_back("JA");
    } else if (region == "KOR") {
      codes.push_back("KO");
    } else if (region == "NTSC-U") {
      codes.push_back("US");
    } else {
      codes.push_back("US");
      codes.push_back("EN");
    }
    return codes;
  }

  int rank(std::string_view region) {
    constexpr std::array<std::string_view, 3> kOrder{"ALL", "PAL", "NTSC-U"};
    const auto found = std::ranges::find(kOrder, region);
    return static_cast<int>(found - kOrder.begin());
  }
} // namespace

bool borne::SwitchTdb::load(const std::filesystem::path& zip) {
  archive* reader = archive_read_new();
  archive_read_support_format_zip(reader);
  if (archive_read_open_filename(reader, zip.c_str(), 1 << 16) != ARCHIVE_OK) {
    archive_read_free(reader);
    return false;
  }
  archive_entry* entry = nullptr;
  while (archive_read_next_header(reader, &entry) == ARCHIVE_OK) {
    if (!std::string_view(archive_entry_pathname(entry)).ends_with(".xml")) {
      continue;
    }
    std::string xml;
    const void* block = nullptr;
    size_t size = 0;
    la_int64_t offset = 0;
    while (archive_read_data_block(reader, &block, &size, &offset) == ARCHIVE_OK) {
      xml.append(static_cast<const char*>(block), size);
    }
    addXml(xml);
    break;
  }
  archive_read_free(reader);
  return !empty();
}

void borne::SwitchTdb::addXml(std::string_view xml) {
  Parse parse;
  const GMarkupParser parser{started, ended, text, nullptr, nullptr};
  GMarkupParseContext* context = g_markup_parse_context_new(&parser, G_MARKUP_DEFAULT_FLAGS, &parse, nullptr);
  g_markup_parse_context_parse(context, xml.data(), static_cast<gssize>(xml.size()), nullptr);
  g_markup_parse_context_end_parse(context, nullptr);
  g_markup_parse_context_free(context);
  for (auto& entry : parse.entries) {
    const auto key = looseTitle(entry.title);
    if (key.empty()) {
      continue;
    }
    auto& known = m_titles[key];
    if (std::ranges::none_of(known, [&entry](const Release& r) { return r.id == entry.id; })) {
      known.push_back({std::move(entry.id), std::move(entry.region), entry.boxed});
    }
  }
}

std::vector<std::string> borne::SwitchTdb::coverUrls(std::string_view stem, std::string_view language) const {
  const auto found = m_titles.find(looseTitle(stem));
  if (found == m_titles.end()) {
    return {};
  }
  auto releases = found->second;
  // A Japanese or Korean box says less than a case with the title in English.
  std::ranges::stable_sort(releases, {}, [](const Release& r) {
    return std::tuple(r.region == "NTSC-J" || r.region == "KOR", !r.boxed, rank(r.region));
  });
  const auto european = gameTdbLanguage(language);
  std::vector<std::string> urls;
  for (const auto& release : releases) {
    for (const auto code : regionCodes(release.region, european)) {
      for (const char* kind : {"coverM", "cover"}) {
        auto url = std::format("https://art.gametdb.com/switch/{}/{}/{}.jpg", kind, code, release.id);
        if (!std::ranges::contains(urls, url)) {
          urls.push_back(std::move(url));
        }
      }
    }
  }
  if (urls.size() > 8) {
    urls.resize(8);
  }
  return urls;
}
