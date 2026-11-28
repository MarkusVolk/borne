#pragma once

#include "ui/controls/grid_tile.h"

#include <filesystem>
#include <functional>
#include <string>

class Glyph;
class Image;
class Label;
class Renderer;

namespace borne {
  struct Game;
  struct System;

  // A game in the grid: its cover, or the system's mark while there is none, and the title below.
  class GameTile final : public GridTile {
  public:
    // coverLoaded runs when a cover finished loading after bind() asked for it.
    explicit GameTile(std::function<void()> coverLoaded);
    void bind(const Game& game, const System& system, const std::filesystem::path& cover, bool selected, bool hovered, Renderer& renderer);

  private:
    Image* m_cover = nullptr;
    Glyph* m_placeholder = nullptr;
    Label* m_title = nullptr;
    Label* m_system = nullptr;
    std::filesystem::path m_coverFile;
  };
} // namespace borne
