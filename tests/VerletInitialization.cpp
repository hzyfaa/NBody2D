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
    if (!(distance > source.radius + target.radius))
    {
      std::fprintf(stderr, "Verlet test requires separated bodies\n");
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
  // Compute both half-kicks directly, independent of the cached accelerations.
  auto expected = simulation.bodies;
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
  const bool startup = checkStep("startup", simulation);

  simulation.bodies.emplace_back(Vec2{0.0f, 4.0f}, Vec2{0.5f, 0.0f});
  const bool spawn = checkStep("spawn", simulation);
  const bool continuation = checkStep("next step", simulation);
  return startup && spawn && continuation ? EXIT_SUCCESS : EXIT_FAILURE;
}
