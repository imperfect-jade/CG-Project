#pragma once

#include <algorithm>
#include <array>
#include <cmath>

struct HexCoord {
  int q = 0;
  int r = 0;
  bool operator==(const HexCoord& other) const { return q == other.q && r == other.r; }
};

inline constexpr int board_margin = 2;
inline constexpr std::array<HexCoord,6> hex_neighbors{{{0,1},{-1,1},{-1,0},{0,-1},{1,-1},{1,0}}};

// The third cube coordinate is -q-r. Fractional coordinates use the same hexagon.
template<class T>
bool within_board_margin(T q, T r) {
  return std::max({std::abs(q),std::abs(r),std::abs(q+r)}) <= board_margin;
}
