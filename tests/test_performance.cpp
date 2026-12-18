#include "app/performance.hpp"
#include <cassert>
#include <algorithm>
#include <chrono>
#include <sstream>

int main() {
  namespace fs=std::filesystem;
  auto dir=fs::temp_directory_path()/("hexhaven-perf-"+std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  Performance p;
  FrameStats f;
  f.scene="normal";
  f.lod_tiles={7,11,13,17};
  f.draw(300);
  f.group=FrameStats::Overlay;
  f.draw(6);
  p.start(dir);
  for (int i=0;i<45;++i) p.record(f,20);
  f.actions="place";
  p.record(f,100);
  assert(p.lines[0]=="FPS 46.0  MS 21.7  MAX 100.0");
  assert(p.lines[2]=="DRAWS 1  TRIS 0.1K");
  p.stop();
  assert(!p.active && !p.failed);
  auto path=fs::directory_iterator(dir)->path();
  std::ifstream file(path);
  std::stringstream csv;
  csv<<file.rdbuf();
  assert(csv.str().find("summary,normal,1000.0,46,1000.0,46.0,20.0,100.0,1,1,")!=std::string::npos);
  assert(csv.str().find(",place,")!=std::string::npos);
  std::istringstream rows(csv.str());
  std::string row;
  int count=0;
  while (std::getline(rows,row)) {
    assert(std::count(row.begin(),row.end(),',')==37);
    ++count;
  }
  assert(count==48);
  assert(csv.str().find(",7,11,13,17,")!=std::string::npos);
  file.close();
  p.start(path);
  assert(p.failed);
  p.record(f,1000);
  assert(p.lines[0].find("FPS 1.0")==0);
  p.stop();
  fs::remove(path);
  fs::remove(dir);
}
