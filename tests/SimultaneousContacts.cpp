#include "Simulation.h"

#include <algorithm>
#include <array>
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

bool checkOrders(const char *name, const std::vector<Body> &initial,
                 const std::vector<Vec2> &expected_velocity = {},
                 float restitution = 0.9f)
{
  const Totals before = measure(initial);
  const double energy_limit = before.energy == 0.0 ? 0.0 : tolerance;
  const float initial_overlap = worstContacts(initial).overlap;
  std::vector<std::size_t> order(initial.size());
  std::iota(order.begin(), order.end(), 0);
  std::array<OrderComparison, passes> comparisons;
  int permutations = 0;
  double max_drift = 0.0;
  double max_gain = 0.0;
  double min_energy = before.energy;
  double max_energy = 0.0;
  do
  {
    Simulation simulation{.bodies = {}, .response_coefficient = restitution};
    auto &bodies = simulation.bodies;
    for (const auto index : order)
      bodies.push_back(initial[index]);

    // Repeat only contact handling to isolate re-impacts from gravity.
    double previous_energy = before.energy;
    float previous_overlap = initial_overlap;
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

      auto &comparison = comparisons[pass - 1];
      const Contacts contacts = comparison.record(bodies, order);
      if (comparison.position_difference > tolerance ||
          comparison.velocity_difference > tolerance ||
          contacts.closing_speed > tolerance ||
          (contacts.overlap > 0.0f && contacts.overlap >= previous_overlap))
      {
        std::fprintf(stderr,
                     "%s order %d pass %d: position difference %g, "
                     "velocity difference %g, closing speed %g, "
                     "max overlap %g -> %g\n",
                     name, permutations, pass, comparison.position_difference,
                     comparison.velocity_difference, contacts.closing_speed,
                     previous_overlap, contacts.overlap);
        return false;
      }
      previous_overlap = contacts.overlap;

      for (std::size_t i = 0; i < expected_velocity.size(); ++i)
      {
        const Vec2 expected = expected_velocity[order[i]];
        if ((bodies[i].velocity - expected).magnitude() > tolerance)
        {
          std::fprintf(stderr,
                       "%s order %d pass %d body %zu: expected velocity "
                       "(%g, %g), got (%g, %g)\n",
                       name, permutations, pass, order[i], expected.x,
                       expected.y, bodies[i].velocity.x, bodies[i].velocity.y);
          return false;
        }
      }

      if (pass == 1)
      {
        min_energy = std::min(min_energy, after.energy);
        max_energy = std::max(max_energy, after.energy);
      }
    }
    ++permutations;
  } while (std::next_permutation(order.begin(), order.end()));

  std::printf("%s (%d orders): max momentum drift %g, max energy gain %g, "
              "first pass energy %g -> [%g, %g]\n",
              name, permutations, max_drift, max_gain, before.energy,
              min_energy, max_energy);
  comparisons.front().report(1);
  comparisons.back().report(passes);
  return true;
}

bool checkSignedZero()
{
  // The separating outer contacts add opposite signed zeros.
  Simulation sim{
      .bodies = {Body({-2.25f, 0}, {-2, -0.0f}), Body({-0.75f, 0}, {1, 1}),
                 Body({0.75f, 0}, {-1, 1}), Body({2.25f, 0}, {2, -0.0f})},
      .response_coefficient = 0.0f};
  sim.handleCollisions();
  const float left = sim.bodies.front().velocity.y;
  const float right = sim.bodies.back().velocity.y;
  if (left == 0.0f && !std::signbit(left) && right == 0.0f &&
      std::signbit(right))
    return true;
  std::fprintf(stderr, "Unexpected signed zeros in separating contacts\n");
  return false;
}

bool checkIndependentImpact()
{
  // A four-body trap still exhausts the sweep budget in the left cluster.
  Simulation simulation{
      .bodies = {Body(1e6f, 1.0f, {-2.25f, 0.0f}, {1.0f, 0.0f}),
                 Body({-0.75f, 0.0f}, {}), Body({0.75f, 0.0f}, {}),
                 Body(1e6f, 1.0f, {2.25f, 0.0f}, {-1.0f, 0.0f}),
                 Body(3.0f, 1.0f, {10.0f, 0.0f}, {1.0f, 2.0f}),
                 Body({11.0f, 0.0f}, {-1.0f, 0.0f})}};
  const Totals before = measure(simulation.bodies);
  simulation.handleCollisions();
  const auto &bodies = simulation.bodies;
  const Totals after = measure(bodies);
  const Contacts contacts = worstContacts(bodies);
  std::printf("Extreme trap with independent pair: closing speed %g\n",
              contacts.closing_speed);
  if (after.energy <= before.energy &&
      std::hypot(after.px - before.px, after.py - before.py) <= tolerance &&
      contacts.closing_speed < 1.0f &&
      (bodies[1].position + bodies[2].position).magnitude() <= tolerance &&
      (bodies[1].velocity + bodies[2].velocity).magnitude() <= tolerance &&
      (bodies[0].position + bodies[3].position).magnitude() <= tolerance &&
      (bodies[0].velocity + bodies[3].velocity).magnitude() <= tolerance &&
      (bodies[4].velocity - Vec2{0.05f, 2.0f}).magnitude() <= tolerance &&
      (bodies[5].velocity - Vec2{1.85f, 0.0f}).magnitude() <= tolerance)
    return true;
  std::fprintf(stderr, "Incorrect response in disconnected clusters\n");
  return false;
}
} // namespace

int main()
{
  std::vector<Body> line = {Body({-1.5f, 0.0f}, {1.0f, 0.0f}), Body({}, {}),
                            Body({1.5f, 0.0f}, {-1.0f, 0.0f})};
  const std::vector<Vec2> rebound = {{-0.9f, 0.0f}, {}, {0.9f, 0.0f}};
  bool passed = checkOrders("symmetric impact", line, rebound);
  line.front().mass = line.back().mass = 10.0f;
  passed &= checkOrders("trapped center", line, rebound);

  line.front().mass = line.back().mass = 1e6f;
  // A deeper overlap keeps the heavy bodies' position shifts above half an ulp.
  line.front().position.x = -1.25f;
  line.back().position.x = 1.25f;
  passed &= checkOrders("extreme trap", line, rebound);
  passed &= checkOrders("inelastic trap", line, std::vector<Vec2>(3), 0.0f);

  // Impulses (-128, 0) and (128, 1) bring all three bodies to rest.
  passed &=
      checkOrders("oblique trap",
                  {Body(128, 1, {-1.5f, 0}, {1, 0}), Body({}, {0, 1}),
                   Body(256, 1, {1.5f, 1.5f / 128}, {-0.5f, -1.0f / 256})},
                  {{-0.5f, 0}, {0, -0.5f}, {0.25f, 1.0f / 512}}, 0.5f);

  // All ten pairs overlap, with nonzero momentum on both axes.
  std::vector<Body> cluster = {Body({-0.6f, -0.6f}, {1.0f, 1.0f}),
                               Body(2.0f, 1.0f, {0.6f, -0.6f}, {-1.0f, 0.5f}),
                               Body({0.6f, 0.6f}, {-0.5f, -1.0f}),
                               Body({-0.6f, 0.6f}, {1.0f, -0.5f}),
                               Body({}, {})};

  // At compression the cluster translates and rotates as a rigid body.
  // The initial angular momentum about its center is -1.2, inertia 3.48.
  std::vector<Vec2> outgoing;
  for (const auto &body : cluster)
  {
    const Vec2 r = body.position - Vec2{0.1f, -0.1f};
    const Vec2 compressed =
        Vec2{-0.5f, 0.5f} / 6.0f + (-1.2f / 3.48f) * Vec2{-r.y, r.x};
    outgoing.push_back(compressed + 0.9f * (compressed - body.velocity));
  }
  passed &= checkOrders("dense impact", cluster, outgoing);
  for (Body &body : cluster)
    body.velocity = {};
  passed &= checkOrders("dense at rest", cluster);

  // Compression gives all three 5/3. Elastic rebound would close the
  // initially separating right pair, which then shares its momentum.
  const std::vector<Body> mixed = {Body({-1.5f, 0.0f}, {4.0f, 0.0f}),
                                   Body({}, {}),
                                   Body({1.5f, 0.0f}, {1.0f, 0.0f})};
  passed &= checkOrders("mixed elastic", mixed,
                        {{-2.0f / 3, 0}, {17.0f / 6, 0}, {17.0f / 6, 0}}, 1.0f);
  passed &= checkOrders("mixed inelastic", mixed,
                        std::vector<Vec2>(3, {5.0f / 3, 0}), 0.0f);
  passed &=
      checkOrders("coincident at rest", {Body(3.0f, 1.0f, {}, {}), Body({}, {}),
                                         Body({0.0f, 1.5f}, {})});

  // Both contacts start closing. The stronger one separates the other,
  // so the weaker contact must release its entire trial impulse.
  passed &= checkOrders("released contact",
                        {Body({}, {}), Body({1.8f, 0.0f}, {-2.0f, 0.0f}),
                         Body({0.5f, 1.7f}, {0.0f, -0.1f})},
                        {{-1.9f, 0.0f}, {-0.1f, 0.0f}, {0.0f, -0.1f}});
  passed &= checkSignedZero();
  passed &= checkIndependentImpact();
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
