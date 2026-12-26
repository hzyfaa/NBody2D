#include "Simulation.h"

#include "CollisionSolver.h"
#include "Quad.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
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
}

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
}

void Simulation::updateVelocities()
{
  for (Body &body : bodies)
  {
    body.updateVelocity(dt);
  }
}

void Simulation::handleCollisions(const WorkExecutor &executor)
{
  // A moved source changes gravity even for bodies outside its cluster.
  if (resolveContacts(bodies, position_correction, response_coefficient,
                      executor))
    acceleration_body_count = 0;
}
