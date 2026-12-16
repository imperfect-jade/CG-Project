#pragma once
#include "game/hex_grid.hpp"

enum class Screen { Menu, Normal, Creative, Worlds, Editor, Settings, Music, Controls, Materials, Collection, Quit };
enum class Action { Left, Right, Confirm, Back };

struct AppState {
  Screen screen = Screen::Menu;
  int selection = 0;
  int settings_selection = 0; // Music, materials, controls
  int collection_selection = 0;
  int creative_selection = 0; // New world, My worlds
  HexCoord creative_cursor{};
  bool show_grid = true;
  void move_creative_cursor(int direction);
  int music_row = 0; // Playback, loop mode, then tracks.
  void move_collection(int horizontal, int vertical);
  void apply(Action action);
};
