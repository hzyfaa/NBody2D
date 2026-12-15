#include "FixedStepScheduler.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ratio>

namespace
{
using namespace std::chrono_literals;
using std::chrono::nanoseconds;

struct ManualClock
{
  using time_point = std::chrono::time_point<ManualClock, nanoseconds>;
  static inline time_point current{};
  static time_point now() { return current; }
};

using Scheduler = FixedStepScheduler<ManualClock>;

bool checkFrame(Scheduler &scheduler, const char *name, nanoseconds elapsed,
                int expected, nanoseconds cost = 0ns)
{
  ManualClock::current += elapsed;
  int steps = 0;
  const auto update = [&]
  {
    ++steps;
    ManualClock::current += cost;
  };
  scheduler.advance(update);
  if (steps == expected)
    return true;
  std::fprintf(stderr, "%s: expected %d updates, got %d\n", name, expected,
               steps);
  return false;
}

template <int fps> bool checkRate()
{
  using Frame = std::chrono::duration<int, std::ratio<1, fps>>;
  Scheduler scheduler;
  const auto start = ManualClock::now();
  int steps = 0;
  for (int frame = 1; frame <= 10 * fps; ++frame)
  {
    // Sample at the first representable instant on or after each deadline.
    ManualClock::current = start + std::chrono::ceil<nanoseconds>(Frame(frame));
    scheduler.advance([&] { ++steps; });
    const int expected = frame * 60 / fps;
    if (steps != expected)
    {
      std::fprintf(stderr, "%d FPS, frame %d: expected %d updates, got %d\n",
                   fps, frame, expected, steps);
      return false;
    }
  }
  return true;
}
} // namespace

int main()
{
  Scheduler scheduler;
  bool passed = checkFrame(scheduler, "startup", 0ns, 0);
  passed &= checkFrame(scheduler, "below one tick", 16'666'666ns, 0);
  passed &= checkFrame(scheduler, "cross one tick", 1ns, 1);
  passed &= checkFrame(scheduler, "exactly three ticks total", 33'333'333ns, 2);

  passed &= checkFrame(scheduler, "partial tick", 10ms, 0);
  passed &= checkFrame(scheduler, "long stall", 24h, 2);
  passed &= checkFrame(scheduler, "no backlog", 0ns, 0);
  passed &= checkFrame(scheduler, "retained fraction", 7ms, 1);

  Scheduler fast;
  passed &= checkFrame(fast, "within budget", 50ms, 2, 8'333'333ns);
  passed &= checkFrame(fast, "time spent updating", 1ns, 1);
  Scheduler slow;
  passed &= checkFrame(slow, "over budget", 50ms, 1, 8'333'334ns);
  passed &= checkFrame(slow, "no deferred step", 0ns, 0);

  Scheduler overloaded;
  passed &= checkFrame(overloaded, "first slow frame", 50ms, 1, 50ms);
  passed &= checkFrame(overloaded, "still overloaded", 0ns, 1, 50ms);
  passed &= checkFrame(overloaded, "recovery", 0ns, 2);
  passed &= checkFrame(overloaded, "caught up", 0ns, 0);

  Scheduler jitter;
  passed &= checkFrame(jitter, "early frame", 33ms, 1);
  passed &= checkFrame(jitter, "second early frame", 33ms, 2);
  passed &= checkFrame(jitter, "three ticks due", 34ms, 2);
  passed &= checkFrame(jitter, "excess tick dropped", 0ns, 0);

  passed &= checkRate<30>();
  passed &= checkRate<60>();
  passed &= checkRate<144>();
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
