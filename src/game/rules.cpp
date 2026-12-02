#include "rules.hpp"

#include <queue>

namespace {
constexpr std::array<HexCoord, 6> neighbors{{{0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}, {1, 0}}};

HexCoord add(HexCoord a, HexCoord b) { return {a.q + b.q, a.r + b.r}; }
HexCoord scale(HexCoord a, int value) { return {a.q * value, a.r * value}; }

int find(const std::vector<PlacedTile>& board, HexCoord coord) {
  for (int i = 0; i < static_cast<int>(board.size()); ++i)
    if (board[i].coord == coord) return i;
  return -1;
}

char edge(const Tile& tile, int direction) {
  return tile.edges[(direction + tile.rotation) % 6];
}

bool linked(const PlacedTile& first, const PlacedTile& second, int direction, char terrain) {
  return edge(first.tile, direction) == terrain &&
         edge(second.tile, (direction + 3) % 6) == terrain;
}

QuestProgress connection_progress(const std::vector<PlacedTile>& board,
                                  std::size_t anchor, char terrain) {
  std::vector<bool> visited(board.size());
  std::queue<int> frontier;
  frontier.push(static_cast<int>(anchor));
  visited[anchor] = true;
  int count = 0;
  while (!frontier.empty()) {
    const int index = frontier.front();
    frontier.pop();
    ++count;
    for (int direction = 0; direction < 6; ++direction) {
      const int next = find(board, add(board[index].coord, neighbors[direction]));
      if (next >= 0 && !visited[next] && linked(board[index], board[next], direction, terrain)) {
        visited[next] = true;
        frontier.push(next);
      }
    }
  }
  return {count, 4, count >= 4};
}

QuestProgress layout_progress(const std::vector<PlacedTile>& board,
                              std::size_t anchor, char terrain, LayoutShape shape) {
  int progress = 1;
  for (int direction = 0; direction < 6; ++direction) {
    const int adjacent = find(board, add(board[anchor].coord, neighbors[direction]));
    if (adjacent >= 0 && linked(board[anchor], board[adjacent], direction, terrain))
      progress = 2;
  }
  if (shape == LayoutShape::Line) {
    for (int axis = 0; axis < 3; ++axis)
      for (int start = -2; start <= 0; ++start) {
        const int a = find(board, add(board[anchor].coord, scale(neighbors[axis], start)));
        const int b = find(board, add(board[anchor].coord, scale(neighbors[axis], start + 1)));
        const int c = find(board, add(board[anchor].coord, scale(neighbors[axis], start + 2)));
        if (a >= 0 && b >= 0 && c >= 0 &&
            linked(board[a], board[b], axis, terrain) &&
            linked(board[b], board[c], axis, terrain)) return {3, 3, true};
      }
  } else {
    for (int direction = 0; direction < 6; ++direction) {
      const int a = find(board, add(board[anchor].coord, neighbors[direction]));
      const int b = find(board, add(board[anchor].coord, neighbors[(direction + 1) % 6]));
      if (a >= 0 && b >= 0 &&
          linked(board[anchor], board[a], direction, terrain) &&
          linked(board[anchor], board[b], (direction + 1) % 6, terrain) &&
          linked(board[a], board[b], (direction + 2) % 6, terrain)) return {3, 3, true};
    }
  }
  return {progress, 3, false};
}

QuestProgress ring_progress(const std::vector<PlacedTile>& board,
                            std::size_t anchor, char terrain) {
  for (char sector : board[anchor].tile.edges)
    if (sector != terrain) return {0, 6, false};
  int valid = 0;
  for (int i = 0; i < 6; ++i) {
    const int index = find(board, add(board[anchor].coord, neighbors[i]));
    if (index < 0) continue;
    bool local = true;
    for (int direction = 0; direction < 6; ++direction) {
      const bool inner = direction == (i + 3) % 6;
      const bool ring_side = direction == (i + 2) % 6 || direction == (i + 4) % 6;
      const bool target = edge(board[index].tile, direction) == terrain;
      if (target != (inner || ring_side)) { local = false; break; }
    }
    if (local) ++valid;
  }
  return {valid, 6, valid == 6};
}
}

PlacementScore score_placement(const std::vector<PlacedTile>& board, HexCoord coord, const Tile& tile) {
  PlacementScore result;
  for (int direction = 0; direction < 6; ++direction) {
    const int adjacent = find(board, add(coord, neighbors[direction]));
    if (adjacent < 0) continue;
    ++result.contacts;
    const bool match = edge(tile, direction) ==
        edge(board[adjacent].tile, (direction + 3) % 6);
    result.edges[direction] = match ? 1 : -1;
    if (match) ++result.matches;
  }
  result.edge_points = result.matches * points_per_matching_edge;
  result.compact_points = result.contacts >= 3 && result.matches == result.contacts
      ? compact_bonus_points : 0;
  return result;
}

QuestProgress quest_progress(const std::vector<PlacedTile>& board, std::size_t anchor_index) {
  const Quest& quest = *board[anchor_index].tile.quest;
  switch (quest.kind) {
    case QuestKind::Connection: return connection_progress(board, anchor_index, quest.terrain);
    case QuestKind::Layout: return layout_progress(board, anchor_index, quest.terrain, quest.shape);
    case QuestKind::Ring: return ring_progress(board, anchor_index, quest.terrain);
  }
  return {};
}

QuestReward resolve_quests(std::vector<PlacedTile>& board) {
  QuestReward reward;
  for (std::size_t i = 0; i < board.size(); ++i) {
    Quest* quest = board[i].tile.quest ? &*board[i].tile.quest : nullptr;
    if (!quest || quest->completed || !quest_progress(board, i).complete) continue;
    quest->completed = true;
    ++reward.completed;
    const bool ring = quest->kind == QuestKind::Ring;
    reward.points += ring ? ring_quest_points : regular_quest_points;
    reward.tiles += ring ? ring_quest_tiles : regular_quest_tiles;
  }
  return reward;
}
