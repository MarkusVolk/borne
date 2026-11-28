#include "ui/game_tile.h"

#include "library/game.h"
#include "library/systems.h"
#include "ui/builders.h"
#include "ui/controls/glyph.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "ui/palette.h"
#include "ui/style.h"

namespace {
  constexpr int kCoverPixels = 384;
}

borne::GameTile::GameTile(std::function<void()> coverLoaded) {
  setDirection(FlexDirection::Vertical);
  setAlign(FlexAlign::Stretch);
  setGap(Style::spaceXs);
  setPadding(Style::spaceSm);
  setStyleRadius(Style::radiusLg);

  // Stretched, so the picture takes the tile's width before its size is known.
  addChild(ui::column(
      {.align = FlexAlign::Stretch, .justify = FlexJustify::Center, .flexGrow = 1.0F},
      ui::image({
          .out = &m_cover,
          .fit = ImageFit::Contain,
          .flexGrow = 1.0F,
          .configure = [coverLoaded = std::move(coverLoaded)](Image& image) { image.setAsyncReadyCallback(coverLoaded); },
      }),
      ui::row(
          {.justify = FlexJustify::Center},
          ui::glyph({
              .out = &m_placeholder,
              .glyph = "device-gamepad-2",
              .glyphSize = 56.0F,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
          })
      )
  ));
  addChild(ui::label({
      .out = &m_title,
      .fontSize = Style::fontSizeBody,
      .fontWeight = FontWeight::Medium,
      .color = colorSpecFromRole(ColorRole::OnSurface),
      .maxLines = 2,
      .textAlign = TextAlign::Center,
      .ellipsize = TextEllipsize::End,
      .configure = [](Label& label) { label.setUseMarkup(false); },
  }));
  addChild(ui::label({
      .out = &m_system,
      .fontSize = Style::fontSizeMini,
      .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
      .maxLines = 1,
      .textAlign = TextAlign::Center,
      .configure = [](Label& label) { label.setUseMarkup(false); },
  }));
}

void borne::GameTile::bind(
    const Game& game, const System& system, const std::filesystem::path& cover, bool selected, bool hovered, Renderer& renderer
) {
  setFill(colorSpecFromRole(
      selected  ? ColorRole::SecondaryContainer
      : hovered ? ColorRole::SurfaceContainerHigh
                : ColorRole::SurfaceContainer
  ));
  if (cover != m_coverFile) {
    m_coverFile = cover;
    if (m_coverFile.empty()) {
      m_cover->clear(renderer);
    } else {
      ImageSourceOptions options;
      options.targetSize = kCoverPixels;
      options.mipmap = true;
      m_cover->setSourceFile(renderer, m_coverFile.string(), options);
    }
  }
  const bool hasCover = !m_coverFile.empty();
  m_cover->setVisible(hasCover);
  m_cover->setParticipatesInLayout(hasCover);
  m_placeholder->setVisible(!hasCover);
  m_placeholder->parent()->setParticipatesInLayout(!hasCover);
  m_placeholder->setGlyph(std::string(system.glyph));
  m_title->setText(game.title);
  m_system->setText(std::string(system.title));
}
