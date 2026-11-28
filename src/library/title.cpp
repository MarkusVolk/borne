#include "library/title.h"

#include <algorithm>
#include <cctype>

namespace {
  bool isDiscGroup(std::string_view group) {
    return group.starts_with("Disc ") || group.starts_with("disc ") || group.starts_with("Disk ");
  }

  void collapseSpaces(std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
      if (c == ' ' && (out.empty() || out.back() == ' ')) {
        continue;
      }
      out.push_back(c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '-')) {
      out.pop_back();
    }
    text = std::move(out);
  }
} // namespace

std::string borne::titleFromFileName(std::string_view stem) {
  std::string out;
  out.reserve(stem.size());
  for (std::size_t i = 0; i < stem.size(); ++i) {
    const char c = stem[i];
    if (c == '[' || c == '(') {
      const char close = c == '[' ? ']' : ')';
      const auto end = stem.find(close, i + 1);
      if (end == std::string_view::npos) {
        break;
      }
      const auto group = stem.substr(i + 1, end - i - 1);
      if (c == '(' && isDiscGroup(group)) {
        out.append(stem.substr(i, end - i + 1));
      }
      i = end;
      continue;
    }
    out.push_back(c == '_' ? ' ' : c);
  }
  collapseSpaces(out);
  return out.empty() ? std::string(stem) : out;
}

std::string borne::switchTitleId(std::string_view stem) {
  for (std::size_t open = stem.find('['); open != std::string_view::npos; open = stem.find('[', open + 1)) {
    const auto group = stem.substr(open + 1, 16);
    if (group.size() == 16 && open + 17 < stem.size() && stem[open + 17] == ']' &&
        std::ranges::all_of(group, [](unsigned char c) { return std::isxdigit(c) != 0; })) {
      std::string id(group);
      std::ranges::transform(id, id.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
      return id;
    }
  }
  return {};
}
