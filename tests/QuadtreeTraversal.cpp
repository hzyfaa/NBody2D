#include "Quadtree.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

bool sameBits(Vec2 a, Vec2 b)
{
  return std::bit_cast<std::uint32_t>(a.x) ==
             std::bit_cast<std::uint32_t>(b.x) &&
         std::bit_cast<std::uint32_t>(a.y) == std::bit_cast<std::uint32_t>(b.y);
}

void build(Quadtree &tree, const std::vector<Body> &sources)
{
  tree.clear(Quad::newContaining(sources));
  for (const Body &source : sources)
    tree.insert(source.position, source.mass);
  tree.propagate();
}

void checkBatch(Quadtree &tree, std::vector<Body> &targets)
{
  const auto before = targets;
  tree.updateAccelerations(targets);
  for (std::size_t i = 0; i < targets.size(); ++i)
  {
    const Body &target = targets[i];
    const Body &original = before[i];
    check(sameBits(target.position, original.position) &&
              sameBits(target.velocity, original.velocity) &&
              sameBits(target.prev_acceleration, original.prev_acceleration) &&
              target.mass == original.mass && target.radius == original.radius,
          "Only acceleration may change during a batch");
    check(sameBits(target.acceleration, tree.acceleration(original.position)),
          "Batch and single-target accelerations differ");
  }
}

void checkEmptyLeaves(float x, float epsilon_sq)
{
  std::vector<Body> bodies = {Body({x, 0}, {}), Body({1, 0}, {})};
  Quadtree tree(0.25f, epsilon_sq);
  build(tree, bodies);
  checkBatch(tree, bodies);

  // Only the other unit mass contributes, even near the empty leaves' origin.
  const double distance = 1.0 - x;
  const double expected = 1.0 / (distance * distance + epsilon_sq);
  check(std::abs(bodies[0].acceleration.x - expected) < 1e-7 &&
            std::abs(bodies[1].acceleration.x + expected) < 1e-7 &&
            bodies[0].acceleration.y == 0 && bodies[1].acceleration.y == 0,
        "Empty leaves changed the two-body acceleration");
}
} // namespace

int main()
{
  checkEmptyLeaves(1e-25f, 0.1f * 0.1f); // Squared distance rounds to zero.
  checkEmptyLeaves(1e-17f, 0.0f);        // Only the denominator rounds to zero.

  Quadtree tree(0.25f, 0.01f);
  std::vector<Body> targets = {Body({4, -0.0f}, {1, -2}), Body({0, 0}, {})};
  targets.front().prev_acceleration = {3, -4};
  targets.front().acceleration = {1, 1};
  tree.updateAccelerations({});
  tree.updateAccelerations(targets);
  check(targets.front().acceleration == Vec2(), "Empty tree exerted a force");

  // Width squared and theta squared times distance squared both equal four.
  build(tree, {Body({-1, 0}, {}), Body({1, 0}, {})});
  checkBatch(tree, targets);
  const Vec2 opened = targets.front().acceleration;
  tree.theta_sq = std::nextafter(0.25f, 1.0f);
  checkBatch(tree, targets);
  check(targets.front().acceleration != opened,
        "Opening boundary not exercised");

  // Propagation can change masses without changing topology or target count.
  tree.insert({1, 0}, 3.0f);
  tree.propagate();
  checkBatch(tree, targets);

  const float lo = std::nextafter(1.0f, 2.0f);
  const float hi = std::nextafter(lo, 2.0f);
  targets = {Body({lo, 0}, {}), Body({hi, 0}, {}), Body({lo, hi - lo}, {})};
  build(tree, targets);
  checkBatch(tree, targets);

  targets = {Body({0, 0}, {}), Body({0x1p-120f, 0}, {}), Body({1, 0}, {})};
  build(tree, targets);
  tree.theta_sq = 0.0f;
  checkBatch(tree, targets);

  targets = {Body({0, 0}, {}),  Body({0.1f, 0}, {}), Body({1, 0}, {}),
             Body({-1, 1}, {}), Body({1, -1}, {}),   Body({-1, -1}, {})};
  build(tree, targets);
  for (float theta_sq : {0.0f, 0.25f, 1.0f})
  {
    tree.theta_sq = theta_sq;
    checkBatch(tree, targets);
  }
}
