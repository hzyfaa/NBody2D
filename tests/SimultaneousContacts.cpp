#include "Simulation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <vector>

namespace
{
constexpr int passes = 16;
constexpr double tolerance = 1e-5;

struct Totals
{
  double px = 0.0;
  double py = 0.0;
  double energy = 0.0;
};

Totals measure(const std::vector<Body> &bodies)
{
  Totals totals;
  for (const Body &body : bodies)
  {
    if (!std::isfinite(body.position.x) || !std::isfinite(body.position.y))
    {
      std::fprintf(stderr, "Non-finite contact position\n");
      std::exit(EXIT_FAILURE);
    }
    const double vx = body.velocity.x;
    const double vy = body.velocity.y;
    totals.px += body.mass * vx;
    totals.py += body.mass * vy;
    totals.energy += 0.5 * body.mass * (vx * vx + vy * vy);
  }
  return totals;
}

struct Contacts
{
  float overlap = 0.0f;
  float closing_speed = 0.0f;
};

Contacts worstContacts(const std::vector<Body> &bodies)
{
  Contacts worst;
  for (std::size_t i = 0; i < bodies.size(); ++i)
  {
    for (std::size_t j = i + 1; j < bodies.size(); ++j)
    {
      const Body &a = bodies[i];
      const Body &b = bodies[j];
      const Vec2 delta = b.position - a.position;
      const float overlap = a.radius + b.radius - delta.magnitude();
      if (overlap <= 0.0f)
        continue;

      worst.overlap = std::max(worst.overlap, overlap);
      const float speed = (a.velocity - b.velocity).dot(delta.normal());
      worst.closing_speed = std::max(worst.closing_speed, speed);
    }
  }
  return worst;
}

struct OrderComparison
{
  std::vector<Body> reference;
  float position_difference = 0.0f;
  float velocity_difference = 0.0f;
  float closing_speed = 0.0f;

  Contacts record(const std::vector<Body> &bodies,
                  const std::vector<std::size_t> &order)
  {
    // The first permutation is identity. Compare the same physical bodies.
    if (reference.empty())
      reference = bodies;
    for (std::size_t i = 0; i < order.size(); ++i)
    {
      const Body &expected = reference[order[i]];
      const float dx = (bodies[i].position - expected.position).magnitude();
      const float dv = (bodies[i].velocity - expected.velocity).magnitude();
      position_difference = std::max(position_difference, dx);
      velocity_difference = std::max(velocity_difference, dv);
    }
    const Contacts contacts = worstContacts(bodies);
    closing_speed = std::max(closing_speed, contacts.closing_speed);
    return contacts;
  }

  void report(int pass) const
  {
    std::printf("  pass %d: max position and velocity differences vs first "
                "order %g and %g, max closing speed %g\n",
                pass, position_difference, velocity_difference, closing_speed);
  }
};

bool checkOrders(const char *name, const std::vector<Body> &initial)
{
  const Totals before = measure(initial);
  const double energy_limit = before.energy == 0.0 ? 0.0 : tolerance;
  const float initial_overlap = worstContacts(initial).overlap;
  std::vector<std::size_t> order(initial.size());
  std::iota(order.begin(), order.end(), 0);
  OrderComparison first, last;
  int permutations = 0;
  double max_drift = 0.0;
  double max_gain = 0.0;
  double min_energy = before.energy;
  double max_energy = 0.0;
  do
  {
    Simulation simulation{.bodies = {}};
    auto &bodies = simulation.bodies;
    for (const auto index : order)
      bodies.push_back(initial[index]);

    // Repeat only contact handling to isolate re-impacts from gravity.
    double previous_energy = before.energy;
    for (int pass = 1; pass <= passes; ++pass)
    {
      simulation.handleCollisions();
      const Totals after = measure(bodies);
      const double drift =
          std::hypot(after.px - before.px, after.py - before.py);
      const double gain = after.energy - previous_energy;
      if (!(drift <= tolerance && gain <= energy_limit &&
            after.energy <= before.energy + energy_limit))
      {
        std::fprintf(
            stderr, "%s order %d pass %d: momentum drift %g, energy %g -> %g\n",
            name, permutations, pass, drift, previous_energy, after.energy);
        return false;
      }
      previous_energy = after.energy;
      max_drift = std::max(max_drift, drift);
      max_gain = std::max(max_gain, gain);

      if (pass == 1)
      {
        first.record(bodies, order);
        min_energy = std::min(min_energy, after.energy);
        max_energy = std::max(max_energy, after.energy);
      }
    }
    const Contacts contacts = last.record(bodies, order);
    if (contacts.closing_speed > tolerance ||
        contacts.overlap >= initial_overlap)
    {
      std::fprintf(stderr,
                   "%s order %d after %d passes: closing speed %g, "
                   "max overlap %g -> %g\n",
                   name, permutations, passes, contacts.closing_speed,
                   initial_overlap, contacts.overlap);
      return false;
    }
    ++permutations;
  } while (std::next_permutation(order.begin(), order.end()));

  std::printf("%s (%d orders): max momentum drift %g, max energy gain %g, "
              "first pass energy %g -> [%g, %g]\n",
              name, permutations, max_drift, max_gain, before.energy,
              min_energy, max_energy);
  first.report(1);
  last.report(passes);
  return true;
}
} // namespace

int main()
{
  std::vector<Body> line = {Body({-1.5f, 0.0f}, {1.0f, 0.0f}), Body({}, {}),
                            Body({1.5f, 0.0f}, {-1.0f, 0.0f})};
  bool passed = checkOrders("symmetric impact", line);
  line.front().mass = line.back().mass = 10.0f;
  passed &= checkOrders("trapped center", line);

  // All ten pairs overlap, with nonzero momentum on both axes.
  std::vector<Body> cluster = {Body({-0.6f, -0.6f}, {1.0f, 1.0f}),
                               Body(2.0f, 1.0f, {0.6f, -0.6f}, {-1.0f, 0.5f}),
                               Body({0.6f, 0.6f}, {-0.5f, -1.0f}),
                               Body({-0.6f, 0.6f}, {1.0f, -0.5f}),
                               Body({}, {})};
  passed &= checkOrders("dense impact", cluster);
  for (Body &body : cluster)
    body.velocity = {};
  passed &= checkOrders("dense at rest", cluster);
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
