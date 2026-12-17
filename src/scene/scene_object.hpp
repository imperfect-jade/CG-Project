#pragma once
#include "game/session.hpp"
#include "scene/decoration.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class ObjectKind { Decoration, Primitive, Model };
enum class PrimitiveKind { Cube, Sphere, Cylinder, Cone, HexPrism, Frustum };

struct SceneObject {
  int id = 0;
  ObjectKind kind = ObjectKind::Decoration;
  std::string resource; // Model slot or primitive identity.
  PrimitiveKind primitive = PrimitiveKind::Cube;
  std::array<float, 3> position{0, 0, 0}; // Local to bound tile, otherwise world.
  float rotation = 0;                    // Vertical yaw in radians.
  float scale = 1;
  std::array<float, 3> color{1, 1, 1};
  float specular = 0;
  std::string texture; // Empty for untextured, or G/F/W/V terrain surface.
  std::optional<HexCoord> tile;
  bool user_added = false;
  bool edited = false;
};

struct ObjectTransform {
  std::array<float, 3> position{};
  float rotation = 0;
  float scale = 1;
};

constexpr float hex_world_spacing = 1.7320508f;
constexpr float object_yaw_step = 1.04719755f; // 60 degrees, matching tile turns.
inline constexpr std::array<std::string_view, 5> object_texture_slots{"", "G", "F", "W", "V"};

std::array<float, 2> rotate_ground(float x, float z, float radians);
std::array<float, 3> tile_center(HexCoord coord);
ObjectTransform object_transform(const SceneObject& object, const std::vector<PlacedTile>& board);
void unbind_object(SceneObject& object, const std::vector<PlacedTile>& board);
void bind_object(SceneObject& object, HexCoord coord, const std::vector<PlacedTile>& board);
std::vector<SceneObject> default_scene_objects(const Tile& tile, HexCoord coord,
                                               const DecorationLayout& layout, bool fixed_parts = false);
