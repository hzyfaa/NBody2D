#ifndef FIXED_STEP_SCHEDULER_H
#define FIXED_STEP_SCHEDULER_H

#include <chrono>

template <typename Clock = std::chrono::steady_clock> class FixedStepScheduler
{
  static constexpr int steps_per_second = 60;
  typename Clock::time_point previous = Clock::now();
  std::chrono::nanoseconds remainder{};
  bool paused = false;
  unsigned pending_steps = 0;

public:
  bool isPaused() const { return paused; }

  void togglePause()
  {
    paused = !paused;
    if (!paused)
    {
      // Resume with a full tick to wait, even if no frames ran while paused.
      previous = Clock::now();
      remainder = {};
      pending_steps = 0;
    }
  }

  void requestStep()
  {
    if (paused)
      ++pending_steps;
  }

  template <typename Update> void advance(Update update)
  {
    if (paused)
    {
      if (pending_steps > 0)
      {
        --pending_steps;
        update();
      }
      return;
    }

    using namespace std::chrono_literals;
    const auto start = Clock::now();
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(start - previous);
    previous = start;

    // Scale the fraction of a second to avoid rounding 1/60 to whole ns.
    const auto scaled = remainder + (elapsed % 1s) * steps_per_second;
    const auto due = (elapsed / 1s) * steps_per_second + scaled / 1s;
    remainder = scaled % 1s;
    if (due == 0)
      return;

    update();
    // Allow one extra step if two similar updates would fit in one tick.
    // Discard any other whole steps so stalls cannot build up a backlog.
    constexpr auto half_step =
        std::chrono::nanoseconds(1s) / (2 * steps_per_second);
    if (due >= 2 && Clock::now() - start <= half_step)
      update();
  }
};

#endif
