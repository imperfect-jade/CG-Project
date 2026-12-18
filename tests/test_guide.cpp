#include "app/guide.hpp"
#include <cassert>
#include <chrono>

int main() {
  using T=Tutorial;
  const auto file=std::filesystem::temp_directory_path()/("hexhaven-guide-"+std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  T normal(file);
  normal.begin(false,false);
  assert(normal.step()==T::None);
  normal.begin(false,true);
  normal.advance(T::Move);
  assert(normal.step()==T::Pan);
  normal.advance(T::Pan);
  normal.advance(T::Move);
  normal.advance(T::Rotate);
  assert(normal.step()==T::Place);
  normal.placed();
  assert(normal.step()==T::Summary);
  normal.tick(1,true,false);
  assert(normal.step()==T::Task);
  normal.tick(8,true,true);
  assert(normal.step()==T::River);
  normal.tick(8,true,true);
  assert(normal.step()==T::None);

  T editor(file);
  editor.begin(false,true);
  editor.tick(1,true,true);
  assert(editor.step()==T::None);
  editor.begin(true,false);
  assert(editor.step()==T::None);
  editor.begin(true,true);
  editor.advance(T::Pan);
  editor.advance(T::Move);
  assert(editor.step()==T::Slot);
  editor.advance(T::Slot);
  editor.advance(T::Library);
  editor.advance(T::Rotate);
  assert(editor.step()==T::Place);
  editor.placed();
  assert(editor.step()==T::Tools);
  editor.advance(T::Tools);
  assert(editor.step()==T::Summary);
  T done(file);
  done.begin(true,true);
  assert(done.step()==T::None);
  std::filesystem::remove(file);

  T skip(file);
  skip.begin(false,true);
  skip.skip();
  T next(file);
  next.begin(false,true);
  next.tick(1,true,true);
  assert(next.step()==T::None);
  next.begin(true,true);
  assert(next.step()==T::Pan);
  std::filesystem::remove(file);
}
