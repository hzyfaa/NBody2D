#ifndef COLLISION_PAIRS_H
#define COLLISION_PAIRS_H

#include "Body.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace CollisionPairs
{
template <typename Visit>
void allPairs(const std::vector<Body> &bodies, Visit visit)
{
  for (std::size_t i = 0; i < bodies.size(); ++i)
    for (std::size_t j = i + 1; j < bodies.size(); ++j)
      visit(i, j);
}

namespace detail
{
// Match magnitude's rounding even when squaring a component underflows.
inline bool inReach(float delta, float diameter)
{
  return std::sqrt(delta * delta) < diameter;
}

class Hierarchy
{
  static constexpr std::size_t leaf_size = 8;

  struct Entry
  {
    Vec2 position;
    float diameter;
    std::size_t index;
  };

  struct Node
  {
    Vec2 low, high;
    float diameter;
    std::size_t first, count, right;
  };

  std::vector<Entry> entries;
  std::vector<Node> nodes;

  std::size_t build(std::size_t first, std::size_t count)
  {
    const std::size_t id = nodes.size();
    Vec2 low = entries[first].position, high = low;
    float diameter = 0;
    for (std::size_t i = first; i < first + count; ++i)
    {
      const Entry &entry = entries[i];
      low.x = std::min(low.x, entry.position.x);
      low.y = std::min(low.y, entry.position.y);
      high.x = std::max(high.x, entry.position.x);
      high.y = std::max(high.y, entry.position.y);
      diameter = std::max(diameter, entry.diameter);
    }
    nodes.push_back({low, high, diameter, first, count, 0});
    if (count > leaf_size)
    {
      auto begin = entries.begin() + first;
      auto mid = begin + count / 2;
      const bool split_x = high.x - low.x > high.y - low.y;
      std::nth_element(begin, mid, begin + count,
                       [split_x](const Entry &a, const Entry &b)
                       {
                         return split_x ? a.position.x < b.position.x
                                        : a.position.y < b.position.y;
                       });
      // Preorder puts the left child immediately after its parent.
      build(first, count / 2);
      nodes[id].right = build(first + count / 2, count - count / 2);
    }
    return id;
  }

  static bool canOverlap(const Node &a, const Node &b)
  {
    // The projected gap bounds every distance between the two boxes.
    const auto gap = [](float l1, float h1, float l2, float h2)
    { return std::max({0.0f, l1 - h2, l2 - h1}); };
    const float diameter = std::max(a.diameter, b.diameter);
    return inReach(gap(a.low.x, a.high.x, b.low.x, b.high.x), diameter) &&
           inReach(gap(a.low.y, a.high.y, b.low.y, b.high.y), diameter);
  }

  template <typename Visit>
  void search(std::size_t i, std::size_t j, const Visit &visit) const
  {
    const Node &a = nodes[i], &b = nodes[j];
    if (i == j)
    {
      if (a.right)
      {
        search(i + 1, i + 1, visit);
        search(i + 1, a.right, visit);
        search(a.right, a.right, visit);
        return;
      }
    }
    else
    {
      if (!canOverlap(a, b))
        return;
      if (a.right && a.count >= b.count)
      {
        search(i + 1, j, visit);
        search(a.right, j, visit);
        return;
      }
      if (b.right)
      {
        search(i, j + 1, visit);
        search(i, b.right, visit);
        return;
      }
    }

    for (std::size_t u = a.first; u < a.first + a.count; ++u)
    {
      const Entry &p = entries[u];
      for (std::size_t v = i == j ? u + 1 : b.first; v < b.first + b.count; ++v)
      {
        const Entry &q = entries[v];
        const float diameter = std::max(p.diameter, q.diameter);
        if (inReach(p.position.x - q.position.x, diameter) &&
            inReach(p.position.y - q.position.y, diameter))
          visit(std::min(p.index, q.index), std::max(p.index, q.index));
      }
    }
  }

public:
  explicit Hierarchy(const std::vector<Body> &t_bodies)
  {
    entries.reserve(t_bodies.size());
    for (std::size_t i = 0; i < t_bodies.size(); ++i)
    {
      const Body &body = t_bodies[i];
      entries.push_back({body.position, body.radius + body.radius, i});
    }
    const auto leaves =
        std::bit_ceil((entries.size() + leaf_size - 1) / leaf_size);
    nodes.reserve(2 * leaves - 1);
    build(0, entries.size());
  }

  template <typename Visit> void search(const Visit &visit) const
  {
    search(0, 0, visit);
  }
};

template <typename Visit>
std::vector<unsigned char> sweepRows(const std::vector<Body> &bodies,
                                     Visit &visit)
{
  struct Entry
  {
    float x, radius;
    std::size_t index;
  };

  std::vector<Entry> order;
  order.reserve(bodies.size());
  for (std::size_t i = 0; i < bodies.size(); ++i)
  {
    const Body &body = bodies[i];
    if (!std::isfinite(body.position.x) || !std::isfinite(body.position.y) ||
        !std::isfinite(body.radius) || body.radius < 0)
    {
      allPairs(bodies, visit);
      return {};
    }
    order.push_back({body.position.x, body.radius, i});
  }
  std::ranges::sort(order, {}, &Entry::x);

  // Allow a few full scans, then budget for ordinary spiral density.
  constexpr std::size_t row_allowance = 192;
  std::size_t credit = 8 * order.size();
  for (std::size_t k = 0; k < order.size(); ++k)
  {
    const Entry &a = order[k];
    const float diameter = a.radius + a.radius;

    // The larger radius covers both bodies within one diameter.
    // For equal radii only the forward scan owns the pair.
    std::size_t right = k + 1;
    for (; right < order.size() && inReach(order[right].x - a.x, diameter);
         ++right)
    {
      const Entry &b = order[right];
      if (b.radius <= a.radius)
        visit(std::min(a.index, b.index), std::max(a.index, b.index));
    }
    std::size_t left = k;
    for (; left > 0 && inReach(order[left - 1].x - a.x, diameter); --left)
    {
      const Entry &b = order[left - 1];
      if (b.radius < a.radius)
        visit(std::min(a.index, b.index), std::max(a.index, b.index));
    }

    // Count both terminating misses when present. Switch only between rows.
    const auto checks =
        right - left - 1 + (left != 0) + (right != order.size());
    constexpr auto limit = std::numeric_limits<std::size_t>::max();
    credit = std::min(credit, limit - row_allowance) + row_allowance;
    if (checks > credit)
    {
      if (k + 1 == order.size())
        return {};
      std::vector<unsigned char> done(order.size());
      for (std::size_t j = 0; j <= k; ++j)
        done[order[j].index] = 1;
      return done;
    }
    credit -= checks;
  }
  return {};
}
} // namespace detail

template <typename Visit>
void sweep(const std::vector<Body> &bodies, Visit visit)
{
  const auto done = detail::sweepRows(bodies, visit);
  if (done.empty())
    return;

  // A completed row owns the pair only if its radius is at least as large.
  // On a tie the earlier row has already visited the pair.
  detail::Hierarchy(bodies).search(
      [&](std::size_t i, std::size_t j)
      {
        if ((done[i] && bodies[i].radius >= bodies[j].radius) ||
            (done[j] && bodies[j].radius >= bodies[i].radius))
          return;
        visit(i, j);
      });
}
} // namespace CollisionPairs

#endif
