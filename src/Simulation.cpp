#include "Simulation.h"

#include "CollisionPairs.h"
#include "Quad.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <span>
#include <tuple>
#include <vector>

namespace
{
Simulation::GravityState gravityState(const Body &body)
{
  // A replacement can preserve the sources but reset the stored acceleration.
  return std::bit_cast<Simulation::GravityState>(
      std::array{body.mass, body.position.x, body.position.y,
                 body.acceleration.x, body.acceleration.y});
}
} // namespace

void Simulation::update(const WorkExecutor &executor)
{
  handleCollisions(executor);
  // Recheck the ordered state even when the body count is unchanged.
  if (acceleration_body_count != bodies.size() ||
      !std::ranges::equal(bodies, acceleration_state, {}, gravityState))
    attract(executor);

  updatePositions();
  attract(executor);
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

void Simulation::attract(const WorkExecutor &executor)
{
  const Quad quad = Quad::newContaining(bodies);
  qtree.clear(quad);
  for (const Body &body : bodies)
    qtree.insert(body.position, body.mass);
  qtree.propagate();
  qtree.updateAccelerations(bodies, executor);
  acceleration_state.resize(bodies.size());
  std::ranges::transform(bodies, acceleration_state.begin(), gravityState);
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

// Resolve the remaining closing speeds of two contacts sharing a body.
bool finishTwoContacts(std::vector<ContactBody> &state, const Contact &a,
                       const Contact &b, double tolerance)
{
  const auto shared = (a.i == b.i || a.i == b.j) ? a.i : a.j;
  if (shared != b.i && shared != b.j)
    return false;

  auto &center = state[shared];
  auto &left = state[shared == a.i ? a.j : a.i];
  auto &right = state[shared == b.i ? b.j : b.i];

  // Both normals point out from the shared body.
  const Vec2 n = shared == a.i ? a.normal : a.normal * -1.0f;
  const Vec2 m = shared == b.i ? b.normal : b.normal * -1.0f;
  const double x = n.x, y = n.y, u = m.x, v = m.y;
  const double h = center.inverse_mass;
  const double p = left.inverse_mass, q = right.inverse_mass;
  const double nn = x * x + y * y, mm = u * u + v * v;
  const double coupling = h * (x * u + y * v);
  const double cross = x * v - y * u;

  // Expand the determinant to avoid cancellation for nearly opposite normals.
  const double det = nn * mm * (p * q + h * (p + q)) + h * h * cross * cross;
  if (!(det > 0.0))
    return false;

  // The diagonal terms are (h+p)*nn and (h+q)*mm. Only the shared
  // body couples the two changes in normal speed.
  const double first = (center.vx - left.vx) * x + (center.vy - left.vy) * y;
  const double second = (center.vx - right.vx) * u + (center.vy - right.vy) * v;
  const double da = ((h + q) * mm * first - coupling * second) / det;
  const double db = ((h + p) * nn * second - coupling * first) / det;
  if (!(da >= 0.0 && db >= 0.0))
    return false;

  const double lx = left.vx + p * da * x, ly = left.vy + p * da * y;
  const double rx = right.vx + q * db * u, ry = right.vy + q * db * v;

  // Expand da*n + db*m to avoid subtracting large, nearly equal impulses.
  const double net_x = q * mm * first * x + p * nn * second * u +
                       h * cross * (first * v - second * y);
  const double net_y = q * mm * first * y + p * nn * second * v +
                       h * cross * (second * x - first * u);
  const double cx = center.vx - h * net_x / det;
  const double cy = center.vy - h * net_y / det;

  // Keep the capped velocities unless both loaded contacts meet tolerance.
  if (!(std::abs((cx - lx) * x + (cy - ly) * y) <= tolerance &&
        std::abs((cx - rx) * u + (cy - ry) * v) <= tolerance))
    return false;

  left.vx = lx;
  left.vy = ly;
  right.vx = rx;
  right.vy = ry;
  center.vx = cx;
  center.vy = cy;
  return true;
}

// Only the contacts change while every range reads the same velocities.
double updateImpulses(std::span<const ContactBody> state,
                      std::span<Contact> contacts)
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
  return residual;
}

// Start with enough blocks for all eight default workers.
constexpr std::size_t contacts_per_block = 512;
constexpr std::size_t large_cluster_contacts = 8 * contacts_per_block;

// Project onto non-closing velocities with nonnegative accumulated impulses.
bool compress(std::vector<ContactBody> &state, std::vector<Contact> &contacts,
              const WorkExecutor *executor)
{
  const WorkPartition blocks(contacts.size(),
                             contacts.size() / contacts_per_block);
  std::vector<double> maxima;
  if (executor && contacts.size() >= large_cluster_contacts)
    maxima.resize(blocks.size());

  constexpr int max_sweeps = 1024;
  double tolerance = 0.0;
  for (Contact &contact : contacts)
    contact.impulse = 0.0;

  for (int sweep = 0;; ++sweep)
  {
    double residual;
    if (maxima.empty())
      residual = updateImpulses(state, contacts);
    else
    {
      executor->runGroups(
          blocks.size(),
          [&](WorkRange range)
          {
            for (auto id = range.first; id < range.first + range.count; ++id)
            {
              const auto [first, count] = blocks[id];
              maxima[id] = updateImpulses(
                  state, std::span(contacts).subspan(first, count));
            }
          });
      residual = *std::ranges::max_element(maxima);
    }
    if (sweep == 0)
      tolerance = 1e-10 * std::max(1.0, residual);
    if (residual <= tolerance)
      return true;
    if (sweep == max_sweeps)
      return contacts.size() == 2 &&
             finishTwoContacts(state, contacts[0], contacts[1], tolerance);

    // Shared endpoints require the original order of impulse additions.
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

struct Cluster
{
  WorkRange members;
  bool large;
};

struct Clusters
{
  std::vector<std::size_t> members;
  std::vector<Cluster> ranges;
};

Clusters collectClusters(std::vector<ContactBody> &state)
{
  Clusters clusters;
  auto &members = clusters.members;
  // Lowest index first, then breadth-first through sorted neighbors. This
  // order also determines the order of impulse additions within a cluster.
  for (std::size_t i = 0; i < state.size(); ++i)
  {
    if (state[i].visited || state[i].neighbors.empty())
      continue;

    const auto first = members.size();
    std::size_t links = 0;
    state[i].visited = true;
    members.push_back(i);
    for (std::size_t k = first; k < members.size(); ++k)
    {
      const auto &neighbors = state[members[k]].neighbors;
      links += neighbors.size();
      for (const Neighbor &neighbor : neighbors)
      {
        if (!state[neighbor.index].visited)
        {
          state[neighbor.index].visited = true;
          members.push_back(neighbor.index);
        }
      }
    }
    // Each pair contributes two links, including coincident centers.
    clusters.ranges.push_back(
        {{first, members.size() - first}, links / 2 >= large_cluster_contacts});
  }
  return clusters;
}

void solveCluster(std::span<const std::size_t> cluster,
                  std::vector<ContactBody> &state, std::vector<Body> &bodies,
                  float correction, float restitution,
                  const WorkExecutor *executor)
{
  std::vector<Contact> contacts;
  for (const auto i : cluster)
  {
    const auto &a = state[i];
    double dx = 0.0, dy = 0.0;
    for (const auto &[j, normal, overlap] : a.neighbors)
    {
      const auto &b = state[j];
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

  // Keep the last compressed velocities without rebound on failure.
  if (compress(state, contacts, executor) && restitution != 0.0f)
  {
    for (const auto i : cluster)
    {
      auto &body = state[i];
      body.vx += restitution * (body.vx - bodies[i].velocity.x);
      body.vy += restitution * (body.vy - bodies[i].velocity.y);
    }
    // Rebound can close a previously separating contact. Do not bounce twice.
    compress(state, contacts, executor);
  }

  for (const auto i : cluster)
    bodies[i].velocity = {static_cast<float>(state[i].vx),
                          static_cast<float>(state[i].vy)};
}
} // namespace

void Simulation::handleCollisions(const WorkExecutor &executor)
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

  const auto clusters = collectClusters(state);
  const auto solve = [&](WorkRange range, const WorkExecutor *inner)
  {
    const auto cluster =
        std::span(clusters.members).subspan(range.first, range.count);
    solveCluster(cluster, state, bodies, position_correction,
                 response_coefficient, inner);
  };

  // Keep independent solves in batches between large clusters. Dispatch
  // a large cluster's sweeps from the caller, never from a pool worker.
  std::size_t first = 0;
  for (std::size_t i = 0; i <= clusters.ranges.size(); ++i)
  {
    const bool end = i == clusters.ranges.size();
    if (!end && !clusters.ranges[i].large)
      continue;

    if (i > first)
    {
      const auto solveBatch = [&](WorkRange range)
      {
        for (const auto &cluster :
             std::span(clusters.ranges)
                 .subspan(first + range.first, range.count))
          solve(cluster.members, nullptr);
      };
      executor.runGroups(i - first, solveBatch);
    }
    if (!end)
      solve(clusters.ranges[i].members, &executor);
    first = i + 1;
  }

  // A moved source changes gravity even for bodies outside its cluster.
  for (std::size_t i = 0; i < state.size(); ++i)
  {
    if (bodies[i].position != state[i].initial_position)
    {
      acceleration_body_count = 0;
      break;
    }
  }
}
