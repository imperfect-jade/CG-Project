#pragma once

#include "terrain_mesh.hpp"

void append_river_surface(TerrainMesh& mesh, const Tile& tile, const PlacementScore& contacts,
                          float radius, float top);
void append_lake_mouth(TerrainMesh& mesh, int edge, float radius, float top);
