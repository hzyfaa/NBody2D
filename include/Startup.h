#ifndef STARTUP_H
#define STARTUP_H

#include "Simulation.h"

#include <iosfwd>
#include <optional>
#include <span>

// Arguments exclude the executable name.
[[nodiscard]] std::optional<Simulation>
startupSimulation(std::span<const char *const> args, std::ostream &errors);

#endif
