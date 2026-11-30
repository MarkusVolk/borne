#include "library/thumbnails.h"

#include <array>
#include <cctype>
#include <cstring>
#include <format>
#include <nlohmann/json.hpp>

void borne::ThumbnailIndex::add(std::string_view file) {
  if (!file.ends_with(".png") || file.size() <= 4) {
    return;
  }
  std::string name(file.substr(0, file.size() - 4));
  if (const auto loose = looseTitle(name); !loose.empty()) {
    m_loose[loose].push_back(name);
  }
  m_names.insert(std::move(name));
}

std::string borne::ThumbnailIndex::match(std::string_view stem) const {
  if (const auto exact = thumbnailName(stem); m_names.contains(exact)) {
    return exact;
  }
  if (stem.contains(" / ")) {
    for (std::size_t from = 0; from < stem.size();) {
      const auto to = stem.find(" / ", from);
      if (auto name = loosely(stem.substr(from, to == std::string_view::npos ? std::string_view::npos : to - from)); !name.empty()) {
        return name;
      }
      from = to == std::string_view::npos ? stem.size() : to + 3;
    }
  }
  return loosely(stem);
}

std::string borne::ThumbnailIndex::loosely(std::string_view title) const {
  const auto found = m_loose.find(looseTitle(title));
  if (found == m_loose.end()) {
    return {};
  }
  for (const char* region : {"(World", "(Europe", "(USA"}) {
    for (const auto& name : found->second) {
      if (name.find(region) != std::string::npos) {
        return name;
      }
    }
  }
  return found->second.front();
}

std::string borne::thumbnailName(std::string_view title) {
  std::string name(title);
  for (char& c : name) {
    if (std::strchr("&*/:`<>?\\|\"", c)) {
      c = '_';
    }
  }
  return name;
}

std::string borne::looseTitle(std::string_view title) {
  std::string lower;
  for (const char c : title.substr(0, title.find_first_of("(["))) {
    lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  if (lower.starts_with("disney's ")) {
    lower.erase(0, 9);
  }
  std::string out;
  std::string word;
  for (std::size_t i = 0; i <= lower.size(); ++i) {
    if (i < lower.size() && std::isalnum(static_cast<unsigned char>(lower[i]))) {
      word.push_back(lower[i]);
    } else if (i == lower.size() || lower[i] != '\'') {
      if (word != "the") {
        out += word;
      }
      word.clear();
    }
  }
  return out;
}

std::vector<std::string> borne::treePaths(const std::string& json) {
  std::vector<std::string> paths;
  const auto root = nlohmann::json::parse(json, nullptr, false);
  if (!root.is_object() || !root.contains("tree") || !root["tree"].is_array()) {
    return paths;
  }
  for (const auto& entry : root["tree"]) {
    if (entry.is_object() && entry.contains("path") && entry["path"].is_string()) {
      paths.push_back(entry["path"].get<std::string>());
    }
  }
  return paths;
}

std::string borne::treeSha(const std::string& json, std::string_view path) {
  const auto root = nlohmann::json::parse(json, nullptr, false);
  if (!root.is_object() || !root.contains("tree") || !root["tree"].is_array()) {
    return {};
  }
  for (const auto& entry : root["tree"]) {
    if (entry.is_object() && entry.value("path", "") == path) {
      const std::string sha = entry.value("sha", "");
      return sha.find_first_not_of("0123456789abcdef") == std::string::npos ? sha : std::string();
    }
  }
  return {};
}

std::string borne::thumbnailUrl(std::string_view collection, std::string_view kind, std::string_view name) {
  std::string escaped;
  for (const unsigned char c : std::string(name) + ".png") {
    if (std::isalnum(c) || std::strchr("-_.~", c)) {
      escaped.push_back(static_cast<char>(c));
    } else {
      escaped += std::format("%{:02X}", c);
    }
  }
  return std::format("https://raw.githubusercontent.com/libretro-thumbnails/{}/master/{}/{}", collection, kind, escaped);
}
