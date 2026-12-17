#pragma once
#include "game/session.hpp"
#include "game/deck_snapshot.hpp"
#include "scene/camera.hpp"
#include "scene/lighting.hpp"
#include "scene/scene_object.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

constexpr int creative_map_version = 1;

struct CreativeMapData {
  int number = 0;
  std::vector<PlacedTile> board;
  std::vector<SceneObject> objects;
  Lighting lighting;
  Camera camera;
};

struct CreativeMapEntry {
  std::filesystem::path path;
  std::filesystem::file_time_type time{};
  int number = 0;
  int tiles = 0;
  int objects = 0;
  std::u32string_view error;
};

struct CreativeThumbnail {
  int width = 0;
  int height = 0;
  std::vector<unsigned char> rgba;
};

std::u32string creative_world_name(int number);
std::filesystem::path creative_world_path(const std::filesystem::path& folder, int number);
std::filesystem::path creative_thumbnail_path(const std::filesystem::path& map);

// Reads a saved map and converts it into a Normal custom-challenge deck.
// Returns an empty view on success, or a player-facing error otherwise.
std::u32string_view load_deck_snapshot(const std::filesystem::path& path,
                                       DeckSnapshot& snapshot);

struct CreativeMapStore {
  static std::vector<CreativeMapEntry> list(const std::filesystem::path& folder, std::error_code& ec);
  static int next_number(const std::filesystem::path& folder, std::error_code& ec);
  static bool write(const std::filesystem::path& path, const CreativeMapData& data);
  static std::u32string_view read(const std::filesystem::path& path, CreativeMapData& data);
  static bool write_thumbnail(const std::filesystem::path& path, int width, int height,
                              const unsigned char* rgba);
  static bool read_thumbnail(const std::filesystem::path& path, CreativeThumbnail& thumbnail);
};
