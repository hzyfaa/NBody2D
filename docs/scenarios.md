# Starting scenes

See the [README](../README.md#starting-scenes) for the command line names.

## C++ generators

You can construct a simulation with any of these initial states.

```cpp
#include "Simulation.h"

Simulation spiral{Scenarios::spiral(500, 42, 5, 0.4f)};
Simulation disc{Scenarios::disc(500, 42)};
Simulation binary{Scenarios::circularBinary()};
Simulation cloud{Scenarios::collapsingCloud(500, 42)};
Simulation encounter{Scenarios::discEncounter(500, 42)};
Simulation empty{.bodies = {}};
```

Randomized generators take a total body count and a 32-bit seed. Each call
starts its own random sequence. Identical inputs reproduce the same ordered
bodies on the same build.

Generator counts must be positive and fit in a body vector. Invalid
arguments throw `std::invalid_argument`.

## Spiral and disc

The count includes the stationary center. A count of one creates only the
center. Orbiters can overlap each other at startup. Neither generator places
an orbiter inside the center.

### Spiral

- It defaults to five arms and a tightness of 0.4.
- Orbiters start at distances from 30 to 180.
- Their tangential speed is `0.7 * sqrt(central_mass / distance)`.
- Arms must be positive.
- Tightness must yield finite angles.

### Disc

Angle and squared distance are sampled independently. This gives uniform
area between radius 27 and the outer radius.

The default outer radius is `sqrt(27² + 25 * (count - 1))`. An explicit
radius must exceed 27, and its square must fit in a finite float.

Orbiters are ordered by distance and rotate opposite to the spiral. Each
speed is `sqrt(enclosed_mass / distance)`. The running total includes the
orbiter's own mass.

## Circular binary

`circularBinary(separation, epsilon)` places two bodies of mass 1,000,000
and radius 20 on opposite sides of the origin. They orbit their common
center of mass with equal and opposite velocities.

Each initial speed is
`sqrt(mass * (separation / 2) / (separation² + epsilon²))`.

- Separation defaults to 120 and must exceed 40.
- Epsilon is the gravity softening. It must be nonnegative and should match
  the simulation's value (default 0.1).
- `(separation² + epsilon²) * separation` must fit in a finite float.

## Collapsing cloud

Each body has mass 100, radius 1 and zero initial velocity. There is no
central mass.

Positions are sampled uniformly by area inside radius `5 * sqrt(count)`.
Positions that touch or overlap an earlier body are rejected. The generator
throws `std::runtime_error` if it cannot place a body in 64 attempts.

## Two-disc encounter

Use at least four bodies. The left disc comes first and gets the extra body
for odd counts. Both use the disc generator above, with seeds `seed` and
`seed + 1` (wrapping at 32 bits).

Orbiters in the same disc can overlap initially. The common outer radius is
`R = sqrt(60² + 25 * (left_count - 1))`.

The centers start at `(-1.5R, 0.75R)` and `(1.5R, -0.75R)`. Each disc moves
toward the other along the x-axis at `sqrt(1,000,000 / R)` and keeps its
internal rotation.
