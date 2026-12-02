#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

constexpr int normal_rules_version = 2;

enum class QuestKind { Connection, Layout, Ring };
enum class LayoutShape { Line, Triangle };

struct Quest {
  QuestKind kind = QuestKind::Connection;
  char terrain = 'F';
  LayoutShape shape = LayoutShape::Line;
  bool completed = false;
};

struct HexCoord {
  int q = 0;
  int r = 0;
  bool operator==(const HexCoord& other) const { return q == other.q && r == other.r; }
};

struct Tile {
  std::array<char, 6> edges{};
  int template_index = 0;
  int rotation = 0;
  std::optional<Quest> quest;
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
  int total_points() const { return edge_points + compact_points + task_points; }
};

class GameSession {
 public:
  void new_game(std::uint32_t seed);
  std::uint32_t seed() const { return seed_; }
  int draw_count() const { return draw_count_; }
  int stock() const { return stock_; }
  int remaining() const { return remaining_; }
  int score() const { return score_; }
  const TurnAward& last_award() const { return last_award_; }
  bool highlight_tasks() const { return highlight_tasks_; }
  const std::vector<PlacedTile>& board() const { return board_; }
  const std::optional<Tile>& current() const { return current_; }
  const std::optional<Tile>& next() const { return next_; }
  HexCoord cursor() const { return cursor_; }

  void move_cursor(int direction);
  void rotate(int steps);
  void toggle_task_highlight() { highlight_tasks_ = !highlight_tasks_; }
  bool can_place() const;
  bool place();

 private:
  std::uint64_t next_random();
  int roll(int bound);
  int weighted_template(char required = '\0');
  int active_quest_count() const;
  int shared_reserve_template() const;
  Tile draw_tile();
  bool can_place_at(HexCoord coord) const;

  std::uint32_t seed_ = 0;
  std::uint64_t rng_state_ = 0;
  int draw_count_ = 0;
  int stock_ = 0;
  int remaining_ = 0;
  int score_ = 0;
  TurnAward last_award_{};
  bool highlight_tasks_ = false;
  int reserved_count_ = 0;
  std::vector<PlacedTile> board_;
  std::optional<Tile> current_;
  std::optional<Tile> next_;
  HexCoord cursor_{};
};
