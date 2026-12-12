#pragma once
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct SurfaceMaterial {
  std::filesystem::path texture;
  std::array<float, 3> diffuse{};
  float specular = 0;
};

struct ArtPack {
  std::string id, name, error;
  std::filesystem::path directory, board_background, bank_texture;
  std::map<std::string, std::filesystem::path> models;
  std::array<SurfaceMaterial, 4> terrain; // G F W V
};

ArtPack read_art_pack(const std::filesystem::path& directory);
std::vector<ArtPack> discover_art_packs(const std::filesystem::path& directory);

std::filesystem::path pack_file(const std::filesystem::path& root, const std::filesystem::path& base,
                                const std::string& name, const char* extension);
