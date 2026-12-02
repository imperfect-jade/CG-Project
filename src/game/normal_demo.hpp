#pragma once

struct NormalDemo {
  int rotation = 0;
  bool placed = false;
  bool highlight = false;

  void rotate(int steps);
  float angle_radians() const;
  void place();
  void toggle_highlight();
};
