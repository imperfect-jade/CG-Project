#pragma once
#include <array>
#include <filesystem>
#include <vector>

struct ModelVertex {
  std::array<float,3> position, normal, color;
};

// Flat-shaded triangles with per-face MTL diffuse colors.
std::vector<ModelVertex> read_obj_model(const std::filesystem::path& path,
                                        const std::filesystem::path& pack_root);
