#include "Quadtree.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
bool checkChildren()
{
  const Quad parent({3.0f, -5.0f}, 8.0f);
  const auto children = parent.subdivide();
  const std::array centers = {Vec2{1.0f, -7.0f}, Vec2{5.0f, -7.0f},
                              Vec2{1.0f, -3.0f}, Vec2{5.0f, -3.0f}};
  for (int i = 0; i < 4; ++i)
  {
    if (children[i].size != 4.0f || children[i].center != centers[i] ||
        parent.findQuad(centers[i]) != i)
    {
      std::fprintf(stderr, "Unexpected geometry or routing for child %d\n", i);
      return false;
    }
  }
  return true;
}

bool checkAcceleration()
{
  const std::vector<Body> bodies = {
      Body({-4.0f, 0.0f}, {}), Body({1.0f, 0.0f}, {}), Body({4.0f, 0.0f}, {})};
  Quadtree tree(0.25f, 0.01f);
  tree.clear(Quad::newContaining(bodies));
  for (const Body &body : bodies)
    tree.insert(body.position, body.mass);
  tree.propagate();

  // The split at x = 2 resolves the two unit masses 5 and 8 units to the right.
  const double epsilon_sq = tree.epsilon_sq;
  const double direct = 1.0 / (5 * 5 + epsilon_sq) + 1.0 / (8 * 8 + epsilon_sq);
  const Vec2 a = tree.acceleration(bodies.front().position);
  if (std::abs(a.x - direct) < 1e-7 && a.y == 0.0f)
    return true;

  std::fprintf(stderr, "Expected (%g, 0), got (%g, %g)\n", direct, a.x, a.y);
  return false;
}
} // namespace

int main()
{
  const bool geometry = checkChildren();
  const bool acceleration = checkAcceleration();
  return geometry && acceleration ? EXIT_SUCCESS : EXIT_FAILURE;
}
