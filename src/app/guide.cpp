#include "guide.hpp"
#include <fstream>

Tutorial::Tutorial(const std::filesystem::path& file):path_(file) {
  std::ifstream(path_) >> seen_;
}

void Tutorial::remember(int flags) {
  seen_|=flags;
  std::ofstream(path_) << seen_ << '\n';
}

void Tutorial::begin(bool creative,bool fresh) {
  creative_=creative;
  step_=fresh && !(seen_ & (creative?CreativeDone:NormalDone)) ? Pan : None;
  time_=0;
}

void Tutorial::advance(Step action) {
  if (step_!=action) return;
  switch (action) {
    case Pan: step_=Move; break;
    case Move: step_=creative_?Slot:Rotate; break;
    case Slot: step_=Library; break;
    case Library: step_=Rotate; break;
    case Rotate: step_=Place; break;
    case Tools: step_=Summary; time_=8; remember(CreativeDone); break;
    default: break;
  }
}

void Tutorial::placed() {
  if (step_<Pan || step_>Place) return;
  if (creative_) step_=Tools;
  else {
    step_=Summary;
    time_=7;
    remember(NormalDone);
  }
}

void Tutorial::tick(float seconds,bool task,bool river) {
  if (time_>0) {
    time_-=seconds;
    if (time_<=0) step_=None;
  }
  if (creative_ || (step_!=None && step_!=Summary) || !(seen_&NormalDone)) return;
  if (task && !(seen_&TaskSeen)) {
    step_=Task;
    remember(TaskSeen);
  } else if (river && !(seen_&RiverSeen)) {
    step_=River;
    remember(RiverSeen);
  } else return;
  time_=7;
}

void Tutorial::skip() {
  remember(creative_?CreativeDone:NormalDone|TaskSeen|RiverSeen);
  step_=None;
  time_=0;
}
