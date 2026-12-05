#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <map>

using DecorationMeshes = std::map<std::array<char,6>, std::vector<TerrainVertex>>;
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults);
