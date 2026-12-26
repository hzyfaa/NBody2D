#ifndef QUADTREE_H
#define QUADTREE_H

#include "Body.h"
#include "Node.h"
#include "WorkPartition.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

class Quadtree
{
  static constexpr int ROOT = 0;

  struct Source
  {
    Vec2 position;
    float mass;
  };

  std::unordered_map<std::size_t, std::vector<Source>> buckets;
  void addToBucket(std::size_t node, Source source);

  struct TraversalNode
  {
    Vec2 position;
    float mass;
    float width_sq;
    std::uint32_t subtree_end;
  };

  std::vector<TraversalNode> traversal;
  void appendSubtree(std::size_t node);
  void updateRange(std::span<Body> targets) const;

public:
  Quadtree(const float t_theta_sq, const float t_epsilon_sq)
      : theta_sq(t_theta_sq), epsilon_sq(t_epsilon_sq)
  {
  }

  float theta_sq;
  float epsilon_sq;

  std::vector<Node> nodes;
  std::vector<std::size_t> parents;

  void clear(Quad quad);

  void insert(Vec2 body_position, float body_mass);

  std::size_t subdivide(std::size_t node);

  void propagate();

  Vec2 acceleration(Vec2 position) const;

  void updateAccelerations(std::span<Body> bodies,
                           const WorkExecutor &executor = SerialExecutor{});
};

#endif
