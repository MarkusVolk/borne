#pragma once

#include "library/pad.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace borne {
  // At most this many pads become players; more are left alone.
  inline constexpr std::size_t kMaxPlayers = 4;

  // Gives the first pads the GameCube controller ports in GCPadNew.ini and the Wii Remotes, each with a
  // Nunchuk, in WiimoteNew.ini of Dolphin's configuration folder. The other players' sections are
  // left as they are; a Wii Remote without a pad is switched off.
  bool writeDolphinPads(const std::filesystem::path& configFolder, std::span<const Pad> pads);
  // The run-time options that plug in a GameCube controller for each pad and unplug the other ports.
  std::vector<std::string> dolphinPadOptions(std::size_t pads);

  // Maps the first pads to Eden's players as Pro Controllers in its eden-cli configuration file, and
  // disconnects the players without one. Without any pad the configuration stays as it is.
  bool writeEdenPads(const std::filesystem::path& configFile, std::span<const Pad> pads);

  // The input configuration Borne writes for RPCS3, in its input_configs/global folder.
  inline constexpr std::string_view kRpcs3InputConfig = "Borne";
  // Gives the first pads RPCS3's players through its SDL handler, which brings its own mapping of
  // SDL's standard gamepad; the other players get none. The file is Borne's own and written anew.
  bool writeRpcs3Pads(const std::filesystem::path& configFolder, std::span<const Pad> pads);
  // The text of that file.
  std::string rpcs3InputConfig(std::span<const Pad> pads);

  // Gives the first pads GooseStation's ports as analog controllers in its settings.ini, through its SDL
  // source, and unplugs the other ports; Escape quits as in the other emulators. Its other settings stay.
  bool writeGooseStationPads(const std::filesystem::path& settingsFile, std::span<const Pad> pads);

  // The ID Mednafen gives an SDL joystick: the start of the MD5 of its name, then its numbers of axes,
  // buttons, hats and balls, plus how many joysticks of the same ID came before it.
  std::string mednafenJoystickId(std::string_view name, std::span<const int, 4> counts, int duplicate);
  // The settings of mednafen.cfg Borne keeps: six-button Mega Drive pads for the first two pads, and
  // Escape as well as Mednafen's F12 to quit, as in the other emulators.
  std::vector<std::pair<std::string, std::string>> mednafenSettings(std::span<const Pad> pads);
  // Sets `settings` in mednafen.cfg, leaving its other lines as they are.
  bool writeMednafenSettings(const std::filesystem::path& configFile, std::span<const std::pair<std::string, std::string>> settings);

  // Eden's parameter text for one control of a pad: engine, port, guid, then the binding.
  std::string edenButtonParam(const Pad& pad, const PadBinding& binding);
  std::string edenStickParam(const Pad& pad, const PadBinding& x, const PadBinding& y);
} // namespace borne
