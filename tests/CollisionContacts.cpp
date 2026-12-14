#include "Simulation.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{
bool near(Vec2 actual, Vec2 expected)
{
  return std::abs(actual.x - expected.x) < 1e-6f &&
         std::abs(actual.y - expected.y) < 1e-6f;
}

bool checkCorrection(const char *name, Body a, Body b, Vec2 expected_a,
                     Vec2 expected_b)
{
  Simulation simulation{.bodies = {a, b}};
  simulation.handleCollisions();
  const Body &first = simulation.bodies[0];
  const Body &second = simulation.bodies[1];
  if (first.velocity == a.velocity && second.velocity == b.velocity &&
      near(first.position, expected_a) && near(second.position, expected_b))
    return true;

  std::fprintf(
      stderr,
      "%s: positions (%g, %g), (%g, %g), velocities (%g, %g), (%g, %g)\n", name,
      first.position.x, first.position.y, second.position.x, second.position.y,
      first.velocity.x, first.velocity.y, second.velocity.x, second.velocity.y);
  return false;
}

bool checkBounce()
{
  Simulation simulation{
      .bodies = {Body({}, {1.0f, 2.0f}), Body({1.0f, 0.0f}, {-1.0f, 0.0f})}};
  simulation.handleCollisions();
  const Body &a = simulation.bodies[0];
  const Body &b = simulation.bodies[1];
  if (!near(a.velocity, {-0.9f, 2.0f}) || !near(b.velocity, {0.9f, 0.0f}))
  {
    std::fprintf(stderr, "Incorrect bounce for closing bodies\n");
    return false;
  }

  // The first correction leaves 90% of the overlap for the next pass.
  return checkCorrection("after bounce", a, b, {-0.095f, 0.0f}, {1.095f, 0.0f});
}
} // namespace

int main()
{
  const bool separating = checkCorrection("separating", Body({}, {-1.0f, 0.0f}),
                                          Body({1.0f, 0.0f}, {1.0f, 0.0f}),
                                          {-0.05f, 0.0f}, {1.05f, 0.0f});
  const bool stationary =
      checkCorrection("coincident at rest", Body(3.0f, 1.0f, {}, {}),
                      Body({}, {}), {-0.05f, 0.0f}, {0.15f, 0.0f});
  const bool moving = checkCorrection(
      "coincident in motion", Body({}, {1.0f, 2.0f}), Body({}, {4.0f, -2.0f}),
      {-0.06f, 0.08f}, {0.06f, -0.08f});
  const bool bounce = checkBounce();
  return separating && stationary && moving && bounce ? EXIT_SUCCESS
                                                      : EXIT_FAILURE;
}
