#pragma once

#include "library/pad.h"

#include <filesystem>
#include <span>
#include <string>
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

  // Eden's parameter text for one control of a pad: engine, port, guid, then the binding.
  std::string edenButtonParam(const Pad& pad, const PadBinding& binding);
  std::string edenStickParam(const Pad& pad, const PadBinding& x, const PadBinding& y);
} // namespace borne
