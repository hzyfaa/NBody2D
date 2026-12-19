#include "Scenarios.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
using Bodies = std::vector<Body>;
using Bits = std::array<std::uint32_t, 10>;

void check(bool passed, const char *message)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

void rejects(auto generate)
{
  try
  {
    (void)generate();
  }
  catch (const std::invalid_argument &)
  {
    return;
  }
  check(false, "Invalid scenario accepted");
}

void checkInputs()
{
  for (auto count : {std::size_t{0}, std::numeric_limits<std::size_t>::max()})
  {
    rejects([&] { return Scenarios::spiral(count, 42); });
    rejects([&] { return Scenarios::disc(count, 42); });
  }
  for (int arms : {0, -1})
    rejects([&] { return Scenarios::spiral(1, 42, arms); });
  for (float value : {std::numeric_limits<float>::quiet_NaN(),
                      std::numeric_limits<float>::infinity(),
                      std::numeric_limits<float>::max()})
  {
    rejects([&] { return Scenarios::spiral(2, 42, 5, value); });
    rejects([&] { return Scenarios::disc(2, 42, value); });
  }
  for (float radius : {-1.0f, 0.0f, 26.0f, 27.0f})
    rejects([&] { return Scenarios::disc(2, 42, radius); });
}

bool identical(const Bodies &a, const Bodies &b)
{
  if (a.size() != b.size())
    return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (std::bit_cast<Bits>(a[i]) != std::bit_cast<Bits>(b[i]))
      return false;
  return true;
}

void checkReplay()
{
  const auto spiral = Scenarios::spiral(50, 0, 3, -0.2f);
  const auto disc = Scenarios::disc(50, 11, 80.0f);
  check(!identical(spiral, Scenarios::spiral(50, 1, 3, -0.2f)), "Spiral seed");
  check(!identical(disc, Scenarios::disc(50, 12, 80.0f)), "Disc seed");
  check(identical(spiral, Scenarios::spiral(50, 0, 3, -0.2f)), "Spiral replay");
  check(identical(disc, Scenarios::disc(50, 11, 80.0f)), "Disc replay");
}

void checkBodies(const Bodies &bodies, std::size_t count, float central_radius)
{
  check(bodies.size() == count, "Unexpected body count");
  const Body &center = bodies.front();
  check(center.position == Vec2{} && center.velocity == Vec2{} &&
            center.mass == 1e6f && center.radius == central_radius,
        "Invalid center");
  for (const Body &body : bodies)
  {
    for (float field : std::bit_cast<std::array<float, 10>>(body))
      check(std::isfinite(field), "Nonfinite initial state");
    check(body.acceleration == Vec2{} && body.prev_acceleration == Vec2{},
          "Initial acceleration must be clear");
    if (&body == &center)
      continue;
    check(body.mass == 1 && body.radius == 1, "Invalid orbiter");
    check(body.position.magnitude() >= center.radius + body.radius,
          "Orbiter overlaps center");
  }
}

void checkVelocity(const Body &body, double speed)
{
  const double scale = speed / body.position.magnitude();
  check(std::abs(body.velocity.x + scale * body.position.y) < 1e-4 &&
            std::abs(body.velocity.y - scale * body.position.x) < 1e-4,
        "Incorrect tangential velocity");
}

std::size_t overlaps(const Bodies &bodies)
{
  std::size_t count = 0;
  for (std::size_t i = 0; i < bodies.size(); ++i)
    for (std::size_t j = 0; j < i; ++j)
      if ((bodies[i].position - bodies[j].position).magnitude() <
          bodies[i].radius + bodies[j].radius)
        ++count;
  return count;
}

void checkSpiral()
{
  const auto bodies = Scenarios::spiral(500, 42);
  checkBodies(bodies, 500, 20);
  // Pin all ten fields, including signed zeros, to the original spiral.
  std::uint64_t hash = 14695981039346656037ull;
  for (const auto &body : bodies)
    for (auto bits : std::bit_cast<Bits>(body))
      hash = (hash ^ bits) * 1099511628211ull;
  check(hash == 0x37af01717aba9b52ull, "Seed 42 spiral changed");
  check(overlaps(bodies) == 688, "Seed 42 starting contacts changed");

  const auto custom = Scenarios::spiral(127, 11, 3, -0.2f);
  checkBodies(custom, 127, 20);
  for (std::size_t i = 1; i < custom.size(); ++i)
  {
    const Body &body = custom[i];
    const double r = body.position.magnitude();
    check(r >= 30.0 - 1e-5 && r <= 180.0 + 1e-5, "Spiral radial bounds");
    const double angle =
        2 * std::numbers::pi * (i % 3) / 3 - 0.2 * std::log(r / 30);
    check(std::abs(body.position.x - r * std::cos(angle)) < 1e-4 &&
              std::abs(body.position.y - r * std::sin(angle)) < 1e-4,
          "Incorrect spiral arm or winding");
    checkVelocity(body, 0.7 * std::sqrt(1e6 / r));
  }
}

void checkDisc()
{
  constexpr double outer = 160;
  const auto bodies = Scenarios::disc(4097, 42, outer);
  checkBodies(bodies, 4097, 25);
  // Each sector of each equal-area ring should receive about 256 samples.
  int bins[4][4]{};
  for (std::size_t i = 1; i < bodies.size(); ++i)
  {
    const Body &body = bodies[i];
    const double r = body.position.magnitude();
    check(r >= 27 && r <= outer, "Disc radial bounds");
    check(bodies[i - 1].position.mag_sq() <= body.position.mag_sq(),
          "Disc must be sorted by radius");
    checkVelocity(body, -std::sqrt((1e6 + i) / r));

    const double area = (r * r - 27 * 27) / (outer * outer - 27 * 27);
    const int ring = std::min(3, static_cast<int>(4 * area));
    const int quadrant = (body.position.x < 0) + 2 * (body.position.y < 0);
    ++bins[ring][quadrant];
  }
  for (auto &ring : bins)
    for (int hits : ring)
      check(std::abs(hits - 256) < 80, "Disc radius and angle sampling");

  check(overlaps(Scenarios::disc(500, 42)) > 0, "Expected disc contacts");
}
} // namespace

int main()
{
  checkInputs();
  checkReplay();
  for (std::size_t count : {1u, 2u, 3u, 24u, 25u, 26u, 27u, 28u, 500u})
  {
    checkBodies(Scenarios::spiral(count, 42, 1, 0), count, 20);
    const auto disc = Scenarios::disc(count, 42);
    checkBodies(disc, count, 25);
    for (std::size_t i = 1; i < count; ++i)
    {
      const float r = disc[i].position.magnitude();
      check(r >= 27 && r <= std::sqrt(27 * 27 + 25 * (count - 1)) + 1e-5,
            "Default disc radial bounds");
    }
  }
  checkSpiral();
  checkDisc();
}
