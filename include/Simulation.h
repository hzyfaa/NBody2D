#ifndef SIMULATION_H
#define SIMULATION_H

#include "Body.h"
#include "Quadtree.h"
#include "Scenarios.h"
#include "WorkPartition.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

class Simulation
{
public:
  std::vector<Body> bodies = Scenarios::spiral(500, 42);
  float dt = 1.0f / 60.0f;
  float theta = 0.5f;
  float epsilon = 0.1f;
  float position_correction = 0.1f;
  float response_coefficient = 0.90f;
  Quadtree qtree = Quadtree(theta * theta, epsilon *epsilon);
  std::size_t acceleration_body_count = 0;
  using GravityState = std::array<std::uint32_t, 5>;
  std::vector<GravityState> acceleration_state{};

  void update(const WorkExecutor &executor = SerialExecutor{});
  void updatePositions();
  void attract(const WorkExecutor &executor = SerialExecutor{});
  void updateVelocities();
  void handleCollisions(const WorkExecutor &executor = SerialExecutor{});
};

#endif
