#include "river.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace {
using Route = std::array<int, 2>;

int distance(int a, int b) {
  const int delta = std::abs(a - b);
  return std::min(delta, 6 - delta);
}

Route outlets(const Tile& tile) {
  Route result{};
  int count = 0;
  for (int d = 0; d < 6; ++d)
    if (tile.edge(d) == 'W') result[count++] = d;
  return result;
}

// Either end can face upstream. Ties keep the first clockwise pair.
int deviation(Route route, Route preferred) {
  return std::min(distance(route[0], preferred[0]) + distance(route[1], preferred[1]),
                  distance(route[0], preferred[1]) + distance(route[1], preferred[0]));
}

std::vector<Route> pairs(const std::vector<int>& directions) {
  std::vector<Route> result;
  for (std::size_t i = 0; i < directions.size(); ++i)
    for (std::size_t j = i + 1; j < directions.size(); ++j)
      result.push_back({directions[i], directions[j]});
  return result;
}
}

RiverBend river_bend(const Tile& tile) {
  const auto [a, b] = outlets(tile);
  return b - a <= 3 ? RiverBend{a, b - a} : RiverBend{b, a + 6 - b};
}

void orient_river(Tile& tile, const std::vector<PlacedTile>& board, HexCoord coord, int steps) {
  const Route previous = outlets(tile);
  tile.rotation = (tile.rotation + steps + 6) % 6;
  tile.edges = tile_definition(tile.template_index).edges;
  const Route preferred = outlets(tile);
  std::vector<int> rivers, lakes, empty;
  for (int d = 0; d < 6; ++d) {
    const HexCoord neighbor{coord.q + hex_neighbors[d].q, coord.r + hex_neighbors[d].r};
    const auto found = std::find_if(board.begin(), board.end(),
        [&](const PlacedTile& placed) { return placed.coord == neighbor; });
    if (found == board.end()) empty.push_back(d);
    else if (found->tile.edge((d + 3) % 6) == 'W') {
      if (found->tile.is_river()) rivers.push_back(d);
      else lakes.push_back(d);
    }
  }
  if (rivers.empty() && lakes.empty()) return;

  std::vector<Route> routes;
  if (rivers.size() >= 2) {
    routes = pairs(rivers);
  } else if (rivers.size() + lakes.size() == 1) {
    const int fixed = rivers.empty() ? lakes.front() : rivers.front();
    const int span = distance(preferred[0], preferred[1]);
    for (int d = 0; d < 6; ++d)
      if (distance(fixed, d) == span) routes.push_back({fixed, d});
  } else if (!rivers.empty()) {
    for (int lake : lakes) routes.push_back({rivers.front(), lake});
  } else {
    routes = pairs(lakes);
  }

  // Choose the default before adding optional single-lake extensions.
  Route selected = *std::min_element(routes.begin(), routes.end(), [&](Route a, Route b) {
    return deviation(a, preferred) < deviation(b, preferred);
  });
  if (steps && rivers.size() < 2 && lakes.size() >= 2) {
    if (rivers.empty()) {
      for (int lake : lakes)
        for (int open : empty) routes.push_back({lake, open});
    }
    const auto current = std::find_if(routes.begin(), routes.end(), [&](Route route) {
      return route == previous || Route{route[1], route[0]} == previous;
    });
    const int index = static_cast<int>(current - routes.begin());
    const int count = static_cast<int>(routes.size());
    selected = routes[((index - steps) % count + count) % count];
  }
  tile.edges.fill('G');
  for (int d : selected) tile.edges[(d + tile.rotation) % 6] = 'W';
}
