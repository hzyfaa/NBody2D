#include "Scenarios.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>

namespace
{
constexpr float tau = 2.0f * std::numbers::pi_v<float>;
constexpr float central_mass = 1e6f;

void validateCount(std::size_t count)
{
  if (count == 0 || count > std::vector<Body>().max_size())
    throw std::invalid_argument("Invalid scenario body count");
}

void sinCos(float angle, float &sin_angle, float &cos_angle)
{
#ifdef __APPLE__
  __sincosf(angle, &sin_angle, &cos_angle);
#else
  sin_angle = std::sin(angle);
  cos_angle = std::cos(angle);
#endif
}
} // namespace

std::vector<Body> Scenarios::spiral(std::size_t count, std::uint32_t seed,
                                    int arms, float tightness)
{
  validateCount(count);
  // The largest radial ratio in the logarithmic spiral is 180 / 30.
  if (arms <= 0 || !std::isfinite(tightness) ||
      std::abs(static_cast<double>(tightness)) * std::log(6.0f) >
          std::numeric_limits<float>::max())
    throw std::invalid_argument("Invalid spiral arms or tightness");

  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> unit;
  std::vector<Body> bodies;
  bodies.reserve(count);
  bodies.emplace_back(central_mass, 20.0f, Vec2(), Vec2());

  for (std::size_t i = 1; i < count; ++i)
  {
    const float arm = static_cast<float>(i % static_cast<std::size_t>(arms));
    const float distance = std::pow(unit(rng), 1.5f) * 150.0f + 30.0f;
    const float angle =
        tau * arm / arms + tightness * std::log(distance / 30.0f);

    float sin_angle, cos_angle;
    sinCos(angle, sin_angle, cos_angle);

    const Vec2 position = Vec2(cos_angle, sin_angle) * distance;
    const Vec2 velocity =
        Vec2(-sin_angle, cos_angle) * std::sqrt(central_mass / distance) * 0.7f;
    bodies.emplace_back(position, velocity);
  }
  return bodies;
}

std::vector<Body> Scenarios::disc(std::size_t count, std::uint32_t seed,
                                  std::optional<float> outer_radius)
{
  validateCount(count);
  constexpr float central_radius = 25.0f;
  constexpr float inner = central_radius + 2.0f;
  // Allocate 25 pi square units per orbiter, even for small discs.
  const float outer = outer_radius.value_or(
      std::sqrt(inner * inner + 25.0f * static_cast<float>(count - 1)));
  if ((outer_radius && !(outer > inner)) || !std::isfinite(outer * outer))
    throw std::invalid_argument("Invalid disc outer radius");

  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> unit;
  std::vector<Body> bodies;
  bodies.reserve(count);
  bodies.emplace_back(central_mass, central_radius, Vec2(), Vec2());

  const float t_sq = (inner / outer) * (inner / outer);
  for (std::size_t i = 1; i < count; ++i)
  {
    const float angle = unit(rng) * tau;
    float sin_angle, cos_angle;
    sinCos(angle, sin_angle, cos_angle);

    // Uniform area requires an independent, uniform squared radius.
    const float r = unit(rng) * (1.0f - t_sq) + t_sq;
    const float radius = outer * std::sqrt(r);
    bodies.emplace_back(Vec2(cos_angle, sin_angle) * radius,
                        Vec2(sin_angle, -cos_angle));
  }

  // Keep draw order at equal radii when assigning enclosed mass.
  std::stable_sort(bodies.begin() + 1, bodies.end(),
                   [](const Body &a, const Body &b)
                   { return a.position.mag_sq() < b.position.mag_sq(); });

  float enclosed_mass = central_mass;
  for (std::size_t i = 1; i < count; ++i)
  {
    Body &body = bodies[i];
    enclosed_mass += body.mass;
    const float dist = body.position.magnitude();
    body.velocity *= std::sqrt(enclosed_mass / dist);
  }
  return bodies;
}

std::vector<Body> Scenarios::circularBinary(float separation, float epsilon)
{
  constexpr float radius = 20.0f;
  const float softened_sq = separation * separation + epsilon * epsilon;
  if (!(separation > 2 * radius) || !(epsilon >= 0) ||
      !std::isfinite(softened_sq * separation))
    throw std::invalid_argument("Invalid binary separation or softening");

  // Each body orbits at half the separation under the other's gravity.
  const float offset = 0.5f * separation;
  const float speed = std::sqrt(central_mass * offset / softened_sq);
  return {Body(central_mass, radius, {-offset, 0}, {0, -speed}),
          Body(central_mass, radius, {offset, 0}, {0, speed})};
}

std::vector<Body> Scenarios::collapsingCloud(std::size_t count,
                                             std::uint32_t seed)
{
  validateCount(count);
  constexpr float radius = 1.0f;
  const float outer = 5.0f * std::sqrt(static_cast<float>(count));
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> unit;
  std::vector<Body> bodies;
  bodies.reserve(count);
  auto sample = [&]() -> Vec2
  {
    // Reject contacts so the collapse starts under gravity alone.
    for (int attempt = 0; attempt < 64; ++attempt)
    {
      const float angle = tau * unit(rng);
      const float distance = outer * std::sqrt(unit(rng));
      const Vec2 position = Vec2(std::cos(angle), std::sin(angle)) * distance;
      auto touches = [&](const Body &body)
      { return (body.position - position).mag_sq() <= 4 * radius * radius; };
      if (std::ranges::none_of(bodies, touches))
        return position;
    }
    throw std::runtime_error("Could not place cloud body");
  };
  while (bodies.size() < count)
    bodies.emplace_back(100.0f, radius, sample(), Vec2{});
  return bodies;
}

std::vector<Body> Scenarios::discEncounter(std::size_t count,
                                           std::uint32_t seed)
{
  validateCount(count);
  if (count < 4)
    throw std::invalid_argument("Each disc needs a center and an orbiter");

  const std::size_t left = count - count / 2;
  const float outer = std::sqrt(60.0f * 60.0f + 25.0f * (left - 1));
  const float speed = std::sqrt(central_mass / outer);
  std::vector<Body> bodies;
  bodies.reserve(count);
  auto append = [&](std::size_t size, std::uint32_t disc_seed, float direction)
  {
    const Vec2 offset{-direction * 1.5f * outer, direction * 0.75f * outer};
    for (Body body : disc(size, disc_seed, outer))
    {
      body.position += offset;
      body.velocity.x += direction * speed;
      bodies.push_back(body);
    }
  };
  append(left, seed, 1);
  append(count / 2, seed + 1, -1);
  return bodies;
}
