#ifndef COLLISION_PAIRS_H
#define COLLISION_PAIRS_H

#include "Body.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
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

template <typename Visit>
void sweep(const std::vector<Body> &bodies, Visit visit)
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
    if (!std::isfinite(body.position.x) || !std::isfinite(body.radius))
      return allPairs(bodies, visit);
    order.push_back({body.position.x, body.radius, i});
  }
  std::ranges::sort(order, {}, &Entry::x);

  for (std::size_t k = 0; k < order.size(); ++k)
  {
    const Entry &a = order[k];
    const auto inReach = [&](const Entry &b)
    {
      const float dx = b.x - a.x;
      // Match magnitude's rounding even when squaring dx underflows.
      return std::sqrt(dx * dx) < a.radius + a.radius;
    };

    // The larger radius covers both bodies within one diameter.
    // For equal radii only the forward scan owns the pair.
    for (std::size_t j = k + 1; j < order.size() && inReach(order[j]); ++j)
    {
      const Entry &b = order[j];
      if (b.radius <= a.radius)
        visit(std::min(a.index, b.index), std::max(a.index, b.index));
    }
    for (std::size_t j = k; j > 0 && inReach(order[j - 1]); --j)
    {
      const Entry &b = order[j - 1];
      if (b.radius < a.radius)
        visit(std::min(a.index, b.index), std::max(a.index, b.index));
    }
  }
}
} // namespace CollisionPairs

#endif
