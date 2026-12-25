#include "Quadtree.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>

namespace
{
Vec2 contribution(Vec2 d, float d_sq, float mass, float epsilon_sq)
{
  // Empty leaves exert no force even when the denominator underflows.
  if (mass == 0.0f)
    return {};

  const float denom = (d_sq + epsilon_sq) * std::sqrt(d_sq);
  const float scale =
      (denom == 0) ? std::numeric_limits<float>::max() : (mass / denom);
  return d * scale;
}
} // namespace

void Quadtree::clear(Quad quad)
{
  nodes.clear();
  parents.clear();
  buckets.clear();
  nodes.emplace_back(quad, 0);
};

void Quadtree::addToBucket(const std::size_t node, const Source source)
{
  Node &leaf = nodes[node];
  auto &bucket = buckets[node];
  if (bucket.empty())
    bucket.push_back({leaf.position, leaf.mass});
  bucket.push_back(source);

  leaf.mass += source.mass;
  leaf.position +=
      (source.position - leaf.position) * (source.mass / leaf.mass);
}

void Quadtree::insert(const Vec2 body_position, const float body_mass)
{
  std::size_t node = ROOT;

  while (nodes[node].isBranch())
  {
    const int quad = nodes[node].quad.findQuad(body_position);
    node = nodes[node].children + quad;
  }

  if (nodes[node].isEmpty())
  {
    nodes[node].position = body_position;
    nodes[node].mass = body_mass;
    return;
  }

  const Vec2 p = nodes[node].position;
  const float m = nodes[node].mass;

  if (buckets.contains(node))
  {
    addToBucket(node, {body_position, body_mass});
    return;
  }

  if (body_position == p)
  {
    nodes[node].mass += body_mass;
    return;
  }

  while (true)
  {
    const std::size_t children = subdivide(node);
    const int q1 = nodes[node].quad.findQuad(p);
    const int q2 = nodes[node].quad.findQuad(body_position);

    if (q1 == q2)
    {
      const Quad &parent = nodes[node].quad;
      node = children + q1;
      const Quad &child = nodes[node].quad;
      // Smaller offsets cannot move a split that already rounded back.
      const bool can_split_x =
          p.x != body_position.x && child.center.x != parent.center.x;
      const bool can_split_y =
          p.y != body_position.y && child.center.y != parent.center.y;
      if (!(child.size < parent.size) || (!can_split_x && !can_split_y))
      {
        nodes[node].position = p;
        nodes[node].mass = m;
        addToBucket(node, {body_position, body_mass});
        return;
      }
    }
    else
    {
      const std::size_t n1 = children + q1;
      const std::size_t n2 = children + q2;
      nodes[n1].position = p;
      nodes[n1].mass = m;
      nodes[n2].position = body_position;
      nodes[n2].mass = body_mass;
      return;
    }
  }
};

std::size_t Quadtree::subdivide(const std::size_t node)
{
  parents.push_back(node);
  const std::size_t children = nodes.size();
  nodes[node].children = children;

  std::array<std::size_t, 4> next_nodes = {
      {children + 1, children + 2, children + 3, nodes[node].next}};

  std::array<Quad, 4> quads = nodes[node].quad.subdivide();

  for (int i = 0; i < 4; i++)
  {
    nodes.emplace_back(quads[i], next_nodes[i]);
  }

  return children;
};

void Quadtree::propagate()
{
  for (const unsigned long node : std::ranges::reverse_view(parents))
  {
    const std::size_t i = nodes[node].children;

    nodes[node].position = (nodes[i].position * nodes[i].mass) +
                           (nodes[i + 1].position * nodes[i + 1].mass) +
                           (nodes[i + 2].position * nodes[i + 2].mass) +
                           (nodes[i + 3].position * nodes[i + 3].mass);

    nodes[node].mass = nodes[i].mass + nodes[i + 1].mass + nodes[i + 2].mass +
                       nodes[i + 3].mass;

    if (const float mass = nodes[node].mass; mass > 0)
    {
      nodes[node].position /= mass;
    }
  }
};

Vec2 Quadtree::acceleration(const Vec2 position) const
{
  auto result = Vec2();
  std::size_t node = ROOT;

  while (true)
  {
    const Node &n = nodes[node];
    Vec2 d = n.position - position;

    if (const float d_sq = d.mag_sq();
        n.isLeaf() || (n.quad.size * n.quad.size) < (d_sq * theta_sq))
    {
      if (const auto it = buckets.find(node); it != buckets.end())
      {
        for (const Source &source : it->second)
        {
          const Vec2 delta = source.position - position;
          result +=
              contribution(delta, delta.mag_sq(), source.mass, epsilon_sq);
        }
      }
      else
      {
        result += contribution(d, d_sq, n.mass, epsilon_sq);
      }

      if (n.next == 0)
        break;

      node = n.next;
    }
    else
    {
      node = n.children;
    }
  }
  return result;
};

void Quadtree::appendSubtree(const std::size_t node)
{
  const Node &n = nodes[node];
  const std::size_t first = traversal.size();
  // A negative width squared marks a leaf even when a branch width underflows.
  const float width_sq = n.isLeaf() ? -1.0f : n.quad.size * n.quad.size;
  traversal.push_back({n.position, n.mass, width_sq, 0});
  if (n.isBranch())
  {
    for (std::size_t i = 0; i < 4; ++i)
      appendSubtree(n.children + i);
  }
  traversal[first].subtree_end = static_cast<std::uint32_t>(traversal.size());
}

void Quadtree::updateAccelerations(std::span<Body> bodies,
                                   const WorkExecutor &executor)
{
  if (bodies.empty())
    return;

  // Shared leaves need their individual sources and original node indices.
  traversal.clear();
  if (!nodes.empty() && buckets.empty() &&
      nodes.size() <= std::numeric_limits<std::uint32_t>::max())
  {
    traversal.reserve(nodes.size());
    appendSubtree(ROOT);
  }

  executor.run(bodies.size(), [this, bodies](WorkRange range)
               { updateRange(bodies.subspan(range.first, range.count)); });
  traversal.clear();
}

void Quadtree::updateRange(std::span<Body> targets) const
{
  if (traversal.empty() && !nodes.empty())
  {
    for (Body &body : targets)
      body.acceleration = acceleration(body.position);
    return;
  }

  for (Body &body : targets)
  {
    Vec2 result;
    std::size_t i = 0;
    while (i < traversal.size())
    {
      const TraversalNode &n = traversal[i];
      const Vec2 d = n.position - body.position;
      const float d_sq = d.mag_sq();
      if (n.width_sq < 0.0f || n.width_sq < d_sq * theta_sq)
      {
        result += contribution(d, d_sq, n.mass, epsilon_sq);
        i = n.subtree_end;
      }
      else
      {
        ++i;
      }
    }
    body.acceleration = result;
  }
}
