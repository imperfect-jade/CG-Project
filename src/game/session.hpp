#pragma once

#include "hex_grid.hpp"
#include "landmarks.hpp"
#include <deque>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

constexpr int normal_rules_version = 6;

enum class QuestKind { Minimum, Exact };
enum class QuestStatus { Active, Completed, Failed };

struct Quest {
  QuestKind kind = QuestKind::Minimum;
  char terrain = 'F';
  int target = 4;
  QuestStatus status = QuestStatus::Active;
  bool flag = false;
};

struct Tile {
  std::array<char, 6> edges{};
  int template_index = 0;
  int rotation = 0;
  std::optional<Quest> quest;

  char edge(int direction) const { return edges[(direction + rotation) % 6]; }
  bool is_river() const { return tile_definition(template_index).river; }
  const char* landmark_id() const {
    return template_index < base_template_count ? "" : landmarks[template_index-base_template_count].id;
  }
};

struct PlacedTile {
  HexCoord coord;
  Tile tile;
};

struct TurnAward {
  int edge_points = 0;
  int compact_points = 0;
  int task_points = 0;
  int bonus_tiles = 0;
  int growth_points = 0;
  int milestone_tiles = 0;
  int converted_points=0;
  bool milestone=false;
  bool is_major_reward() const { return converted_points>0 || compact_points > 0 || milestone_tiles > 0 || task_points > 0; }
  int total_points() const { return converted_points + edge_points + compact_points + growth_points + task_points; }
};

struct TurnForecast;
struct DeckSnapshot;
constexpr int challenge_minimum=30;

class GameSession {
 public:
  bool challenge(int world, const DeckSnapshot& deck, std::uint32_t seed);
  int world() const { return world_; }
  int perfects() const { return achievements_.perfects; }
  DeckSnapshot deck(bool unopened=false) const;
  void new_game(std::uint32_t seed, PlayerProfile profile = {});
  const PlayerProfile& profile() const { return achievements_.profile; }
  const PlayerProfile& opening_profile() const { return opening_; }
  const std::vector<Landmark>& discoveries() const { return achievements_.discoveries; }
  std::uint32_t seed() const { return seed_; }
  int draw_count() const { return draw_count_; }
  int stock() const { return stock_; }
  int remaining() const { return remaining_; }
  int score() const { return score_; }
  int completed_quests() const { return completed_quests_; }
  int completed_flags() const { return completed_flags_; }
  int completed_total() const { return completed_quests_ + completed_flags_; }
  const TurnAward& last_award() const { return last_award_; }
  bool highlight_tasks() const { return highlight_tasks_; }
  const std::vector<PlacedTile>& board() const { return board_; }
  const std::optional<Tile>& current() const { return current_; }
  const Tile* next() const {
    if (!rewards_.empty()) return &rewards_.front();
    return next_ ? &*next_ : nullptr;
  }
  HexCoord cursor() const { return cursor_; }

  void move_cursor(int direction);
  void rotate(int steps);
  void toggle_task_highlight() { highlight_tasks_ = !highlight_tasks_; }
  bool can_place() const;
  bool place();
  TurnForecast forecast() const;

 private:
  friend struct NormalSave;
  std::uint64_t next_random();
  int roll(int bound);
  int weighted_template(std::string_view required = {});
  int active_quest_count() const;
  int shared_reserve_template();
  Tile draw_tile();
  bool can_place_at(HexCoord coord) const;

  Tile draw_fixed();
  int world_=0;
  std::vector<int> order_; // Center first, then all draws.
  PlayerProfile opening_;
  Achievements achievements_;
  std::deque<Tile> rewards_; // Ahead of the untouched normal preview.
  std::uint32_t seed_ = 0;
  std::uint64_t rng_state_ = 0;
  int draw_count_ = 0;
  int stock_ = 0;
  int remaining_ = 0;
  int score_ = 0;
  TurnAward last_award_{};
  bool highlight_tasks_ = false;
  int reserved_count_ = 0;
  int next_quest_draw_ = 5;
  int completed_quests_ = 0;
  int completed_flags_ = 0;
  std::array<int, 3> historical_max_{};
  std::vector<PlacedTile> board_;
  std::optional<Tile> current_;
  std::optional<Tile> next_;
  HexCoord cursor_{};
};
