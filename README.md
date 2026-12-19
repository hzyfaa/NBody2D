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

The app starts with a 500-body spiral using seed 42. To construct another
initial state in C++, pass the count and a 32-bit seed to a generator.
Each call starts its own random sequence. Identical inputs reproduce the
same ordered bodies on the same build.

```cpp
#include "Simulation.h"

Simulation spiral{Scenarios::spiral(500, 42, 5, 0.4f)};
Simulation disc{Scenarios::disc(500, 42, 120.0f)};
```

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

Both generators throw `std::invalid_argument` for a zero count or a count
above the body vector's maximum size. Spiral arms must be positive and
tightness must yield finite angles. An explicit disc radius must exceed
27 and its square must fit in a finite float.
