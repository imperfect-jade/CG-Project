#pragma once
#include <SDL.h>
#include "dr_mp3.h"
#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

class Music {
 public:
  void init(const std::filesystem::path& assets);
  void toggle();
  void update();
  void close();
  bool enabled() const { return enabled_; }
  const std::string& status() const { return status_; }

 private:
  void play_next();
  static void SDLCALL fill(void* user, Uint8* buffer, int bytes);
  std::vector<std::filesystem::path> tracks_;
  std::filesystem::path preference_;
  size_t next_ = 0;
  bool enabled_ = true;
  SDL_AudioDeviceID device_ = 0;
  drmp3 decoder_{};
  std::atomic<bool> ended_{false};
  std::string status_;
};
