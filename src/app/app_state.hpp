#pragma once

enum class Screen { Menu, Normal, Creative, Quit };
enum class Action { Up, Down, Confirm, Back };

struct AppState {
  Screen screen = Screen::Menu;
  int selection = 0;
  void apply(Action action);
};
