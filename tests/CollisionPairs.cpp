#include "CollisionPairs.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <utility>
#include <vector>

namespace
{
using Pair = std::pair<std::size_t, std::size_t>;

std::size_t check(const char *name, const std::vector<Body> &bodies)
{
  std::vector<Pair> expected, actual, candidates;
  const auto overlaps = [&](std::size_t i, std::size_t j)
  {
    const Vec2 delta = bodies[j].position - bodies[i].position;
    return bodies[i].radius + bodies[j].radius - delta.magnitude() > 0.0f;
  };
  const auto reference = [&](std::size_t i, std::size_t j)
  {
    if (overlaps(i, j))
      expected.emplace_back(i, j);
  };
  const auto candidate = [&](std::size_t i, std::size_t j)
  {
    if (i >= j || j >= bodies.size())
    {
      std::fprintf(stderr, "%s: invalid pair (%zu, %zu)\n", name, i, j);
      std::exit(EXIT_FAILURE);
    }
    candidates.emplace_back(i, j);
    if (overlaps(i, j))
      actual.emplace_back(i, j);
  };
  CollisionPairs::allPairs(bodies, reference);
  CollisionPairs::sweep(bodies, candidate);
  std::ranges::sort(candidates);
  if (std::ranges::adjacent_find(candidates) != candidates.end())
  {
    std::fprintf(stderr, "%s: duplicate candidate\n", name);
    std::exit(EXIT_FAILURE);
  }
  std::ranges::sort(actual);
  if (actual != expected)
  {
    std::fprintf(stderr, "%s: contact mismatch (%zu expected, %zu found)\n",
                 name, expected.size(), actual.size());
    std::exit(EXIT_FAILURE);
  }
  return candidates.size();
}

void checkVerticalSweep()
{
  std::vector<Body> bodies;
  for (int i = 0; i < 201; ++i)
    bodies.emplace_back(Vec2{0, 3.0f * i}, Vec2{});

  // At 201 bodies the entire scan fits. At 202 it exceeds the budget
  // after 180 rows, leaving 22 separated bodies for the hierarchy.
  const auto before = check("vertical sweep", bodies);
  bodies.emplace_back(Vec2{0, 603}, Vec2{});
  const auto after = check("vertical switch", bodies);
  if (before != 201 * 200 / 2 || after != (202 * 201 - 22 * 21) / 2)
  {
    std::fprintf(stderr, "Unexpected vertical candidates: %zu, %zu\n", before,
                 after);
    std::exit(EXIT_FAILURE);
  }

  bodies.clear();
  for (int i = 0; i < 1024; ++i)
    bodies.emplace_back(Vec2{(i % 7) * 0.01f, 1.5f * i}, Vec2{});
  if (check("nearly vertical chain", bodies) > 16 * bodies.size())
  {
    std::fprintf(stderr, "Too many candidates on a narrow strip\n");
    std::exit(EXIT_FAILURE);
  }

  // Place contacts across the switch with either endpoint owning the pair.
  bodies.clear();
  for (int i = 0; i < 512; ++i)
    bodies.emplace_back(1, 0.5f * (1 + i % 3),
                        Vec2{i / 1024.0f, 1.5f * (i % 256)}, Vec2{});
  std::ranges::reverse(bodies);
  check("mixed owners", bodies);

  // A nonzero projected gap can square to zero even between distinct leaves.
  for (std::size_t i = 0; i < bodies.size(); ++i)
    bodies[i] = Body(1, 1e-25f, {0, (i % 2) * 1e-24f}, {});
  check("vertical underflow", bodies);
}
} // namespace

int main()
{
  check("empty", {});
  check("singleton", {Body({}, {})});
  check("equal x",
        {Body({0, 1}, {}), Body({}, {}), Body({}, {}), Body({0, -1}, {})});
  check("mixed radii",
        {Body({9, 0}, {}), Body({-9, 0}, {}), Body(1, 10, {}, {}),
         Body({-5, 0}, {}), Body({5, 0}, {}), Body(1, 0, {}, {})});
  check("tangency",
        {Body({2, 0}, {}), Body({std::nextafter(2.0f, 0.0f), 0}, {}),
         Body({}, {}), Body({std::nextafter(2.0f, 3.0f), 0}, {})});
  check("underflow",
        {Body(1, 1e-25f, {}, {}), Body(1, 1e-25f, {1e-24f, 0}, {})});
  check("nonfinite x", {Body({}, {}), Body({1, 0}, {}),
                        Body({std::numeric_limits<float>::infinity(), 0}, {})});

  std::mt19937 rng(42);
  std::uniform_real_distribution<float> position(-50, 50), radius(0, 8);
  std::vector<Body> bodies;
  for (int i = 0; i < 512; ++i)
    bodies.emplace_back(1, radius(rng), Vec2{position(rng), position(rng)},
                        Vec2{});
  check("random", bodies);
  checkVerticalSweep();

  for (std::size_t i = 0; i < bodies.size(); ++i)
    bodies[i] = Body({3.0f * i, 0}, {});
  std::size_t candidates = 0;
  CollisionPairs::sweep(bodies,
                        [&](std::size_t, std::size_t) { ++candidates; });
  if (candidates != 0)
  {
    std::fprintf(stderr, "Separated bodies produced %zu candidates\n",
                 candidates);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
