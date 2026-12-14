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

void check(const char *name, const std::vector<Body> &bodies)
{
  std::vector<Pair> expected, actual;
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
    if (overlaps(i, j))
      actual.emplace_back(i, j);
  };
  CollisionPairs::allPairs(bodies, reference);
  CollisionPairs::sweep(bodies, candidate);
  std::ranges::sort(actual);
  if (actual != expected)
  {
    std::fprintf(stderr, "%s: contact mismatch (%zu expected, %zu found)\n",
                 name, expected.size(), actual.size());
    std::exit(EXIT_FAILURE);
  }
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
