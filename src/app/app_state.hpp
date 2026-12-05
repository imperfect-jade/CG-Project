#pragma once

enum class Screen { Menu, Normal, Creative, Materials, Quit };
enum class Action { Left, Right, Confirm, Back };

struct AppState {
  Screen screen = Screen::Menu;
  int selection = 0;
  void apply(Action action);
};
