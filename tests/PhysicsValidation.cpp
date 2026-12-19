#include "Scenarios.h"
#include "Simulation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace
{
void check(const char *name, int step, const char *quantity, double error,
           double limit)
{
  if (!(error <= limit))
  {
    std::fprintf(stderr, "%s step %d: %s %.9g exceeds %.9g\n", name, step,
                 quantity, error, limit);
    std::exit(EXIT_FAILURE);
  }
}

struct Totals
{
  double energy = 0;
  double px = 0;
  double py = 0;
  double angular = 0;
  double momentum_scale = 0;
};

Totals measure(const char *name, int step, const Simulation &simulation)
{
  Totals total;
  const double epsilon = simulation.epsilon;
  const auto &bodies = simulation.bodies;
  for (std::size_t i = 0; i < bodies.size(); ++i)
  {
    const Body &body = bodies[i];
    const double x = body.position.x, y = body.position.y;
    const double vx = body.velocity.x, vy = body.velocity.y;
    const double mass = body.mass;
    total.energy += 0.5 * mass * (vx * vx + vy * vy);
    total.px += mass * vx;
    total.py += mass * vy;
    total.angular += mass * (x * vy - y * vx);
    total.momentum_scale += mass * std::hypot(vx, vy);

    for (std::size_t j = 0; j < i; ++j)
    {
      const Body &other = bodies[j];
      const double r = std::hypot(x - other.position.x, y - other.position.y);
      if (!(r > body.radius + other.radius))
      {
        std::fprintf(stderr, "%s step %d: invalid separation %g for %zu, %zu\n",
                     name, step, r, i, j);
        std::exit(EXIT_FAILURE);
      }
      // Integrate 1 / (r² + epsilon²) with zero potential at infinity.
      const double factor =
          epsilon == 0 ? 1 / r : std::atan(epsilon / r) / epsilon;
      total.energy -= mass * other.mass * factor;
    }
  }
  return total;
}

struct Limits
{
  double energy, momentum, angular;
};

void checkConservation(const char *name, int step, const Simulation &simulation,
                       const Totals &initial, Limits limits)
{
  const auto now = measure(name, step, simulation);
  check(name, step, "energy drift",
        std::abs((now.energy - initial.energy) / initial.energy),
        limits.energy);
  // Net momentum can start at zero. Normalize by the sum of individual norms.
  check(name, step, "momentum drift",
        std::hypot(now.px - initial.px, now.py - initial.py) /
            initial.momentum_scale,
        limits.momentum);
  check(name, step, "angular momentum drift",
        std::abs((now.angular - initial.angular) / initial.angular),
        limits.angular);
}

double checkOrbit(const char *name, int subdivisions, double radius_limit,
                  double trajectory_limit)
{
  Simulation simulation{Scenarios::circularBinary()};
  simulation.dt /= subdivisions;
  constexpr double separation = 120;
  constexpr double radius = separation / 2;
  const double epsilon = simulation.epsilon;
  const double gravity = 1e6 / (separation * separation + epsilon * epsilon);
  const double omega = std::sqrt(gravity / radius);
  const auto initial = measure(name, 0, simulation);
  double peak_error = 0;
  for (int step = 1; step <= 3600 * subdivisions; ++step)
  {
    simulation.update();
    checkConservation(name, step, simulation, initial, {3e-5, 1e-6, 1.5e-5});

    const double angle = omega * step * simulation.dt;
    const double x = radius * std::cos(angle), y = radius * std::sin(angle);
    for (std::size_t i = 0; i < 2; ++i)
    {
      const auto &body = simulation.bodies[i];
      const double sign = i == 0 ? -1 : 1;
      const double px = sign * body.position.x, py = sign * body.position.y;
      const double error = std::hypot(px - x, py - y) / radius;
      check(name, step, "radius error",
            std::abs(std::hypot(px, py) / radius - 1), radius_limit);
      check(name, step, "position error", error, trajectory_limit);
      check(name, step, "velocity error",
            std::hypot(body.velocity.x + sign * omega * y,
                       body.velocity.y - sign * omega * x) /
                (omega * radius),
            trajectory_limit);
      peak_error = std::max(peak_error, error);
    }
  }
  return peak_error;
}

void checkThreeBody(const char *name, float theta, float epsilon, Limits limits)
{
  Simulation simulation{.bodies = {Body(10000, 1, {0, 0}, {0, -0.15f}),
                                   Body(100, 1, {30, 0}, {0, 15}),
                                   Body(40, 1, {-100, 10}, {1, -10})},
                        .theta = theta,
                        .epsilon = epsilon};
  const auto initial = measure(name, 0, simulation);
  for (int step = 1; step <= 3600; ++step)
  {
    simulation.update();
    checkConservation(name, step, simulation, initial, limits);
  }
}
} // namespace

int main()
{
  const double coarse = checkOrbit("binary", 1, 2.5e-4, 1e-2);
  const double fine = checkOrbit("half-step binary", 2, 8e-5, 3e-3);
  check("binary", 3600, "half-step peak position error", fine, 0.4 * coarse);

  constexpr Limits ungrouped{2e-4, 1e-5, 1.5e-5};
  constexpr Limits grouped{4e-4, 5e-4, 5e-4};
  checkThreeBody("unsoftened", 0, 0, ungrouped);
  checkThreeBody("strong softening", 0, 5, ungrouped);
  checkThreeBody("default softening", 0, 0.1f, ungrouped);
  checkThreeBody("production defaults", 0.5f, 0.1f, grouped);
  checkThreeBody("Barnes-Hut with strong softening", 0.5f, 5, grouped);
}
