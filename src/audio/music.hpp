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
  void rustle();
  void select_track(int index);
  void toggle_repeat();
  bool repeats_one() const { return repeat_one_; }
  int count() const { return static_cast<int>(tracks_.size()); }
  int current() const { return current_; }
  std::u32string title(int index) const { return tracks_.at(index).stem().u32string(); }
  void close();
  bool enabled() const { return enabled_; }
  const std::string& status() const { return status_; }

 private:
  void play_next();
  bool open_audio(int rate, int channels);
  void save() const;
  static void SDLCALL fill(void* user, Uint8* buffer, int bytes);
  std::vector<std::filesystem::path> tracks_;
  std::filesystem::path preference_;
  int current_ = -1;
  bool repeat_one_ = false;
  std::string start_file_;
  size_t next_ = 0;
  bool enabled_ = true;
  SDL_AudioDeviceID device_ = 0;
  std::vector<Sint16> paper_;
  size_t paper_position_ = 0;
  drmp3 decoder_{};
  std::atomic<bool> ended_{false};
  std::string status_;
};
