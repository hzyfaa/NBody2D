#include "Quadtree.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

// Stop runaway vector growth before the CTest timeout, even in Release.
void *operator new(std::size_t size)
{
  if (size > 1024 * 1024)
    throw std::bad_alloc();
  if (void *memory = std::malloc(size ? size : 1))
    return memory;
  throw std::bad_alloc();
}

void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }

namespace
{
void check(bool passed, const char *message)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

void checkInsertion(Quadtree &tree, const std::vector<Body> &bodies)
{
  tree.clear(Quad::newContaining(bodies));
  float mass = 0.0f;
  for (const Body &body : bodies)
  {
    tree.insert(body.position, body.mass);
    mass += body.mass;
  }
  tree.propagate();
  check(tree.nodes.front().mass == mass, "Incorrect root mass");
  for (const Body &body : bodies)
  {
    const Vec2 a = tree.acceleration(body.position);
    check(std::isfinite(a.x) && std::isfinite(a.y), "Non-finite acceleration");
  }
}
} // namespace

int main()
try
{
  Quadtree tree(0.25f, 0.01f);
  const float low = std::nextafter(1.0f, 2.0f);
  const float high = std::nextafter(low, 2.0f);
  const Body a(2.0f, 1.0f, {low, 0.0f}, {});
  const Body b(3.0f, 1.0f, {high, 0.0f}, {});

  checkInsertion(tree, {a, b});
  check(tree.nodes.size() <= 5, "Kept splitting after x stopped moving");
  // At one ULP, mass / (distance squared + 0.01) rounds to 100 * mass.
  check(std::abs(tree.acceleration(a.position).x - 300.0f) < 0.001f &&
            std::abs(tree.acceleration(b.position).x + 200.0f) < 0.001f,
        "Adjacent positions must attract each other");

  checkInsertion(tree, {b, a, b});
  check(std::abs(tree.acceleration(a.position).x - 600.0f) < 0.001f,
        "Lost a later insertion into the same leaf");

  checkInsertion(tree, {a, b, Body({low, high - low}, {})});
  const Vec2 mixed = tree.acceleration(a.position);
  check(std::abs(mixed.x - 300.0f) < 0.001f &&
            std::abs(mixed.y - 100.0f) < 0.001f,
        "Traversal must continue to the sibling after the shared leaf");

  checkInsertion(tree, {Body({0.0f, low}, {}), Body({0.0f, high}, {})});
  check(tree.nodes.size() <= 5 && tree.acceleration({0.0f, low}).y > 0.0f,
        "Failed to retain adjacent y positions");

  checkInsertion(tree, {a, a});
  check(tree.nodes.size() == 1 && tree.acceleration(a.position) == Vec2(),
        "Coincident bodies should share one leaf without self-force");

  checkInsertion(tree, {Body({-1.0f, 0.0f}, {}), Body({1.0f, 0.0f}, {})});
  check(tree.nodes.size() == 5 && tree.nodes.front().position == Vec2() &&
            tree.acceleration({0.0f, 0.0f}) == Vec2(),
        "Separated bodies should split normally after clear");
}
catch (const std::bad_alloc &)
{
  std::fprintf(stderr, "Quadtree exceeded the test allocation limit\n");
  return EXIT_FAILURE;
}
