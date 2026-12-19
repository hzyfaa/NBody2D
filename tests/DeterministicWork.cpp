#include "ParallelExecutor.h"
#include "Scenarios.h"
#include "Simulation.h"
#include "WorkPartition.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <random>
#include <vector>

namespace
{
void check(bool passed, const char *message)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

void checkBodies(const std::vector<Body> &actual,
                 const std::vector<Body> &expected)
{
  check(actual.size() == expected.size(), "Body count changed");
  for (std::size_t i = 0; i < actual.size(); ++i)
  {
    // Include signed zeros and the acceleration stored before the drift.
    using Fields = std::array<float, 10>;
    const auto a = std::bit_cast<Fields>(actual[i]);
    const auto b = std::bit_cast<Fields>(expected[i]);
    for (std::size_t j = 0; j < a.size(); ++j)
    {
      if (!std::isfinite(a[j]) || std::bit_cast<std::uint32_t>(a[j]) !=
                                      std::bit_cast<std::uint32_t>(b[j]))
      {
        std::fprintf(stderr, "Body %zu field %zu expected %a, got %a\n", i, j,
                     b[j], a[j]);
        std::exit(EXIT_FAILURE);
      }
    }
  }
}

class ShuffledExecutor final : public WorkExecutor
{
  std::size_t workers;
  mutable std::mt19937 rng{42};

public:
  mutable std::vector<std::size_t> batches, groups;
  std::function<void(WorkRange)> after;

  explicit ShuffledExecutor(std::size_t t_workers) : workers(t_workers) {}

  void run(std::size_t items, const Task &task) const override
  {
    batches.push_back(items);
    shuffle(items, task);
  }

  void runGroups(std::size_t items, const Task &task) const override
  {
    groups.push_back(items);
    shuffle(items, task);
  }

private:
  void shuffle(std::size_t items, const Task &task) const
  {
    const WorkPartition partition(items, workers);
    std::vector<std::size_t> order(partition.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::shuffle(order.begin(), order.end(), rng);
    if (std::ranges::is_sorted(order))
      std::ranges::reverse(order);
    for (const auto id : order)
    {
      task(partition[id]);
      if (after)
        after(partition[id]);
    }
  }
};

void checkGravity(std::vector<Body> bodies, std::size_t workers)
{
  Quadtree tree(0.25f, 0.1f * 0.1f);
  tree.clear(Quad::newContaining(bodies));
  for (Body &body : bodies)
  {
    tree.insert(body.position, body.mass);
    body.acceleration = {123, -456};
  }
  tree.propagate();

  auto expected = bodies;
  auto parallel = bodies;
  ShuffledExecutor executor(workers);
  executor.after = [&](WorkRange range)
  {
    for (std::size_t i = range.first; i < range.first + range.count; ++i)
      expected[i].acceleration = tree.acceleration(expected[i].position);
    checkBodies(bodies, expected);
  };
  tree.updateAccelerations(bodies, executor);
  check(executor.batches == std::vector{bodies.size()}, "Missing gravity work");
  checkBodies(bodies, expected);
  tree.updateAccelerations(parallel, ParallelExecutor(workers, 0));
  checkBodies(parallel, expected);
}

void checkClusters(std::size_t workers)
{
  // Interleave a capped solve, an isolated impact and a coincident pair.
  Simulation sim{
      .bodies = {Body(1e6f, 1, {-2.25f, 0}, {1, 0}), Body({10, 0}, {1, -0.0f}),
                 Body({20, 0}, {}), Body({0.75f, 0}, {}), Body({30, 0}, {}),
                 Body({11.5f, 0}, {-1, 0}), Body({-0.75f, 0}, {}),
                 Body(1e6f, 1, {2.25f, 0}, {-1, 0}), Body({20, 0}, {})}};
  constexpr std::array<std::size_t, 9> owner{0, 1, 2, 0, 3, 1, 0, 0, 2};
  sim.attract();
  auto expected = sim.bodies;
  auto reference = sim;
  reference.handleCollisions();
  const ParallelExecutor pool(workers);
  for (int repeat = 0; repeat < 2; ++repeat)
  {
    auto parallel = sim;
    parallel.handleCollisions(pool);
    checkBodies(parallel.bodies, reference.bodies);
    check(parallel.acceleration_body_count == 0,
          "Parallel correction left stale gravity");
  }
  check(reference.bodies[1].velocity.x < 0 &&
            reference.bodies[5].velocity.x > 0,
        "Independent pair lost its rebound");

  ShuffledExecutor executor(workers);
  executor.after = [&](WorkRange range)
  {
    for (std::size_t i = 0; i < owner.size(); ++i)
      if (range.first <= owner[i] && owner[i] < range.first + range.count)
        expected[i] = reference.bodies[i];
    checkBodies(sim.bodies, expected);
    check(sim.acceleration_body_count == owner.size(),
          "Cache changed mid-solve");
  };
  sim.handleCollisions(executor);
  check(executor.groups == std::vector<std::size_t>{3},
        "Expected three clusters");
  checkBodies(sim.bodies, reference.bodies);
  check(sim.acceleration_body_count == 0, "Moved source left stale gravity");
}

void checkDenseCluster(std::size_t workers)
{
  // The middle component has 4,753 contacts split across uneven blocks.
  Simulation sim{{Body({-10, 0}, {1, 0}), Body({-9, 0}, {-1, 0})}};
  for (int i = 0; i < 98; ++i)
  {
    const float x = (2 * i - 97) / 128.0f;
    sim.bodies.emplace_back(Vec2{x, 0}, Vec2{-x, -0.0f});
  }
  for (float x : {10.0f, 20.0f})
  {
    sim.bodies.emplace_back(Vec2{x, 0}, Vec2{1, 0});
    sim.bodies.emplace_back(Vec2{x + 1, 0}, Vec2{-1, 0});
  }
  sim.attract();
  auto impact = sim;
  impact.handleCollisions();
  check(impact.bodies[2].velocity.x < 0, "Dense cluster lost its rebound");
  auto reference = sim;
  reference.update();

  ShuffledExecutor shuffled(workers);
  auto reordered = sim;
  reordered.update(shuffled);
  checkBodies(reordered.bodies, reference.bodies);
  const auto &groups = shuffled.groups;
  check(groups.size() > 3 && groups.front() == 1 && groups.back() == 2 &&
            std::all_of(groups.begin() + 1, groups.end() - 1,
                        [](auto count) { return count == 9; }),
        "Expected independent batches around the dense sweeps");
  check(shuffled.batches == std::vector{sim.bodies.size(), sim.bodies.size()},
        "Position corrections require both gravity passes");

  const ParallelExecutor pool(workers);
  for (int repeat = 0; repeat < 2; ++repeat)
  {
    auto parallel = sim;
    parallel.handleCollisions(pool);
    checkBodies(parallel.bodies, impact.bodies);
    parallel = sim;
    parallel.update(pool);
    checkBodies(parallel.bodies, reference.bodies);
  }
}

void checkReplacement(std::size_t workers)
{
  Simulation original{{Body({-4, 0}, {}), Body({4, 0}, {})}};
  original.attract();
  Simulation changed = original;
  changed.bodies = {Body({0, -5}, {}), Body({0, 5}, {})};
  Simulation reference{changed.bodies};
  reference.update();

  ShuffledExecutor shuffled(workers);
  Simulation parallel = changed;
  changed.update(shuffled);
  check(shuffled.batches == std::vector<std::size_t>{2, 2},
        "Replacement needs gravity before drift");
  checkBodies(changed.bodies, reference.bodies);
  parallel.update(ParallelExecutor(workers, 0));
  checkBodies(parallel.bodies, reference.bodies);

  // Velocity alone does not change gravity. A copy owns its own cache.
  original.bodies[0].velocity.y = 1;
  Simulation signed_zero = original;
  shuffled.batches.clear();
  original.update(shuffled);
  check(shuffled.batches == std::vector<std::size_t>{2},
        "Unchanged gravity should be reused");

  // The first drift stores the exact acceleration, including signed zeros.
  signed_zero.bodies[0].acceleration.y *= -1;
  signed_zero.update();
  checkBodies(signed_zero.bodies, original.bodies);
}

void checkReplay(const std::vector<Body> &initial)
{
  Simulation reference{initial};
  std::array<std::vector<Body>, 6> steps;
  for (auto &step : steps)
  {
    reference.update();
    step = reference.bodies;
  }

  for (std::size_t workers : {1, 2, 4, 8})
  {
    const SerialExecutor serial(workers);
    const ParallelExecutor pool(workers, 0);
    ShuffledExecutor executor(workers);
    for (int repeat = 0; repeat < 2; ++repeat)
    {
      Simulation ordered{initial};
      Simulation shuffled{initial};
      Simulation parallel{initial};
      for (std::size_t step = 0; step < steps.size(); ++step)
      {
        executor.batches.clear();
        executor.groups.clear();
        ordered.update(serial);
        shuffled.update(executor);
        parallel.update(pool);
        checkBodies(ordered.bodies, steps[step]);
        checkBodies(shuffled.bodies, steps[step]);
        checkBodies(parallel.bodies, steps[step]);
        if (step == 0 && !initial.empty())
        {
          const auto &batches = executor.batches;
          check(batches == std::vector{initial.size(), initial.size()},
                "Expected two gravity passes");
        }
      }
    }
  }
}
} // namespace

int main()
{
  const float lo = std::nextafter(1.0f, 2.0f);
  const float hi = std::nextafter(lo, 2.0f);
  checkBodies(Simulation{}.bodies, Scenarios::spiral(500, 42));
  const auto spiral = Scenarios::spiral(127, 42);
  for (std::size_t workers : {1, 2, 4, 8})
  {
    checkGravity(spiral, workers);
    checkGravity(
        {Body({lo, 0}, {}), Body({hi, 0}, {}), Body({lo, hi - lo}, {})},
        workers);
    checkGravity({Body({0, 0}, {}), Body({0x1p-120f, 0}, {}), Body({1, 0}, {})},
                 workers);
    checkClusters(workers);
    checkDenseCluster(workers);
    checkReplacement(workers);
  }
  checkReplay({});
  checkReplay({Body({1, 0}, {-0.0f, 1})});
  checkReplay(spiral);
  checkReplay(Scenarios::disc(127, 42));
  checkReplay(Scenarios::circularBinary());
  checkReplay(Scenarios::collapsingCloud(127, 42));
  checkReplay(Scenarios::discEncounter(127, 42));
  checkReplay({Body({}, {}), Body({}, {}), Body({}, {})});
}
