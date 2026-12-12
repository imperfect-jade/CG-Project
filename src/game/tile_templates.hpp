#pragma once

#include <array>

struct TileTemplate {
  std::array<char, 6> edges;
  int weight;
  bool river = false;
};

inline constexpr std::array<TileTemplate, 21> tile_templates{{
    {{'G', 'G', 'G', 'G', 'G', 'G'}, 10},
    {{'F', 'F', 'F', 'F', 'F', 'F'}, 6},
    {{'W', 'W', 'W', 'W', 'W', 'W'}, 6},
    {{'V', 'V', 'V', 'V', 'V', 'V'}, 6},
    {{'G', 'G', 'G', 'F', 'F', 'F'}, 12},
    {{'G', 'G', 'G', 'W', 'W', 'W'}, 12},
    {{'G', 'G', 'G', 'V', 'V', 'V'}, 12},
    {{'F', 'F', 'F', 'W', 'W', 'W'}, 8},
    {{'F', 'F', 'F', 'V', 'V', 'V'}, 8},
    {{'W', 'W', 'W', 'V', 'V', 'V'}, 8},
    {{'G', 'G', 'F', 'F', 'V', 'V'}, 6},
    {{'G', 'G', 'W', 'W', 'V', 'V'}, 6},
    {{'W', 'W', 'G', 'G', 'G', 'G'}, 7},
    {{'W', 'W', 'W', 'W', 'G', 'G'}, 6},
    {{'F', 'F', 'G', 'G', 'G', 'G'}, 7},
    {{'V', 'G', 'G', 'G', 'G', 'G'}, 4},
    {{'F', 'F', 'F', 'V', 'V', 'G'}, 5},
    {{'W', 'W', 'W', 'V', 'V', 'F'}, 4},
    {{'G', 'G', 'W', 'G', 'G', 'W'}, 5, true}, // straight
    {{'G', 'G', 'W', 'G', 'W', 'G'}, 5, true}, // gentle bend
    {{'G', 'G', 'W', 'W', 'G', 'G'}, 5, true}, // tight bend
}};
