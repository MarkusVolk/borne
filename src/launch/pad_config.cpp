#include "launch/pad_config.h"

#include "launch/ini_file.h"

#include <array>
#include <format>
#include <fstream>
#include <map>
#include <glib.h>
#include <utility>

namespace {
  using borne::PadAxis;
  using borne::PadBinding;
  using borne::PadButton;

  using Entry = std::pair<std::string_view, std::string_view>;

  // Dolphin's own "SDL Gamepad" profile, by the positional names its SDL backend matches.
  constexpr std::array<Entry, 24> kGameCube{{
      {"Buttons/A", "`Button A`"},
      {"Buttons/B", "`Button B`"},
      {"Buttons/X", "`Button X`"},
      {"Buttons/Y", "`Button Y`"},
      {"Buttons/Z", "`Shoulder R`"},
      {"Buttons/Start", "`Start`"},
      {"Main Stick/Up", "`Left Y+`"},
      {"Main Stick/Down", "`Left Y-`"},
      {"Main Stick/Left", "`Left X-`"},
      {"Main Stick/Right", "`Left X+`"},
      {"Main Stick/Calibration", "100.00"},
      {"C-Stick/Up", "`Right Y+`"},
      {"C-Stick/Down", "`Right Y-`"},
      {"C-Stick/Left", "`Right X-`"},
      {"C-Stick/Right", "`Right X+`"},
      {"C-Stick/Calibration", "100.00"},
      {"Triggers/L", "`Trigger L`"},
      {"Triggers/R", "`Trigger R`"},
      {"Triggers/L-Analog", "`Trigger L`"},
      {"Triggers/R-Analog", "`Trigger R`"},
      {"D-Pad/Up", "`Pad N`"},
      {"D-Pad/Down", "`Pad S`"},
      {"D-Pad/Left", "`Pad W`"},
      {"D-Pad/Right", "`Pad E`"},
  }};

  // A Wii Remote held upright with a Nunchuk: the right stick points, the left stick is the Nunchuk's.
  constexpr std::array<Entry, 29> kWii{{
      {"Source", "1"},
      {"Buttons/A", "`Button A`"},
      {"Buttons/B", "`Trigger R`"},
      {"Buttons/1", "`Button X`"},
      {"Buttons/2", "`Button Y`"},
      {"Buttons/-", "`Back`"},
      {"Buttons/+", "`Start`"},
      {"Buttons/Home", "`Guide`"},
      {"D-Pad/Up", "`Pad N`"},
      {"D-Pad/Down", "`Pad S`"},
      {"D-Pad/Left", "`Pad W`"},
      {"D-Pad/Right", "`Pad E`"},
      {"IR/Up", "`Right Y+`"},
      {"IR/Down", "`Right Y-`"},
      {"IR/Left", "`Right X-`"},
      {"IR/Right", "`Right X+`"},
      {"Shake/X", "`Shoulder R`"},
      {"Shake/Y", "`Shoulder R`"},
      {"Shake/Z", "`Shoulder R`"},
      {"Extension", "Nunchuk"},
      {"Nunchuk/Buttons/C", "`Shoulder L`"},
      {"Nunchuk/Buttons/Z", "`Trigger L`"},
      {"Nunchuk/Stick/Up", "`Left Y+`"},
      {"Nunchuk/Stick/Down", "`Left Y-`"},
      {"Nunchuk/Stick/Left", "`Left X-`"},
      {"Nunchuk/Stick/Right", "`Left X+`"},
      {"Nunchuk/Shake/X", "`Thumb L`"},
      {"Nunchuk/Shake/Y", "`Thumb L`"},
      {"Nunchuk/Shake/Z", "`Thumb L`"},
  }};

  // Eden's buttons of a Pro Controller and the gamepad button each takes, by position as Eden maps them.
  constexpr std::array<std::pair<std::string_view, PadButton>, 16> kEdenButtons{{
      {"button_a", PadButton::East},
      {"button_b", PadButton::South},
      {"button_x", PadButton::North},
      {"button_y", PadButton::West},
      {"button_lstick", PadButton::LeftStick},
      {"button_rstick", PadButton::RightStick},
      {"button_l", PadButton::LeftShoulder},
      {"button_r", PadButton::RightShoulder},
      {"button_plus", PadButton::Start},
      {"button_minus", PadButton::Back},
      {"button_dleft", PadButton::DpadLeft},
      {"button_dup", PadButton::DpadUp},
      {"button_dright", PadButton::DpadRight},
      {"button_ddown", PadButton::DpadDown},
      {"button_home", PadButton::Guide},
      {"button_screenshot", PadButton::Misc1},
  }};

  std::string_view hatDirection(int mask) {
    switch (mask) {
    case 1:
      return "up";
    case 2:
      return "right";
    case 4:
      return "down";
    case 8:
      return "left";
    default:
      return "";
    }
  }

  std::string quoted(const std::string& value) { return "\"" + value + "\""; }

  const PadBinding& button(const borne::Pad& pad, PadButton which) { return pad.buttons[static_cast<std::size_t>(which)]; }
  const PadBinding& axis(const borne::Pad& pad, PadAxis which) { return pad.axes[static_cast<std::size_t>(which)]; }
} // namespace

bool borne::writeDolphinPads(const std::filesystem::path& configFolder, std::span<const Pad> pads) {
  IniFile gamecube(configFolder / "GCPadNew.ini", " = ");
  IniFile wii(configFolder / "WiimoteNew.ini", " = ");
  for (std::size_t player = 0; player < kMaxPlayers; ++player) {
    const std::string wiiSection = std::format("Wiimote{}", player + 1);
    if (player >= pads.size()) {
      wii.set(wiiSection, "Source", "0");
      continue;
    }
    const Pad& pad = pads[player];
    const std::string device = std::format("SDL/{}/{}", pad.dolphinIndex, pad.name);
    const std::string gcSection = std::format("GCPad{}", player + 1);
    gamecube.clearSection(gcSection);
    gamecube.set(gcSection, "Device", device);
    for (const auto& [key, value] : kGameCube) {
      gamecube.set(gcSection, key, value);
    }
    wii.clearSection(wiiSection);
    wii.set(wiiSection, "Device", device);
    for (const auto& [key, value] : kWii) {
      wii.set(wiiSection, key, value);
    }
  }
  return pads.empty() || (gamecube.save() && wii.save());
}

std::vector<std::string> borne::dolphinPadOptions(std::size_t pads) {
  std::vector<std::string> options;
  for (std::size_t port = 0; port < kMaxPlayers; ++port) {
    // A standard controller, or nothing; without pads port one keeps its default controller.
    const bool plugged = port < pads || (pads == 0 && port == 0);
    options.emplace_back("-C");
    options.push_back(std::format("Dolphin.Core.SIDevice{}={}", port, plugged ? 6 : 0));
  }
  return options;
}

std::string borne::edenButtonParam(const Pad& pad, const PadBinding& binding) {
  const std::string head = std::format("engine:sdl,port:{},guid:{}", pad.edenPort, pad.edenGuid);
  switch (binding.kind) {
  case PadBinding::Kind::Button:
    return std::format("{},button:{}", head, binding.index);
  case PadBinding::Kind::Axis:
    return std::format("{},axis:{},threshold:0.5,invert:+", head, binding.index);
  case PadBinding::Kind::Hat:
    return std::format("{},hat:{},direction:{}", head, binding.index, hatDirection(binding.hatMask));
  case PadBinding::Kind::None:
    break;
  }
  return {};
}

std::string borne::edenStickParam(const Pad& pad, const PadBinding& x, const PadBinding& y) {
  if (x.kind != PadBinding::Kind::Axis || y.kind != PadBinding::Kind::Axis) {
    return {};
  }
  return std::format(
      "engine:sdl,port:{},guid:{},axis_x:{},axis_y:{},offset_x:0.000000,offset_y:0.000000,invert_x:+,invert_y:+", pad.edenPort,
      pad.edenGuid, x.index, y.index
  );
}

bool borne::writeEdenPads(const std::filesystem::path& configFile, std::span<const Pad> pads) {
  if (pads.empty()) {
    return true;
  }
  IniFile ini(configFile, "=");
  const auto set = [&ini](const std::string& key, const std::string& value) {
    ini.set("Controls", key + "\\default", "false");
    ini.set("Controls", key, value);
  };
  for (std::size_t player = 0; player < kMaxPlayers; ++player) {
    const std::string prefix = std::format("player_{}_", player);
    if (player >= pads.size()) {
      set(prefix + "connected", "false");
      continue;
    }
    const Pad& pad = pads[player];
    set(prefix + "connected", "true");
    // The Pro Controller.
    set(prefix + "type", "0");
    for (const auto& [key, which] : kEdenButtons) {
      set(prefix + std::string(key), quoted(edenButtonParam(pad, button(pad, which))));
    }
    set(prefix + "button_zl", quoted(edenButtonParam(pad, axis(pad, PadAxis::LeftTrigger))));
    set(prefix + "button_zr", quoted(edenButtonParam(pad, axis(pad, PadAxis::RightTrigger))));
    set(prefix + "lstick", quoted(edenStickParam(pad, axis(pad, PadAxis::LeftX), axis(pad, PadAxis::LeftY))));
    set(prefix + "rstick", quoted(edenStickParam(pad, axis(pad, PadAxis::RightX), axis(pad, PadAxis::RightY))));
  }
  return ini.save();
}

std::string borne::rpcs3InputConfig(std::span<const Pad> pads) {
  const auto yamlString = [](std::string_view value) {
    std::string out = "\"";
    for (const char c : value) {
      if (c == '"' || c == '\\') {
        out += '\\';
      }
      out += c;
    }
    return out + '"';
  };
  std::string text;
  for (std::size_t player = 0; player < kMaxPlayers; ++player) {
    text += std::format("Player {} Input:\n", player + 1);
    if (player < pads.size()) {
      // RPCS3 numbers pads of the same name from 1, in the order SDL lists them, as Dolphin does from 0.
      text += "  Handler: SDL\n";
      text += std::format("  Device: {}\n", yamlString(std::format("{} {}", pads[player].name, pads[player].dolphinIndex + 1)));
    } else {
      text += "  Handler: \"Null\"\n  Device: \"Null\"\n";
    }
  }
  return text;
}

bool borne::writeRpcs3Pads(const std::filesystem::path& configFolder, std::span<const Pad> pads) {
  const auto folder = configFolder / "input_configs" / "global";
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  const auto file = folder / (std::string(kRpcs3InputConfig) + ".yml");
  const std::string text = rpcs3InputConfig(pads);
  return g_file_set_contents(file.c_str(), text.c_str(), static_cast<gssize>(text.size()), nullptr);
}

namespace {
  // GooseStation's controls of an analog controller and the gamepad control each takes by position.
  constexpr std::array<Entry, 24> kGooseStationPad{{
      {"Up", "DPadUp"},           {"Down", "DPadDown"},         {"Left", "DPadLeft"},         {"Right", "DPadRight"},
      {"Cross", "A"},             {"Circle", "B"},              {"Square", "X"},              {"Triangle", "Y"},
      {"Select", "Back"},         {"Start", "Start"},           {"L1", "LeftShoulder"},       {"R1", "RightShoulder"},
      {"L2", "+LeftTrigger"},     {"R2", "+RightTrigger"},      {"L3", "LeftStick"},          {"R3", "RightStick"},
      {"LLeft", "-LeftX"},        {"LRight", "+LeftX"},         {"LUp", "-LeftY"},            {"LDown", "+LeftY"},
      {"RLeft", "-RightX"},       {"RRight", "+RightX"},        {"RUp", "-RightY"},           {"RDown", "+RightY"},
  }};
} // namespace

bool borne::writeGooseStationPads(const std::filesystem::path& settingsFile, std::span<const Pad> pads) {
  IniFile ini(settingsFile, " = ");
  // Escape quits as in the other emulators; a short press of the PS button opens the pause menu.
  ini.set("Hotkeys", "PowerOff", "Keyboard/Escape");
  ini.set("Hotkeys", "OpenPauseMenu", pads.empty() ? "Keyboard/F12" : "SDL-0/Guide");
  for (std::size_t player = 0; player < std::min(pads.size(), kMaxPlayers); ++player) {
    const std::string section = std::format("Pad{}", player + 1);
    ini.clearSection(section);
    ini.set(section, "Type", "AnalogController");
    for (const auto& [control, binding] : kGooseStationPad) {
      ini.set(section, control, std::format("SDL-{}/{}", player, binding));
    }
    ini.set(section, "SmallMotor", std::format("SDL-{}/SmallMotor", player));
    ini.set(section, "LargeMotor", std::format("SDL-{}/LargeMotor", player));
  }
  // Players without a pad are unplugged; without any pad the first keeps GooseStation's keyboard.
  for (std::size_t player = std::max<std::size_t>(pads.size(), 1); player < kMaxPlayers; ++player) {
    const std::string section = std::format("Pad{}", player + 1);
    ini.clearSection(section);
    ini.set(section, "Type", "None");
  }
  std::error_code error;
  std::filesystem::create_directories(settingsFile.parent_path(), error);
  return ini.save();
}

std::string borne::mednafenJoystickId(std::string_view name, std::span<const int, 4> counts, int duplicate) {
  GChecksum* checksum = g_checksum_new(G_CHECKSUM_MD5);
  g_checksum_update(checksum, reinterpret_cast<const guchar*>(name.data()), static_cast<gssize>(name.size()));
  std::string id = std::string(g_checksum_get_string(checksum)).substr(0, 16);
  g_checksum_free(checksum);
  std::uint64_t low = 0;
  for (const int count : counts) {
    low = (low << 16) | static_cast<std::uint16_t>(count);
  }
  return id + std::format("{:016x}", low + static_cast<std::uint64_t>(duplicate));
}

namespace {
  // A control of the pad as Mednafen names it: button_N, four buttons per hat after the buttons,
  // abs_N- or abs_N+ for half an axis.
  std::string mednafenControl(const borne::Pad& pad, const borne::PadBinding& binding, char half) {
    switch (binding.kind) {
    case PadBinding::Kind::Button:
      return std::format("joystick 0x{} button_{}", pad.mednafenId, binding.index);
    case PadBinding::Kind::Hat: {
      const int direction = binding.hatMask == 1 ? 0 : binding.hatMask == 2 ? 1 : binding.hatMask == 4 ? 2 : 3;
      return std::format("joystick 0x{} button_{}", pad.mednafenId, pad.joystickButtons + binding.index * 4 + direction);
    }
    case PadBinding::Kind::Axis:
      return std::format("joystick 0x{} abs_{}{}", pad.mednafenId, binding.index, half);
    default:
      return {};
    }
  }

  // The six-button pad's buttons as RetroArch lays them out on a modern pad: A B C on the lower three
  // face buttons, X and Z on the shoulders, Y on the top face button.
  struct MegaDriveButton {
    std::string_view name;
    PadButton button;
  };
  constexpr std::array<MegaDriveButton, 8> kMegaDriveButtons{{
      {"a", PadButton::West},          {"b", PadButton::South},         {"c", PadButton::East},  {"x", PadButton::LeftShoulder},
      {"y", PadButton::North},         {"z", PadButton::RightShoulder}, {"start", PadButton::Start}, {"mode", PadButton::Back},
  }};

  // The D-pad, or the left stick.
  struct MegaDriveDirection {
    std::string_view name;
    PadButton button;
    PadAxis axis;
    char half;
  };
  constexpr std::array<MegaDriveDirection, 4> kMegaDriveDirections{{
      {"up", PadButton::DpadUp, PadAxis::LeftY, '-'},       {"down", PadButton::DpadDown, PadAxis::LeftY, '+'},
      {"left", PadButton::DpadLeft, PadAxis::LeftX, '-'},   {"right", PadButton::DpadRight, PadAxis::LeftX, '+'},
  }};

  constexpr std::size_t kMegaDrivePorts = 2;
} // namespace

std::vector<std::pair<std::string, std::string>> borne::mednafenSettings(std::span<const Pad> pads) {
  // F12 and Escape by their SDL scancodes.
  std::vector<std::pair<std::string, std::string>> settings{{"command.exit", "keyboard 0x0 69 || keyboard 0x0 41"}};
  for (std::size_t player = 0; player < std::min(pads.size(), kMegaDrivePorts); ++player) {
    const Pad& pad = pads[player];
    const std::string port = std::format("md.input.port{}", player + 1);
    const std::string prefix = port + ".gamepad6.";
    settings.emplace_back(port, "gamepad6");
    for (const auto& [name, button] : kMegaDriveButtons) {
      settings.emplace_back(prefix + std::string(name), mednafenControl(pad, pad.buttons[static_cast<std::size_t>(button)], 0));
    }
    for (const auto& [name, button, axis, half] : kMegaDriveDirections) {
      const std::string dpad = mednafenControl(pad, pad.buttons[static_cast<std::size_t>(button)], 0);
      const std::string stick = mednafenControl(pad, pad.axes[static_cast<std::size_t>(axis)], half);
      settings.emplace_back(prefix + std::string(name), dpad.empty() || stick.empty() ? dpad + stick : dpad + " || " + stick);
    }
  }
  return settings;
}

bool borne::writeMednafenSettings(const std::filesystem::path& configFile, std::span<const std::pair<std::string, std::string>> settings) {
  std::map<std::string, std::string, std::less<>> pending(settings.begin(), settings.end());
  std::string text;
  if (std::ifstream in(configFile); in) {
    std::string line;
    while (std::getline(in, line)) {
      const auto key = std::string_view(line).substr(0, line.find(' '));
      if (const auto found = pending.find(key); found != pending.end() && !line.starts_with(';')) {
        line = found->first + ' ' + found->second;
        pending.erase(found);
      }
      text += line + '\n';
    }
  }
  for (const auto& [key, value] : pending) {
    text += key + ' ' + value + '\n';
  }
  std::error_code error;
  std::filesystem::create_directories(configFile.parent_path(), error);
  const auto temporary = std::filesystem::path(configFile).concat(".borne");
  {
    std::ofstream out(temporary, std::ios::trunc);
    out << text;
    if (!out) {
      return false;
    }
  }
  std::filesystem::rename(temporary, configFile, error);
  return !error;
}
