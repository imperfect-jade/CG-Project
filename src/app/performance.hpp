#pragma once
#include <array>
#include <deque>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

struct FrameStats {
  enum Group { Interface, Terrain, Props, Objects, Overlay, Groups };
  struct Counts { unsigned calls=0, triangles=0; };
  std::array<Counts, Groups> draws{};
  std::array<unsigned,4> lod_tiles{};
  Group group=Interface;
  void draw(unsigned vertices) {
    ++draws[group].calls;
    draws[group].triangles+=vertices/3;
  }
  unsigned uploads=0, rebuilds=0;
  double rebuild_ms=0, update_ms=0, render_ms=0, capture_ms=0, swap_ms=0, log_ms=0;
  int tiles=0, objects=0, width=0, height=0;
  float distance=0;
  std::string scene, pack, actions;
};

class Performance {
 public:
  void start(const std::filesystem::path& directory);
  void stop();
  void record(const FrameStats&, double ms);
  bool active=false, failed=false;
  std::array<std::string,3> lines{};
 private:
  struct Sample { double ms; unsigned calls, triangles; };
  std::deque<Sample> window;
  std::vector<double> times;
  std::ofstream file;
  std::string buffer, scene;
  double elapsed=0, span=0, refresh=0, memory_at=0, rss=-1, interval=0;
  unsigned frames=0;
  void summary();
  void flush();
};
