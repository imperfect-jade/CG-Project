#pragma once

#include "session.hpp"

// A move (steps == 0) starts at the closest connection. Rotation cycles the
// distinct choices at this cell. Both cases leave tile.edges ready for scoring.
void orient_river(Tile& tile, const std::vector<PlacedTile>& board, HexCoord coord, int steps);

struct RiverBend {
  int start;
  int span; // clockwise edge steps along the shorter bank, 1..3
  int end() const { return (start + span) % 6; }
};

RiverBend river_bend(const Tile& tile);
