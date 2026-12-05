#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

struct SurfaceMaterial {
  std::filesystem::path texture;
  std::array<float, 3> diffuse{};
  float specular = 0;
};

struct ArtPack {
  std::string id, name, error;
  std::array<SurfaceMaterial, 4> terrain; // G F W V
};

ArtPack read_art_pack(const std::filesystem::path& directory);
std::vector<ArtPack> discover_art_packs(const std::filesystem::path& directory);
