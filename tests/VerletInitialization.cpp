#include "Simulation.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
Vec2 directAcceleration(const Body &target, const std::vector<Body> &bodies,
                        float epsilon)
{
  Vec2 acceleration;
  for (const Body &source : bodies)
  {
    if (&source == &target)
      continue;

    const Vec2 delta = source.position - target.position;
    const float distance = delta.magnitude();
    if (!(distance > 0.0f))
    {
      std::fprintf(stderr, "Verlet reference requires distinct centers\n");
      std::exit(EXIT_FAILURE);
    }
    acceleration +=
        delta / distance * (source.mass / (delta.mag_sq() + epsilon * epsilon));
  }
  return acceleration;
}

bool checkVector(const char *step, std::size_t index, const char *field,
                 Vec2 actual, Vec2 expected)
{
  if (std::abs(actual.x - expected.x) < 1e-6f &&
      std::abs(actual.y - expected.y) < 1e-6f)
    return true;

  std::fprintf(stderr, "%s body %zu %s: expected (%g, %g), got (%g, %g)\n",
               step, index, field, expected.x, expected.y, actual.x, actual.y);
  return false;
}

bool checkStep(const char *step, Simulation &simulation)
{
  // Use the same collision response, then compute both half-kicks directly.
  Simulation reference = simulation;
  reference.handleCollisions();
  auto &expected = reference.bodies;
  const float dt = simulation.dt;
  for (Body &body : expected)
  {
    body.prev_acceleration =
        directAcceleration(body, expected, simulation.epsilon);
    body.velocity += body.prev_acceleration * (0.5f * dt);
  }
  for (Body &body : expected)
    body.position += body.velocity * dt;

  simulation.update();
  bool passed = true;
  for (std::size_t i = 0; i < expected.size(); ++i)
  {
    Body &body = expected[i];
    body.acceleration = directAcceleration(body, expected, simulation.epsilon);
    body.velocity += body.acceleration * (0.5f * dt);

    const Body &actual = simulation.bodies[i];
    passed &= checkVector(step, i, "initial acceleration",
                          actual.prev_acceleration, body.prev_acceleration);
    passed &= checkVector(step, i, "position", actual.position, body.position);
    passed &= checkVector(step, i, "final acceleration", actual.acceleration,
                          body.acceleration);
    passed &= checkVector(step, i, "velocity", actual.velocity, body.velocity);
  }
  return passed;
}
} // namespace

int main()
{
  Simulation simulation{.bodies = {Body(8.0f, 1.0f, {-2.0f, 0.0f}, {}),
                                   Body(4.0f, 1.0f, {2.0f, 0.0f}, {})},
                        .dt = 0.5f,
                        .theta = 0.0f};
  bool passed = checkStep("startup", simulation);

  simulation.bodies.emplace_back(Vec2{0.0f, 4.0f}, Vec2{0.5f, 0.0f});
  passed &= checkStep("spawn", simulation);
  passed &= checkStep("next step", simulation);

  // Changing one source invalidates the acceleration of every target.
  Simulation replaced{
      .bodies = {Body(8, 1, {-2, 0}, {}), Body(4, 1, {2, 0}, {})},
      .theta = 0.0f};
  replaced.attract();
  replaced.bodies[1] = Body(12, 1, {4, 0}, {});
  passed &= checkStep("same-count replacement", replaced);
  replaced.bodies[0].mass *= 2;
  passed &= checkStep("mass edit", replaced);
  replaced.bodies[1].position.y += 3;
  passed &= checkStep("position edit", replaced);
  const auto previous = replaced.bodies[0];
  replaced.bodies[0] = Body(previous.mass, previous.radius, previous.position,
                            previous.velocity);
  passed &= checkStep("replacement with cleared acceleration", replaced);

  // The first drift creates an overlap with a populated acceleration cache.
  Simulation pair{.bodies = {Body({-1.125f, 0.0f}, {2.0f, 0.0f}),
                             Body({1.125f, 0.0f}, {-2.0f, 0.0f})},
                  .dt = 0.125f,
                  .theta = 0.0f};
  passed &= checkStep("approach", pair);
  Simulation impulse_only = pair;
  impulse_only.position_correction = 0.0f;
  passed &= checkStep("impulse only", impulse_only);
  passed &= checkStep("impact", pair);

  // Only the outer two move. The fourth body has no contacts.
  Simulation cluster{.bodies = {Body({-1.5f, 0.0f}, {}), Body({}, {}),
                                Body({1.5f, 0.0f}, {}), Body({0.0f, 2.5f}, {})},
                     .dt = 0.125f,
                     .theta = 0.0f};
  cluster.attract();
  passed &= checkStep("cluster", cluster);
  passed &= checkStep("residual overlap", cluster);

  Simulation coincident{
      .bodies = {Body(0.25f, 1.0f, {}, {}), Body(0.25f, 1.0f, {}, {})},
      .theta = 0.0f};
  coincident.attract();
  passed &= checkStep("coincident", coincident);
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
