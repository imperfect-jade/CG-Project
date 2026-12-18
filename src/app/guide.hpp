#pragma once
#include <filesystem>

struct Guidebook {
  static constexpr int chapters=8;
  int page=-1;
  bool open() const { return page>=0; }
  void turn(int by) { page=(page+by+chapters)%chapters; }
};

class Tutorial {
 public:
  enum Step { None, Pan, Move, Slot, Library, Rotate, Place, Tools, Summary, Task, River };
  explicit Tutorial(const std::filesystem::path& file);
  void begin(bool creative,bool fresh);
  void advance(Step action);
  void placed();
  void tick(float seconds,bool task,bool river);
  void skip();
  Step step() const { return step_; }
 private:
  enum Seen { NormalDone=1, CreativeDone=2, TaskSeen=4, RiverSeen=8 };
  std::filesystem::path path_;
  int seen_=0;
  bool creative_=false;
  Step step_=None;
  float time_=0;
  void remember(int flags);
};
