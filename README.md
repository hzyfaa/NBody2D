# NBody2D
Interactive 2D N-body simulation built using C++ and SFML

## Demo
![demo](https://github.com/user-attachments/assets/4f4e8fec-2629-4c4c-adc3-06545ae2ecf2)

## Features
- Barnes-Hut algorithm for efficient gravitational force computation
- Velocity Verlet integration for stable and accurate motion
- Collisions
- Interactive body spawning

## Requirements
- C++20 with `<format>`
- SFML 2.6.x (fetched via CMake)
- CMake 3.28 or later

## Installation

1. Clone repo

    ```
    git clone https://github.com/hzyfaa/NBody2D.git
    cd Nbody2D
    ```
2. Create build directory

    ```
    cmake -B build -S .
    ```
    
3. Build project

    ```
    cmake --build build
    ```
    
4. Run

    ```
    ./build/bin/NBody
    ```

## Usage
- Press **Space** to pause or resume. You can still spawn bodies while paused.
- Press **.** (period) while paused to advance one physics step (1/60 s).
- Hold **Shift** and left-click a body to select it. A cyan ring follows the body.
- Press **Escape** or Shift-click empty space to clear the selection. **Escape** leaves the camera and any pan or launch drag unchanged. You can select and clear while paused.
- The read-only panel shows the selected body's mass, radius, position (x, y) and velocity (x, y) in simulation units. While paused, the values stay fixed through camera changes and update on each single step.
- Scroll up or down to zoom around the cursor (¼× to 16×).
- Drag with the right mouse button to move the scene with the cursor.
- Press **F** to end a pan and center the selected body once at the current zoom, even if it's offscreen. Without a selection, **F** does nothing.
- Press **R** to end a pan and return to the origin at 1× zoom. All camera controls work while paused.
- Drag with the left mouse button to preview a launch. The starting point stays fixed in the simulation if you move, zoom or reset the camera during the drag.
- Release the left mouse button to spawn the body. The drag vector in world coordinates sets its velocity.
- Losing window focus cancels a pending launch and ends any pan. Your selection, camera position and zoom stay unchanged.

## Reproducible scenarios

The app starts with a 500-body spiral using seed 42. Construct a new
simulation in C++ with any of these initial states. Randomized generators
take a total body count and a 32-bit seed. Each call starts its own random
sequence. Identical inputs reproduce the same ordered bodies on the same
build.

```cpp
#include "Simulation.h"

Simulation spiral{Scenarios::spiral(500, 42, 5, 0.4f)};
Simulation disc{Scenarios::disc(500, 42, 120.0f)};
Simulation binary{Scenarios::circularBinary()};
Simulation cloud{Scenarios::collapsingCloud(500, 42)};
Simulation encounter{Scenarios::discEncounter(500, 42)};
```

Counts must be positive and fit in a body vector. Invalid arguments throw
`std::invalid_argument`.

### Spiral and disc

The count includes the stationary center. A count of one creates only the
center. Orbiters can overlap each other at startup. Neither generator
places an orbiter inside the center.

- The spiral defaults to five arms and a tightness of 0.4. It places
  orbiters at distances from 30 to 180 with tangential speed
  `0.7 * sqrt(central_mass / distance)`.
- The disc samples angle and squared distance independently for uniform
  area between radius 27 and the outer radius. The default outer radius is
  `sqrt(27² + 25 * (count - 1))`. Orbiters are ordered by distance and
  rotate opposite to the spiral at `sqrt(enclosed_mass / distance)`,
  including their own mass in the running total.

Spiral arms must be positive and tightness must yield finite angles. An
explicit disc radius must exceed 27 and its square must fit in a finite float.

### Circular binary

`circularBinary(separation, epsilon)` places two bodies of mass 1,000,000
and radius 20 on opposite sides of the origin. They orbit their common
center of mass with equal and opposite velocities. Each initial speed is
`sqrt(mass * (separation / 2) / (separation² + epsilon²))`.

Separation defaults to 120 and must exceed 40. Use the same nonnegative
softening as the simulation (default 0.1). The gravity denominator
`(separation² + epsilon²) * separation` must fit in a finite float.

### Collapsing cloud

Each body has mass 100, radius 1 and zero initial velocity. There is no
central mass. The generator samples positions uniformly by area inside
radius `5 * sqrt(count)`, rejecting positions that touch or overlap a
previous body. It throws `std::runtime_error` if it cannot place a body
in 64 attempts.

### Two-disc encounter

Use at least four bodies. The left disc comes first and gets the extra
body for odd counts. Both discs use the disc generator above, with seeds
`seed` and `seed + 1` (wrapping at 32 bits). Orbiters in the same disc
can overlap initially.

The common outer radius is `R = sqrt(60² + 25 * (left_count - 1))`.
The centers start at `(-1.5R, 0.75R)` and `(1.5R, -0.75R)`. Each disc
moves toward the other along the x-axis at `sqrt(1,000,000 / R)` while
retaining its internal rotation.
