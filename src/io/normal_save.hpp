#pragma once
#include "game/session.hpp"
#include "scene/camera.hpp"
#include <filesystem>

struct SaveEntry {
  std::filesystem::path path;
  std::filesystem::file_time_type time;
  std::uint32_t seed=0;
  int world=0;
  int score=0, turns=0;
  bool finished=false;
  bool checkpoint=false;
  std::u32string_view error;
};

struct NormalSave {
  static std::vector<SaveEntry> list(const std::filesystem::path&, std::error_code&);
  static bool write(const std::filesystem::path&, const GameSession&, const Camera&, bool checkpoint=false);
  static std::u32string_view read(const std::filesystem::path&, GameSession&, Camera&, const PlayerProfile&, int counted=0);
};
