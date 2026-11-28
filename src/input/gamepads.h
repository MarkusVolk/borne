#pragma once

#include "core/poll_source.h"
#include "library/pad.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <vector>

struct SDL_Gamepad;

namespace borne {
  // The gamepads through SDL3: what the emulators will see of them, and their presses as launcher
  // commands. Held directions repeat like keys; Quit is the guide button held for a second, or Back
  // and Start together.
  class Gamepads final : public PollSource {
  public:
    enum class Command : std::uint8_t { Up, Down, Left, Right, Accept, Back, Previous, Next, Quit };

    explicit Gamepads(std::function<void(Command)> command);
    ~Gamepads() override;
    Gamepads(const Gamepads&) = delete;
    Gamepads& operator=(const Gamepads&) = delete;

    // The connected pads in SDL's order.
    std::vector<Pad> pads() const;

    int pollTimeoutMs() const override;
    void dispatch(const std::vector<pollfd>& fds, std::size_t startIdx) override;

  protected:
    void doAddPollFds(std::vector<pollfd>&) override {}

  private:
    using Clock = std::chrono::steady_clock;
    enum class Direction : std::uint8_t { None, Up, Down, Left, Right };

    void handleEvents();
    void button(int button, bool pressed);
    void updateDirection();

    std::function<void(Command)> m_command;
    bool m_ready = false;
    std::vector<SDL_Gamepad*> m_open;
    // Per direction: held by the d-pad, held by the stick.
    std::array<bool, 5> m_dpad{};
    std::array<bool, 5> m_stick{};
    Direction m_held = Direction::None;
    Clock::time_point m_repeatAt;
    bool m_backHeld = false;
    bool m_startHeld = false;
    bool m_guideHeld = false;
    bool m_guideFired = false;
    Clock::time_point m_guideSince;
    Clock::time_point m_nextTick;
  };
} // namespace borne
