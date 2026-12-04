#include "input/gamepads.h"

#include "core/log.h"
#include "launch/pad_config.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <format>
#include <map>

namespace {
  const Logger kLog("gamepads");
  constexpr auto kActivePoll = std::chrono::milliseconds(16);
  constexpr auto kIdlePoll = std::chrono::milliseconds(500);
  constexpr auto kRepeatDelay = std::chrono::milliseconds(400);
  constexpr auto kRepeatInterval = std::chrono::milliseconds(110);
  constexpr auto kGuideHold = std::chrono::seconds(1);
  // Half way, as Eden's stick-as-button threshold.
  constexpr int kStickThreshold = 16384;

  borne::PadBinding bindingFrom(const SDL_GamepadBinding& binding) {
    switch (binding.input_type) {
    case SDL_GAMEPAD_BINDTYPE_BUTTON:
      return {.kind = borne::PadBinding::Kind::Button, .index = binding.input.button, .hatMask = 0};
    case SDL_GAMEPAD_BINDTYPE_AXIS:
      return {.kind = borne::PadBinding::Kind::Axis, .index = binding.input.axis.axis, .hatMask = 0};
    case SDL_GAMEPAD_BINDTYPE_HAT:
      return {.kind = borne::PadBinding::Kind::Hat, .index = binding.input.hat.hat, .hatMask = binding.input.hat.hat_mask};
    default:
      return {};
    }
  }

  std::string edenGuid(SDL_Joystick* joystick) {
    SDL_GUID guid = SDL_GetJoystickGUID(joystick);
    // Eden leaves out the checksum of the name, bytes 2 and 3.
    guid.data[2] = 0;
    guid.data[3] = 0;
    std::string text;
    for (const auto byte : guid.data) {
      text += std::format("{:02x}", byte);
    }
    return text;
  }
} // namespace

borne::Gamepads::Gamepads(std::function<void(Command)> command) : m_command(std::move(command)) {
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  m_ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
  if (!m_ready) {
    kLog.warn("no gamepads: {}", SDL_GetError());
  }
  m_nextTick = Clock::now();
}

borne::Gamepads::~Gamepads() {
  for (SDL_Gamepad* gamepad : m_open) {
    SDL_CloseGamepad(gamepad);
  }
  if (m_ready) {
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
  }
}

std::vector<borne::Pad> borne::Gamepads::pads() const {
  std::vector<Pad> pads;
  std::map<std::string, int> names, guids, mednafenIds;
  for (SDL_Gamepad* gamepad : m_open) {
    Pad pad;
    const char* name = SDL_GetGamepadName(gamepad);
    pad.name = name ? name : "Unknown";
    pad.dolphinIndex = names[pad.name]++;
    SDL_Joystick* joystick = SDL_GetGamepadJoystick(gamepad);
    pad.edenGuid = edenGuid(joystick);
    pad.edenPort = guids[pad.edenGuid]++;
    const char* joystickName = SDL_GetJoystickName(joystick);
    pad.joystickButtons = SDL_GetNumJoystickButtons(joystick);
    const auto counts = std::array{SDL_GetNumJoystickAxes(joystick), pad.joystickButtons, SDL_GetNumJoystickHats(joystick), SDL_GetNumJoystickBalls(joystick)};
    const std::string mednafenKey = std::format("{}/{}/{}/{}/{}", joystickName ? joystickName : "", counts[0], counts[1], counts[2], counts[3]);
    pad.mednafenId = mednafenJoystickId(joystickName ? joystickName : "", counts, mednafenIds[mednafenKey]++);
    int count = 0;
    SDL_GamepadBinding** bindings = SDL_GetGamepadBindings(gamepad, &count);
    for (int i = 0; bindings && i < count; ++i) {
      const SDL_GamepadBinding& binding = *bindings[i];
      if (binding.output_type == SDL_GAMEPAD_BINDTYPE_BUTTON && binding.output.button >= 0 &&
          static_cast<std::size_t>(binding.output.button) < kPadButtons) {
        pad.buttons[static_cast<std::size_t>(binding.output.button)] = bindingFrom(binding);
      } else if (binding.output_type == SDL_GAMEPAD_BINDTYPE_AXIS && binding.output.axis.axis >= 0 &&
                 static_cast<std::size_t>(binding.output.axis.axis) < kPadAxes) {
        pad.axes[static_cast<std::size_t>(binding.output.axis.axis)] = bindingFrom(binding);
      }
    }
    SDL_free(bindings);
    pads.push_back(std::move(pad));
  }
  return pads;
}

int borne::Gamepads::pollTimeoutMs() const {
  if (!m_ready) {
    return -1;
  }
  auto next = m_nextTick;
  if (m_held != Direction::None) {
    next = std::min(next, m_repeatAt);
  }
  if (m_guideHeld && !m_guideFired) {
    next = std::min(next, m_guideSince + kGuideHold);
  }
  const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(next - Clock::now()).count();
  return static_cast<int>(std::max<long long>(wait, 0));
}

void borne::Gamepads::dispatch(const std::vector<pollfd>&, std::size_t) {
  if (!m_ready) {
    return;
  }
  const auto now = Clock::now();
  if (now >= m_nextTick) {
    handleEvents();
    m_nextTick = now + (m_open.empty() ? kIdlePoll : kActivePoll);
  }
  if (m_held != Direction::None && now >= m_repeatAt) {
    m_repeatAt = now + kRepeatInterval;
    m_command(static_cast<Command>(static_cast<int>(m_held) - 1));
  }
  if (m_guideHeld && !m_guideFired && now >= m_guideSince + kGuideHold) {
    m_guideFired = true;
    m_command(Command::Quit);
  }
}

void borne::Gamepads::handleEvents() {
  SDL_UpdateGamepads();
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
      if (SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which)) {
        kLog.info("gamepad {}", SDL_GetGamepadName(gamepad) ? SDL_GetGamepadName(gamepad) : "without a name");
        m_open.push_back(gamepad);
      }
      break;
    case SDL_EVENT_GAMEPAD_REMOVED:
      std::erase_if(m_open, [&event](SDL_Gamepad* gamepad) {
        if (SDL_GetGamepadID(gamepad) != event.gdevice.which) {
          return false;
        }
        SDL_CloseGamepad(gamepad);
        return true;
      });
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
      button(event.gbutton.button, event.gbutton.down);
      break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
      if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) {
        m_stick[static_cast<int>(Direction::Left)] = event.gaxis.value < -kStickThreshold;
        m_stick[static_cast<int>(Direction::Right)] = event.gaxis.value > kStickThreshold;
        updateDirection();
      } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
        m_stick[static_cast<int>(Direction::Up)] = event.gaxis.value < -kStickThreshold;
        m_stick[static_cast<int>(Direction::Down)] = event.gaxis.value > kStickThreshold;
        updateDirection();
      }
      break;
    default:
      break;
    }
  }
}

void borne::Gamepads::button(int which, bool pressed) {
  kLog.debug("button {} {}", SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(which)), pressed ? "down" : "up");
  switch (which) {
  case SDL_GAMEPAD_BUTTON_DPAD_UP:
    m_dpad[static_cast<int>(Direction::Up)] = pressed;
    updateDirection();
    return;
  case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
    m_dpad[static_cast<int>(Direction::Down)] = pressed;
    updateDirection();
    return;
  case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
    m_dpad[static_cast<int>(Direction::Left)] = pressed;
    updateDirection();
    return;
  case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
    m_dpad[static_cast<int>(Direction::Right)] = pressed;
    updateDirection();
    return;
  case SDL_GAMEPAD_BUTTON_BACK:
    m_backHeld = pressed;
    break;
  case SDL_GAMEPAD_BUTTON_START:
    m_startHeld = pressed;
    break;
  case SDL_GAMEPAD_BUTTON_GUIDE:
    m_guideHeld = pressed;
    m_guideFired = false;
    m_guideSince = Clock::now();
    return;
  default:
    break;
  }
  if (!pressed) {
    return;
  }
  if (m_backHeld && m_startHeld) {
    m_command(Command::Quit);
  } else if (which == SDL_GAMEPAD_BUTTON_SOUTH || which == SDL_GAMEPAD_BUTTON_START) {
    m_command(Command::Accept);
  } else if (which == SDL_GAMEPAD_BUTTON_EAST) {
    m_command(Command::Back);
  } else if (which == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) {
    m_command(Command::Previous);
  } else if (which == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) {
    m_command(Command::Next);
  }
}

void borne::Gamepads::updateDirection() {
  Direction held = Direction::None;
  for (const auto direction : {Direction::Up, Direction::Down, Direction::Left, Direction::Right}) {
    if (m_dpad[static_cast<int>(direction)] || m_stick[static_cast<int>(direction)]) {
      held = direction;
      break;
    }
  }
  if (held == m_held) {
    return;
  }
  m_held = held;
  if (held != Direction::None) {
    m_repeatAt = Clock::now() + kRepeatDelay;
    m_command(static_cast<Command>(static_cast<int>(held) - 1));
  }
}
