#pragma once

#include "session.hpp"

#include <array>
#include <cstddef>
#include <vector>

constexpr int points_per_matching_edge = 10;
constexpr int compact_bonus_points = 20;
constexpr int initial_tile_stock = 20;
constexpr int max_active_quests = 2;

struct PlacementScore {
  std::array<int, 6> edges{}; // 0 no contact, 1 match, -1 mismatch
  std::array<bool, 6> lake_mouths{}; // matching water, one river and one lake
  int contacts = 0;
  int matches = 0;
  int edge_points = 0;
  int compact_points = 0;
  int total() const { return edge_points + compact_points; }
};

struct QuestProgress {
  int size = 0;
  int remaining = 0;
  int open_edges = 0;
  bool complete = false;
  bool failed = false;
};

struct QuestOutcome {
  std::size_t tile_index = 0;
  QuestStatus status = QuestStatus::Active;
  bool close_flag = false;
  bool merged_flag = false;
  bool new_completion = false;
  int points = 0;
  int tiles = 0;
  int remaining = 0;
  int open_edges = 0;
};

struct TurnForecast {
  PlacementScore placement;
  int growth_points = 0;
  int milestone_tiles = 0;
  int task_points = 0;
  int task_tiles = 0;
  int converted_points = 0;
  bool milestone=false;
  int completed_quests = 0;
  int completed_flags = 0;
  std::vector<QuestOutcome> quests;
  int total_points() const { return converted_points + placement.total() + growth_points + task_points; }
};

struct RegionInfo {
  char terrain = 'F';
  int size = 0;
  int open_edges = 0;
  int rivers = 0;
};

struct RegionMap {
  std::vector<RegionInfo> regions;
  std::vector<std::array<int, 3>> tile_regions;
  int region_for(std::size_t tile_index, char terrain) const;
  int max_size(char terrain) const;
};

RegionMap analyze_regions(const std::vector<PlacedTile>& board);
int region_growth_points(int size);
int milestone_tiles(int previous_max, int new_size);
int completion_tiles(int completed_count);

PlacementScore score_placement(const std::vector<PlacedTile>& board, HexCoord coord, const Tile& tile);
QuestProgress quest_progress(const std::vector<PlacedTile>& board, const RegionMap& regions,
                            std::size_t anchor_index);
TurnForecast evaluate_turn(const std::vector<PlacedTile>& board, HexCoord coord, const Tile& tile,
                           const std::array<int, 3>& historical_max, int completed_count);
