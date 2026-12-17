#pragma once

#include "io/obj_model.hpp"
#include "game/session.hpp"
#include "scene/scene_object.hpp"

#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct ObjScenePart {
  std::string material;
  std::array<float, 3> diffuse{1.f, 1.f, 1.f};
  std::vector<ModelVertex> vertices; // Flat-shaded triangles in world space.
};

std::filesystem::path next_scene_obj_path(const std::filesystem::path& folder);
bool write_scene_obj(const std::filesystem::path& path,
                     const std::vector<ObjScenePart>& parts, std::string& error);
bool read_scene_obj(const std::filesystem::path& path,
                    std::vector<ModelVertex>& vertices, std::string& error);
bool export_creative_obj(const std::filesystem::path& path,
                         const std::vector<PlacedTile>& board,
                         const std::vector<SceneObject>& objects,
                         const std::map<std::string, std::vector<ModelVertex>>& models,
                         std::string& error);
