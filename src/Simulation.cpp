#include "Simulation.h"

#include "CollisionPairs.h"
#include "Quad.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <tuple>
#include <vector>

void Simulation::update()
{
  handleCollisions();
  // Startup, spawns and contact corrections need gravity before the drift.
  if (acceleration_body_count != bodies.size())
    attract();

  updatePositions();
  attract();
  updateVelocities();
};

void Simulation::updatePositions()
{
  for (Body &body : bodies)
  {
    body.updatePosition(dt);
    body.storeAcceleration();
  }
}

void Simulation::attract()
{
  const Quad quad = Quad::newContaining(bodies);
  qtree.clear(quad);
  for (const Body &body : bodies)
    qtree.insert(body.position, body.mass);
  qtree.propagate();
  for (Body &body : bodies)
  {
    body.acceleration = qtree.acceleration(body.position);
  }
  acceleration_body_count = bodies.size();
};

void Simulation::updateVelocities()
{
  for (Body &body : bodies)
  {
    body.updateVelocity(dt);
  }
}

namespace
{
struct Neighbor
{
  std::size_t index;
  Vec2 normal;
  float overlap;
};

struct ContactBody
{
  Vec2 initial_position;
  double vx, vy;
  double inverse_mass;
  std::vector<Neighbor> neighbors;
  bool visited = false;

  explicit ContactBody(const Body &t_body)
      : initial_position(t_body.position), vx(t_body.velocity.x),
        vy(t_body.velocity.y), inverse_mass(1.0 / t_body.mass)
  {
  }
};

struct Contact
{
  std::size_t i, j;
  Vec2 normal;
  double weight;
  double impulse = 0.0;
  double change = 0.0;
};

// Project onto non-closing velocities with nonnegative accumulated impulses.
bool compress(std::vector<ContactBody> &state, std::vector<Contact> &contacts)
{
  constexpr int max_sweeps = 1024;
  double tolerance = 0.0;
  for (Contact &contact : contacts)
    contact.impulse = 0.0;

  for (int sweep = 0;; ++sweep)
  {
    double residual = 0.0;
    for (Contact &contact : contacts)
    {
      const auto &a = state[contact.i];
      const auto &b = state[contact.j];
      const Vec2 n = contact.normal;
      const double speed = (b.vx - a.vx) * n.x + (b.vy - a.vy) * n.y;
      // A loaded contact must also release any excess impulse.
      residual =
          std::max(residual, contact.impulse > 0.0 ? std::abs(speed) : -speed);
      contact.change = std::max(-contact.impulse, -speed * contact.weight);
      contact.impulse += contact.change;
    }
    if (sweep == 0)
      tolerance = 1e-10 * std::max(1.0, residual);
    if (residual <= tolerance)
      return true;
    if (sweep == max_sweeps)
      return false;

    // Every contact above reads the same velocity snapshot.
    for (const Contact &contact : contacts)
    {
      auto &a = state[contact.i];
      auto &b = state[contact.j];

      // Adding zero can change the sign of a zero velocity component.
      if (contact.change == 0.0 && a.vx != 0.0 && a.vy != 0.0 && b.vx != 0.0 &&
          b.vy != 0.0)
        continue;

      const double x = contact.change * contact.normal.x;
      const double y = contact.change * contact.normal.y;
      a.vx -= x * a.inverse_mass;
      a.vy -= y * a.inverse_mass;
      b.vx += x * b.inverse_mass;
      b.vy += y * b.inverse_mass;
    }
  }
}

// Coincident centers have no impact normal. Only separate their positions.
Vec2 separationNormal(const Body &a, const Body &b, bool isolated, bool first)
{
  const Vec2 motion = (b.velocity - a.velocity).normal();
  if (motion != Vec2())
    return motion;

  // Preserve the isolated pair fallback. In a cluster use physical properties
  // to break ties unless the bodies are indistinguishable.
  const auto left = std::tie(a.mass, a.radius);
  const auto right = std::tie(b.mass, b.radius);
  const bool positive = (isolated || left == right) ? first : left > right;
  return {positive ? 1.0f : -1.0f, 0.0f};
}

std::vector<std::size_t>
collectAndSeparateCluster(std::size_t start, std::vector<ContactBody> &state,
                          std::vector<Body> &bodies,
                          std::vector<Contact> &contacts, float correction)
{
  std::vector<std::size_t> cluster{start};
  state[start].visited = true;
  for (std::size_t k = 0; k < cluster.size(); ++k)
  {
    const auto i = cluster[k];
    const auto &a = state[i];
    double dx = 0.0, dy = 0.0;
    for (const auto &[j, normal, overlap] : a.neighbors)
    {
      auto &b = state[j];
      if (!b.visited)
      {
        b.visited = true;
        cluster.push_back(j);
      }

      Vec2 direction = normal;
      if (normal == Vec2())
      {
        const bool isolated =
            a.neighbors.size() == 1 && b.neighbors.size() == 1;
        direction = separationNormal(bodies[i], bodies[j], isolated, i < j);
      }
      else if (i < j)
      {
        // Bound each body's simultaneous updates by its contact count.
        const double weight = 1.0 / (a.neighbors.size() * a.inverse_mass +
                                     b.neighbors.size() * b.inverse_mass);
        contacts.push_back({i, j, normal, weight});
      }

      const float fraction = bodies[j].mass / (bodies[i].mass + bodies[j].mass);
      const Vec2 shift = direction * (overlap * correction) * fraction;
      dx -= shift.x;
      dy -= shift.y;
    }
    bodies[i].position.x += dx;
    bodies[i].position.y += dy;
  }
  return cluster;
}

void solveCluster(std::size_t start, std::vector<ContactBody> &state,
                  std::vector<Body> &bodies, float correction,
                  float restitution)
{
  std::vector<Contact> contacts;
  const auto cluster =
      collectAndSeparateCluster(start, state, bodies, contacts, correction);
  if (contacts.empty())
    return;

  // Keep the original closed-form impulse for an isolated pair.
  if (cluster.size() == 2)
  {
    const auto &contact = contacts.front();
    Body &a = bodies[contact.i];
    Body &b = bodies[contact.j];
    const float speed = (b.velocity - a.velocity).dot(contact.normal);
    if (speed < 0.0f)
    {
      const float impulse =
          -(1.0f + restitution) * speed / (1.0f / a.mass + 1.0f / b.mass);
      a.velocity -= (impulse * contact.normal) / a.mass;
      b.velocity += (impulse * contact.normal) / b.mass;
    }
    return;
  }

  // At the sweep limit keep the dissipative compression without rebound.
  if (compress(state, contacts) && restitution != 0.0f)
  {
    for (const auto i : cluster)
    {
      auto &body = state[i];
      body.vx += restitution * (body.vx - bodies[i].velocity.x);
      body.vy += restitution * (body.vy - bodies[i].velocity.y);
    }
    // Rebound can close a previously separating contact. Do not bounce twice.
    compress(state, contacts);
  }

  for (const auto i : cluster)
    bodies[i].velocity = {static_cast<float>(state[i].vx),
                          static_cast<float>(state[i].vy)};
}
} // namespace

void Simulation::handleCollisions()
{
  std::vector<ContactBody> state;
  state.reserve(bodies.size());
  for (const Body &body : bodies)
    state.emplace_back(body);

  // Freeze the entire contact geometry before moving any body.
  const auto checkPair = [&](std::size_t i, std::size_t j)
  {
    const Vec2 delta = bodies[j].position - bodies[i].position;
    const float dist = delta.magnitude();
    const float overlap = bodies[i].radius + bodies[j].radius - dist;
    if (overlap > 0.0f)
    {
      const Vec2 normal = dist > 0.0f ? delta / dist : Vec2();
      state[i].neighbors.push_back({j, normal, overlap});
      state[j].neighbors.push_back({i, normal * -1.0f, overlap});
    }
  };
  CollisionPairs::sweep(bodies, checkPair);
  // Preserve the all-pairs traversal order for separation and impulses.
  for (auto &body : state)
    std::ranges::sort(body.neighbors, {}, &Neighbor::index);

  // A slow cluster must not suppress restitution in an unrelated impact.
  for (std::size_t i = 0; i < state.size(); ++i)
  {
    if (!state[i].visited && !state[i].neighbors.empty())
      solveCluster(i, state, bodies, position_correction, response_coefficient);

    // A moved source changes gravity even for bodies outside its cluster.
    if (bodies[i].position != state[i].initial_position)
      acceleration_body_count = 0;
  }
}
