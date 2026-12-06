#pragma once

#include <SDL.h>
#include <cstdio>

// Stock BRICK PRO firmware exports PH3 and leaves the motor off at startup.
class RewardRumble {
 public:
  RewardRumble(bool handheld, SDL_GameController* controller)
      : handheld_(handheld), controller_(controller) {}

  void pulse() {
    if (handheld_) {
      if (set_motor(true)) {
        active_ = true;
        started_ = SDL_GetTicks();
      }
    } else if (controller_) {
      SDL_GameControllerRumble(controller_, 0x9000, 0x9000, duration_ms);
    }
  }

  void update() {
    if (active_ && SDL_GetTicks() - started_ >= duration_ms) stop();
  }

  void stop() {
    if (active_ && set_motor(false)) active_ = false;
  }

 private:
  static constexpr Uint32 duration_ms = 120;

  static bool set_motor(bool on) {
    auto* file = std::fopen("/sys/class/gpio/gpio227/value", "w");
    if (!file) return false;
    const bool written = std::fputc(on ? '1' : '0', file) != EOF;
    return std::fclose(file) == 0 && written;
  }

  bool handheld_, active_ = false;
  SDL_GameController* controller_;
  Uint32 started_ = 0;
};
