#include "ui/settings_page.h"

#include "library/systems.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/label.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <format>

namespace {
  constexpr float kMaxContentWidth = 760.0F;
  // One width for every button of the page, so the rows line up.
  constexpr float kButtonWidth = 160.0F;

  std::unique_ptr<Label> plain(std::string value, float size, ColorRole role) {
    return ui::label({
        .text = std::move(value),
        .fontSize = size,
        .color = colorSpecFromRole(role),
        .configure = [](Label& label) { label.setUseMarkup(false); },
    });
  }

  std::unique_ptr<Label> heading(std::string value) {
    return ui::label({
        .text = std::move(value),
        .fontSize = Style::fontSizeTitle,
        .fontWeight = FontWeight::Bold,
        .color = colorSpecFromRole(ColorRole::OnSurface),
        .configure = [](Label& label) { label.setUseMarkup(false); },
    });
  }

  // A card row: title and explanation on the left, the controls on the right.
  std::unique_ptr<Flex> row(std::string title, std::string detail, std::unique_ptr<Node> controls) {
    auto texts = ui::column({.align = FlexAlign::Stretch, .gap = 2.0F, .flexGrow = 1.0F});
    texts->addChild(plain(std::move(title), Style::fontSizeBody, ColorRole::OnSurface));
    if (!detail.empty()) {
      texts->addChild(plain(std::move(detail), Style::fontSizeCaption, ColorRole::OnSurfaceVariant));
    }
    auto out = ui::row({
        .align = FlexAlign::Center,
        .gap = Style::spaceMd,
        .paddingV = Style::spaceSm,
        .paddingH = Style::spaceMd,
        .fill = colorSpecFromRole(ColorRole::SurfaceContainer),
        .styleRadius = Style::radiusLg,
    });
    out->addChild(std::move(texts));
    out->addChild(std::move(controls));
    return out;
  }

  std::unique_ptr<Node> button(std::string text, bool enabled, std::function<void()> click) {
    return ui::button({
        .text = std::move(text),
        .variant = ButtonVariant::Outline,
        .width = kButtonWidth,
        .onClick = std::move(click),
        .configure = [enabled](Button& control) { control.setEnabled(enabled); },
    });
  }
} // namespace

borne::SettingsPage::SettingsPage(Callbacks callbacks) : m_callbacks(std::move(callbacks)) {
  setDirection(FlexDirection::Vertical);
  setAlign(FlexAlign::Stretch);
  addChild(ui::row(
      {.align = FlexAlign::Center, .gap = Style::spaceSm, .paddingH = Style::spaceLg, .height = 56.0F},
      ui::button({
          .glyph = "arrow-left",
          .variant = ButtonVariant::Ghost,
          .tooltip = "Back to the games",
          .onClick = [this] { m_callbacks.back(); },
      }),
      ui::label({
          .text = "Settings",
          .fontSize = Style::fontSizeHeader,
          .fontWeight = FontWeight::Bold,
          .color = colorSpecFromRole(ColorRole::OnSurface),
          .configure = [](Label& label) { label.setUseMarkup(false); },
      })
  ));
  ScrollView* scroll = nullptr;
  addChild(ui::scrollView({
      .out = &scroll,
      .state = &m_scrollState,
      .scrollbarVisible = true,
      .flexGrow = 1.0F,
      .configure = [](ScrollView& view) {
        view.clearFill();
        view.clearBorder();
      },
  }));
  Flex* content = scroll->content();
  content->setDirection(FlexDirection::Vertical);
  content->setAlign(FlexAlign::Center);
  content->addChild(ui::column({
      .out = &m_body,
      .align = FlexAlign::Stretch,
      .gap = Style::spaceXs,
      .paddingV = Style::spaceSm,
      .paddingH = Style::spaceLg,
      .maxWidth = kMaxContentWidth,
      .fillWidth = true,
  }));
}

void borne::SettingsPage::setFolders(std::map<std::string, std::pair<std::filesystem::path, bool>> folders) {
  m_folders = std::move(folders);
  m_stale = true;
}

void borne::SettingsPage::setEden(EdenStatus status) {
  m_eden = status;
  m_stale = true;
}

void borne::SettingsPage::setPs3Firmware(std::string version) {
  m_ps3Firmware = std::move(version);
  m_stale = true;
}

void borne::SettingsPage::setPs2Bios(std::size_t count) {
  m_ps2Bios = count;
  m_stale = true;
}

void borne::SettingsPage::setPsxBios(std::size_t count) {
  m_psxBios = count;
  m_stale = true;
}

void borne::SettingsPage::setPs4Modules(std::size_t count) {
  m_ps4Modules = count;
  m_stale = true;
}

void borne::SettingsPage::setMessage(std::string message, bool failed) {
  m_message = std::move(message);
  m_failed = failed;
  m_stale = true;
}

void borne::SettingsPage::setBusy(bool busy) {
  m_busy = busy;
  m_stale = true;
}

void borne::SettingsPage::sync() {
  if (m_stale) {
    rebuild();
    m_stale = false;
  }
}

void borne::SettingsPage::rebuild() {
  while (!m_body->children().empty()) {
    m_body->removeChild(m_body->children().back().get());
  }
  const auto gap = [this] { m_body->addChild(ui::row({.height = Style::spaceMd})); };

  m_body->addChild(heading("Game Folders"));
  for (const auto& system : systems()) {
    const std::string id(system.id);
    const auto found = m_folders.find(id);
    if (found == m_folders.end()) {
      continue;
    }
    const auto& [folder, chosen] = found->second;
    auto controls = ui::row({.align = FlexAlign::Center, .gap = Style::spaceSm});
    if (chosen) {
      controls->addChild(button("Default", true, [this, id] { m_callbacks.resetFolder(id); }));
    }
    controls->addChild(button("Change", true, [this, id] { m_callbacks.chooseFolder(id); }));
    m_body->addChild(row(std::string(system.title), folder.string(), std::move(controls)));
  }
  gap();

  // Only the emulators that are installed have a section.
  const auto installed = [](Emulator emulator) { return std::ranges::contains(systems(), emulator, &System::emulator); };
  if (installed(Emulator::Eden)) {
    m_body->addChild(heading("Switch"));
    m_body->addChild(row(
        "Keys",
        m_eden.keys ? "prod.keys is installed" : "Eden needs prod.keys to start games. Pick it and title.keys, or a zip file with them.",
        button("Install Keys", !m_busy, [this] { m_callbacks.installKeys(); })
    ));
    m_body->addChild(row(
        "Firmware",
        m_eden.firmware > 0 ? std::format("{} files are installed; installing replaces them", m_eden.firmware)
                            : "Some games need it. Pick the zip file, or all .nca files of the unpacked firmware.",
        button("Install Firmware", !m_busy, [this] { m_callbacks.installFirmware(); })
    ));
    gap();
  }

  if (installed(Emulator::GooseStation)) {
    m_body->addChild(heading("PlayStation"));
    m_body->addChild(row(
        "BIOS",
        m_psxBios > 0 ? std::format("{} BIOS images are installed", m_psxBios)
                      : "GooseStation needs a PlayStation BIOS. Pick the .bin file, or a zip file with it.",
        button("Install BIOS", !m_busy, [this] { m_callbacks.installPsxBios(); })
    ));
    gap();
  }

  if (installed(Emulator::Pcsx2)) {
    m_body->addChild(heading("PlayStation 2"));
    m_body->addChild(row(
        "BIOS",
        m_ps2Bios > 0 ? std::format("{} BIOS images are installed", m_ps2Bios)
                      : "PCSX2 needs a PS2 BIOS. Pick the .bin file, or a zip file with it.",
        button("Install BIOS", !m_busy, [this] { m_callbacks.installPs2Bios(); })
    ));
  }
  if (installed(Emulator::Rpcs3)) {
    m_body->addChild(heading("PlayStation 3"));
    m_body->addChild(row(
        "Firmware",
        m_ps3Firmware.empty() ? "RPCS3 needs it to start games. Pick PS3UPDAT.PUP." : std::format("Firmware {} is installed", m_ps3Firmware),
        button("Install Firmware", !m_busy, [this] { m_callbacks.installPs3Firmware(); })
    ));
    m_body->addChild(row(
        "PSN Games",
        "Pick .pkg files; the .rap licenses next to them are copied along.",
        button("Install Games", !m_busy, [this] { m_callbacks.installPs3Games(); })
    ));
    gap();
  }

  if (installed(Emulator::ShadPS4)) {
    m_body->addChild(heading("PlayStation 4"));
    m_body->addChild(row(
        "System modules",
        m_ps4Modules > 0 ? std::format("{} system modules are installed", m_ps4Modules)
                         : "Some games need modules of the PS4's firmware. Pick the .sprx files, or a zip file with them.",
        button("Install Modules", !m_busy, [this] { m_callbacks.installPs4Modules(); })
    ));
    gap();
  }

  if (m_busy || !m_message.empty()) {
    m_body->addChild(plain(
        m_busy ? std::string("Installing…") : m_message, Style::fontSizeCaption, m_failed ? ColorRole::Error : ColorRole::OnSurfaceVariant
    ));
  }
}
