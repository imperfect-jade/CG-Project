#pragma once

#include "session.hpp"

#include <array>
#include <cstddef>
#include <vector>

constexpr int points_per_matching_edge = 10;
constexpr int compact_bonus_points = 20;
constexpr int initial_tile_stock = 20;
constexpr int quest_draw_interval = 5;
constexpr int max_active_quests = 2;
constexpr int regular_quest_reserve = 3;
constexpr int ring_quest_reserve = 6;
constexpr int regular_quest_points = 50;
constexpr int regular_quest_tiles = 3;
constexpr int ring_quest_points = 100;
constexpr int ring_quest_tiles = 5;

struct PlacementScore {
  std::array<int, 6> edges{}; // 0 no contact, 1 match, -1 mismatch
  int contacts = 0;
  int matches = 0;
  int edge_points = 0;
  int compact_points = 0;
  int total() const { return edge_points + compact_points; }
};

struct QuestProgress {
  int current = 0;
  int goal = 0;
  bool complete = false;
};

struct QuestReward {
  int points = 0;
  int tiles = 0;
  int completed = 0;
};

PlacementScore score_placement(const std::vector<PlacedTile>& board, HexCoord coord, const Tile& tile);
QuestProgress quest_progress(const std::vector<PlacedTile>& board, std::size_t anchor_index);
QuestReward resolve_quests(std::vector<PlacedTile>& board);
