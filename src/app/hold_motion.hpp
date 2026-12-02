#pragma once

#include <algorithm>

struct HoldMotion {
  float held_seconds = 0.0f;
  bool was_down = false;
  int pending_presses = 0;

  void press() {
    ++pending_presses;
    held_seconds = 0.0f;
    was_down = false;
  }

  float advance(bool down, float seconds) {
    const float initial = static_cast<float>(pending_presses);
    pending_presses = 0;
    if (!down) {
      held_seconds = 0.0f;
      was_down = false;
      return initial;
    }
    const float before = held_seconds;
    held_seconds += seconds;
    const float tap = initial > 0.0f ? initial : was_down ? 0.0f : 1.0f;
    was_down = true;
    constexpr float delay = 0.25f;
    constexpr float rate = 5.0f;
    return tap + rate * (std::max(held_seconds - delay, 0.0f) -
                             std::max(before - delay, 0.0f));
  }
};
