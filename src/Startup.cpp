#include "Startup.h"

#include "Body.h"
#include "Scenarios.h"

#include <optional>
#include <ostream>
#include <span>
#include <string_view>
#include <vector>

namespace
{
struct Preset
{
  std::string_view name;
  std::vector<Body> (*generate)();
};

constexpr Preset presets[] = {
    {"disc", [] { return Scenarios::disc(500, 42); }},
    {"binary", [] { return Scenarios::circularBinary(); }},
    {"cloud", [] { return Scenarios::collapsingCloud(500, 42); }},
    {"encounter", [] { return Scenarios::discEncounter(500, 42); }},
    {"empty", [] { return std::vector<Body>{}; }},
};
} // namespace

std::optional<Simulation> startupSimulation(std::span<const char *const> args,
                                            std::ostream &errors)
{
  if (args.empty())
    return Simulation{};

  if (args.size() == 2 && std::string_view(args[0]) == "--scenario")
  {
    for (const auto &preset : presets)
      if (preset.name == args[1])
        return Simulation{.bodies = preset.generate()};
  }

  errors << "Usage: NBody [--scenario NAME]\nValid scenarios:";
  for (const auto &preset : presets)
    errors << ' ' << preset.name;
  errors << '\n';
  return std::nullopt;
}
