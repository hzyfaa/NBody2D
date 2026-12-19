#ifndef SCENARIOS_H
#define SCENARIOS_H

#include "Body.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Scenarios
{
// Count includes the stationary center. Orbiters may overlap each other.
[[nodiscard]] std::vector<Body> spiral(std::size_t count, std::uint32_t seed,
                                       int arms = 5, float tightness = 0.4f);

[[nodiscard]] std::vector<Body>
disc(std::size_t count, std::uint32_t seed,
     std::optional<float> outer_radius = std::nullopt);

// Equal masses. Match epsilon to the simulation's gravity softening.
[[nodiscard]] std::vector<Body> circularBinary(float separation = 120.0f,
                                               float epsilon = 0.1f);

[[nodiscard]] std::vector<Body> collapsingCloud(std::size_t count,
                                                std::uint32_t seed);

// Total count includes both centers and at least one orbiter per disc.
[[nodiscard]] std::vector<Body> discEncounter(std::size_t count,
                                              std::uint32_t seed);
} // namespace Scenarios

#endif
