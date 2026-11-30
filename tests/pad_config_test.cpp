#include "check.h"
#include "launch/ini_file.h"
#include "launch/pad_config.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <glib.h>
#include <sstream>

using borne::Pad;
using borne::PadAxis;
using borne::PadBinding;
using borne::PadButton;

namespace {
  Pad dualSense(int index) {
    Pad pad;
    pad.name = "PS5 Controller";
    pad.dolphinIndex = index;
    pad.edenGuid = "0300000000000000e60c0000e60c0000";
    pad.edenPort = index;
    for (std::size_t i = 0; i < borne::kPadButtons; ++i) {
      pad.buttons[i] = {.kind = PadBinding::Kind::Button, .index = static_cast<int>(i), .hatMask = 0};
    }
    pad.buttons[static_cast<std::size_t>(PadButton::DpadUp)] = {.kind = PadBinding::Kind::Hat, .index = 0, .hatMask = 1};
    for (std::size_t i = 0; i < borne::kPadAxes; ++i) {
      pad.axes[i] = {.kind = PadBinding::Kind::Axis, .index = static_cast<int>(i), .hatMask = 0};
    }
    return pad;
  }

  std::string read(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
  }
} // namespace

int main() {
  const Pad pad = dualSense(0);
  CHECK(borne::edenButtonParam(pad, pad.buttons[0]) == "engine:sdl,port:0,guid:0300000000000000e60c0000e60c0000,button:0");
  CHECK(borne::edenButtonParam(pad, pad.buttons[static_cast<std::size_t>(PadButton::DpadUp)]) ==
        "engine:sdl,port:0,guid:0300000000000000e60c0000e60c0000,hat:0,direction:up");
  CHECK(borne::edenButtonParam(pad, pad.axes[static_cast<std::size_t>(PadAxis::LeftTrigger)]) ==
        "engine:sdl,port:0,guid:0300000000000000e60c0000e60c0000,axis:4,threshold:0.5,invert:+");
  CHECK(borne::edenButtonParam(pad, PadBinding{}).empty());
  CHECK(borne::edenStickParam(pad, pad.axes[0], pad.axes[1]) ==
        "engine:sdl,port:0,guid:0300000000000000e60c0000e60c0000,axis_x:0,axis_y:1,offset_x:0.000000,offset_y:0.000000,invert_x:+,invert_y:+");

  char pattern[] = "/tmp/borne-pads-XXXXXX";
  const std::filesystem::path root = g_mkdtemp(pattern);
  std::ofstream(root / "GCPadNew.ini") << "[GCPad1]\nDevice = XInput2/0/Virtual core pointer\nButtons/A = `Q`\n[GCPad3]\nDevice = Keep/0/Me\n";
  const std::vector<Pad> two{dualSense(0), dualSense(1)};
  CHECK(borne::writeDolphinPads(root, two));
  const std::string gc = read(root / "GCPadNew.ini");
  CHECK(gc.find("Device = SDL/0/PS5 Controller") != std::string::npos);
  CHECK(gc.find("Device = SDL/1/PS5 Controller") != std::string::npos);
  CHECK(gc.find("`Q`") == std::string::npos);
  CHECK(gc.find("Device = Keep/0/Me") != std::string::npos);
  const std::string wii = read(root / "WiimoteNew.ini");
  CHECK(wii.find("[Wiimote2]\nDevice = SDL/1/PS5 Controller\nSource = 1\n") != std::string::npos);
  CHECK(wii.find("[Wiimote3]\nSource = 0\n") != std::string::npos);
  CHECK(wii.find("Extension = Nunchuk") != std::string::npos);

  const auto eden = root / "eden" / "sdl2-config.ini";
  CHECK(borne::writeEdenPads(eden, {}));
  CHECK(!std::filesystem::exists(eden));
  CHECK(borne::writeEdenPads(eden, two));
  const std::string controls = read(eden);
  CHECK(controls.find("player_0_connected\\default=false\nplayer_0_connected=true\n") != std::string::npos);
  CHECK(controls.find("player_1_button_a=\"engine:sdl,port:1,guid:0300000000000000e60c0000e60c0000,button:1\"") != std::string::npos);
  CHECK(controls.find("player_2_connected=false") != std::string::npos);

  const auto options = borne::dolphinPadOptions(0);
  CHECK(options.size() == 8 && options[1] == "Dolphin.Core.SIDevice0=6" && options[3] == "Dolphin.Core.SIDevice1=0");

  std::filesystem::remove_all(root);
  // Mednafen: the ID it printed for a DualSense, and the DualShock it gets.
  constexpr std::array<int, 4> counts{6, 13, 1, 0};
  CHECK(borne::mednafenJoystickId("DualSense Wireless Controller", counts, 0) == "1d7c103411c106540006000d00010000");
  CHECK(borne::mednafenJoystickId("DualSense Wireless Controller", counts, 1) == "1d7c103411c106540006000d00010001");
  Pad medPad = dualSense(0);
  medPad.mednafenId = "1d7c103411c106540006000d00010000";
  medPad.joystickButtons = 13;
  const auto medSettings = borne::mednafenSettings(std::vector<Pad>{medPad});
  const auto setting = [&](std::string_view key) {
    for (const auto& [k, v] : medSettings) {
      if (k == key) {
        return v;
      }
    }
    return std::string("missing");
  };
  CHECK(setting("command.exit") == "keyboard 0x0 69 || keyboard 0x0 41");
  CHECK(setting("psx.input.port1") == "dualshock");
  CHECK(setting("psx.input.port1.dualshock.cross") == "joystick 0x1d7c103411c106540006000d00010000 button_0");
  CHECK(setting("psx.input.port1.dualshock.up") == "joystick 0x1d7c103411c106540006000d00010000 button_13");
  CHECK(setting("psx.input.port1.dualshock.l2") == "joystick 0x1d7c103411c106540006000d00010000 abs_4-+");
  CHECK(setting("psx.input.port1.dualshock.lstick_up") == "joystick 0x1d7c103411c106540006000d00010000 abs_1-");
  CHECK(setting("psx.input.port1.dualshock.rstick_right") == "joystick 0x1d7c103411c106540006000d00010000 abs_2+");
  CHECK(setting("psx.input.port2") == "missing");

  const auto cfg = root / "mednafen" / "mednafen.cfg";
  std::filesystem::create_directories(cfg.parent_path());
  std::ofstream(cfg) << ";VERSION 1.32.1\npsx.input.port1 gamepad\npsx.input.port1.dualshock.cross \nvideo.fs 0\n";
  CHECK(borne::writeMednafenSettings(cfg, medSettings));
  const std::string text = read(cfg);
  CHECK(text.starts_with(";VERSION 1.32.1\npsx.input.port1 dualshock\npsx.input.port1.dualshock.cross joystick 0x1d7c"));
  CHECK(text.contains("\ncommand.exit keyboard 0x0 69 || keyboard 0x0 41\n"));
  CHECK(text.contains("\nvideo.fs 0\n") && text.contains("psx.input.port1.dualshock.r2 joystick"));
  std::filesystem::remove_all(root);

  return 0;
}
