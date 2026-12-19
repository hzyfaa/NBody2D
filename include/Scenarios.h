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
} // namespace Scenarios

#endif
