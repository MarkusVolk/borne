#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace borne {
  // Where a control of SDL's standard gamepad sits on the joystick underneath.
  struct PadBinding {
    enum class Kind : std::uint8_t { None, Button, Axis, Hat };
    Kind kind = Kind::None;
    int index = 0;
    // SDL's hat bits for Kind::Hat: 1 up, 2 right, 4 down, 8 left.
    int hatMask = 0;
  };

  // SDL3's standard gamepad, in the order of SDL_GamepadButton and SDL_GamepadAxis.
  enum class PadButton : std::uint8_t {
    South, East, West, North, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
    DpadUp, DpadDown, DpadLeft, DpadRight, Misc1,
  };
  enum class PadAxis : std::uint8_t { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };
  inline constexpr std::size_t kPadButtons = 16;
  inline constexpr std::size_t kPadAxes = 6;

  // A connected gamepad as the emulators will find it.
  struct Pad {
    // SDL's name, which Dolphin calls the device by.
    std::string name;
    // Dolphin's number among devices of the same name, from 0.
    int dolphinIndex = 0;
    // The joystick GUID as Eden writes it: 32 hex digits with the name checksum zeroed.
    std::string edenGuid;
    // Eden's number among joysticks of the same GUID, from 0.
    int edenPort = 0;
    // Mednafen's ID of the joystick, 32 hex digits, and the number of its buttons, after which
    // Mednafen counts four buttons per hat.
    std::string mednafenId;
    int joystickButtons = 0;
    std::array<PadBinding, kPadButtons> buttons{};
    std::array<PadBinding, kPadAxes> axes{};
  };
} // namespace borne
