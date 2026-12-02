#include "normal_demo.hpp"

void NormalDemo::rotate(int steps) {
  if (!placed) rotation = (rotation + steps + 6) % 6;
}

float NormalDemo::angle_radians() const { return -rotation * 1.04719755f; }

void NormalDemo::place() { placed = true; }

void NormalDemo::toggle_highlight() { highlight = !highlight; }
