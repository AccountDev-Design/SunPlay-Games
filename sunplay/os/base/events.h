#pragma once
// Avisos entre servicios. Cualquiera los deja; los reparte el hilo de la interfaz en System::tick().
#include <deque>
#include "os/base/text.h"
#include "os/base/thread.h"
namespace sp {
enum class Ev : uint8_t {
  DriveIn, DriveOut, DriveBad,        // a: ranura (DriveBad: texto)
  LibraryChanged, PackagesChanged,
  JobDone, JobFailed,                 // texto
  Input, NetChanged, StoreChanged, UpdateFound,
  GameEnded, GameFrozen, QuickMenu,
  Note,                               // texto para el usuario; a: 0 informa, 1 bien, 2 aviso, 3 error
  NeedHubMode
};
struct Event {
  Ev type;
  int a = 0;
  std::string text;
};
class Events {
 public:
  void post(Ev t, int a = 0, std::string text = {}) {
    Lock l(m_);
    if (q_.size() < 200) q_.push_back({t, a, std::move(text)});
  }
  bool take(Event& e) {
    Lock l(m_);
    if (q_.empty()) return false;
    e = std::move(q_.front());
    q_.pop_front();
    return true;
  }

 private:
  Mutex m_;
  std::deque<Event> q_;
};
}  // namespace sp
