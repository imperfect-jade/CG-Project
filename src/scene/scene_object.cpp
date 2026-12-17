#include "scene/scene_object.hpp"

#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
const PlacedTile* find_tile(const std::vector<PlacedTile>& board, HexCoord coord) {
  for (const auto& placed : board)
    if (placed.coord == coord) return &placed;
  return nullptr;
}
}

std::array<float, 2> rotate_ground(float x, float z, float radians) {
  const float c = std::cos(radians), s = std::sin(radians);
  return {c * x + s * z, -s * x + c * z};
}

std::array<float, 3> tile_center(HexCoord coord) {
  return {hex_world_spacing * (coord.q + .5f * coord.r), 0.f, 1.5f * coord.r};
}

ObjectTransform object_transform(const SceneObject& object, const std::vector<PlacedTile>& board) {
  ObjectTransform result{object.position, object.rotation, object.scale};
  if (!object.tile) return result;
  const auto* placed = find_tile(board, *object.tile);
  if (!placed) return result;
  const float angle = placed->tile.rotation * kPi / 3.f;
  const auto center = tile_center(placed->coord);
  const auto local = rotate_ground(object.position[0], object.position[2], angle);
  result.position = {center[0] + local[0], center[1] + object.position[1], center[2] + local[1]};
  result.rotation += angle;
  return result;
}

void unbind_object(SceneObject& object, const std::vector<PlacedTile>& board) {
  if (!object.tile) return;
  const auto world = object_transform(object, board);
  object.position = world.position;
  object.rotation = world.rotation;
  object.tile.reset();
  object.edited = true;
}

void bind_object(SceneObject& object, HexCoord coord, const std::vector<PlacedTile>& board) {
  const auto* placed = find_tile(board, coord);
  if (!placed) return;
  const auto world = object_transform(object, board);
  const float angle = placed->tile.rotation * kPi / 3.f;
  const auto center = tile_center(placed->coord);
  const auto local = rotate_ground(world.position[0] - center[0], world.position[2] - center[2], -angle);
  object.position = {local[0], world.position[1] - center[1], local[1]};
  object.rotation = world.rotation - angle;
  object.tile = coord;
  object.edited = true;
}

std::vector<SceneObject> default_scene_objects(const Tile& tile, HexCoord coord,
                                               const DecorationLayout& layout, bool fixed_parts) {
  const auto pose = decoration_pose(tile, tile.landmark_id());
  const auto found = layout.find(pose.key);
  if (found == layout.end()) return {};
  const float delta = static_cast<float>(pose.rotation - tile.rotation) * kPi / 3.f;
  std::vector<SceneObject> result;
  result.reserve(found->second.size());
  for (const auto& instance : found->second) {
    if ((instance.model.rfind("landmark.", 0) == 0) != fixed_parts) continue;
    SceneObject object;
    object.kind = ObjectKind::Decoration;
    object.resource = instance.model;
    const auto local = rotate_ground(instance.x, instance.z, delta);
    object.position = {local[0], .14f + instance.lift, local[1]};
    // Layout yaw uses the opposite sign of the renderer's rotation uniform.
    object.rotation = delta - instance.yaw;
    object.scale = instance.scale;
    object.tile = coord;
    result.push_back(object);
  }
  return result;
}
