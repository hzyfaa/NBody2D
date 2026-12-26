# NBody2D
Interactive 2D N-body simulation built using C++ and SFML

## Demo
![demo](https://github.com/user-attachments/assets/4f4e8fec-2629-4c4c-adc3-06545ae2ecf2)

## Features
- Barnes-Hut algorithm for efficient gravitational force computation
- Velocity Verlet integration for stable and accurate motion
- Collisions
- Interactive body spawning and editing

## Requirements

- CMake 3.28 or later and Git
- A C++20 compiler with `<format>`
- An internet connection for the first configure, which fetches SFML 2.6

| System | Tested in CI with |
| --- | --- |
| Windows x64 (Windows Server 2022 runner) | Visual Studio 2022, MSVC 19.44 |
| Ubuntu 24.04 x64 | GCC 13.3 |
| macOS 15 arm64 | Apple Clang 17 |

CI builds and runs the automated tests. It does not open the window or
check keyboard and mouse input.

## Build and run

Clone the repository.

```
git clone https://github.com/hzyfaa/NBody2D.git
cd NBody2D
```

### macOS and Linux

On macOS, install Apple's command line tools (`xcode-select --install`) and
CMake. On Ubuntu, install the compiler and SFML's dependencies.

```
sudo apt-get update
sudo apt-get install build-essential cmake git libx11-dev libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev libfreetype-dev
```

Then build and run.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/NBody
```

### Windows

Install Visual Studio 2022 with the **Desktop development with C++**
workload, CMake and Git. Then run these commands.

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\bin\Release\NBody.exe
```

### Windows download

To run without building, open the latest successful run on the
[Actions page](https://github.com/hzyfaa/NBody2D/actions/workflows/ci.yml?query=branch%3Amain),
download the `NBody-windows-x64` artifact and extract it. Run `NBody.exe`.
Downloading needs a GitHub account, and artifacts expire after a while.
The program is unsigned, so Windows SmartScreen may show a warning.

## Tests

On macOS and Linux, after building:

```
ctest --test-dir build --output-on-failure
```

On Windows:

```bat
ctest --test-dir build -C Release --output-on-failure
```

Each test has a 5 second limit. For Debug, sanitizer or slow machines, set a
longer one when configuring, for example `-DNBODY_TEST_TIMEOUT=300`.

## Usage

Run the program without arguments to start the 500-body spiral with seed 42.
To choose a different starting scene, use one of these commands. On Windows,
replace `./build/bin/NBody` with `build\bin\Release\NBody.exe`, or with
`.\NBody.exe` for the download.

| Command | Starting scene |
| --- | --- |
| `./build/bin/NBody --scenario disc` | 500-body rotating disc with automatic outer radius |
| `./build/bin/NBody --scenario binary` | Two equal masses in a circular orbit |
| `./build/bin/NBody --scenario cloud` | 500 bodies collapsing from rest |
| `./build/bin/NBody --scenario encounter` | Two approaching discs with 250 bodies each |
| `./build/bin/NBody --scenario empty` | No bodies. Left-drag and release to launch the first one. |

The randomized scenes use seed 42. The spiral is available only by
omitting the option. Invalid arguments print the valid names and exit
with an error before the window opens.

### Controls

- Press **B** to set the mass and radius of future launches. Both start at 1. Existing bodies stay unchanged.
- Hold **Shift** and left-click a body to select it. A cyan ring follows it. The readout shows mass, radius, position and velocity in simulation units.
- Press **E** to edit the selected body. You can change mass, radius, position (x, y) and velocity (x, y). The selection and launch settings stay intact. Without a selection, **E** does nothing.
- Opening either panel pauses the simulation and cancels any drag. Click a field or use **Tab** or **Shift+Tab** to switch fields. Type to replace the highlighted number. Switching away from the window keeps the draft open.
- Mass accepts 0.01 to 1,000,000 and radius accepts 0.1 to 100. Each position or velocity component accepts −1,000,000 to 1,000,000. Values outside that range due to motion can be left unchanged.
- Choose **Apply** (**Enter**) to save the changes or **Cancel** (**Escape**) to discard them. An invalid field blocks the entire edit. Closing the panel restores the previous pause state. Edits appear immediately. If bodies overlap, the simulation handles contact on the next physics step.
- Press **Space** to pause or resume. You can still spawn bodies while paused.
- Press **.** (period) while paused to advance one physics step (1/60 s).
- Press **T** to end a pan and keep the selected body centered at the current zoom. Press **T** again to stop tracking and leave the view in place. While tracking, Shift-click another body to follow it instead. Tracking continues through single steps, edits and launches.
- Press **F** to end a pan or stop tracking and center the selected body once at the current zoom. Both **F** and **T** work on offscreen bodies and do nothing without a selection.
- With the panel closed, press **Escape** or Shift-click empty space to clear the selection and stop tracking. **Escape** leaves the view and any pan or launch drag unchanged. You can select and clear while paused.
- Scroll up or down to zoom around the cursor (¼× to 16×). While tracking, zoom centers on the tracked body.
- Press the right mouse button to stop tracking and drag to move the scene with the cursor.
- Press **R** to end a pan or stop tracking and return to the origin at 1× zoom. All camera controls work while paused.
- Drag with the left mouse button to preview a launch at the configured radius. The starting point stays fixed in the simulation if you move, zoom or reset the camera during the drag.
- Release the left mouse button to spawn the body. The drag vector in world coordinates sets its velocity.
- Losing window focus cancels a pending launch and ends any pan. It preserves selection, tracking and zoom.

## Reproducible scenarios

Construct a new simulation in C++ with any of these initial states.
Randomized generators take a total body count and a 32-bit seed.
Each call starts its own random sequence. Identical inputs reproduce
the same ordered bodies on the same build.

```cpp
#include "Simulation.h"

Simulation spiral{Scenarios::spiral(500, 42, 5, 0.4f)};
Simulation disc{Scenarios::disc(500, 42)};
Simulation binary{Scenarios::circularBinary()};
Simulation cloud{Scenarios::collapsingCloud(500, 42)};
Simulation encounter{Scenarios::discEncounter(500, 42)};
Simulation empty{.bodies = {}};
```

Generator counts must be positive and fit in a body vector. Invalid
arguments throw `std::invalid_argument`.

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

## Simulation updates

Before moving the bodies, `Simulation::update()` resolves contacts and checks
whether it can reuse the previous gravity calculation. It compares the mass,
position and stored acceleration of every body in vector order, including
the sign of zero. A mismatch refreshes gravity for **all** bodies, even if
the body count stayed the same. Changing velocity alone leaves gravity valid.

The interactive controls only append bodies. Selection follows a vector
index, so replacing or reordering bodies in C++ can change which body that
index refers to.

### Coincident centers

When two overlapping bodies share a center, their contact has no unique
impact direction. The solver separates them without applying a bounce
impulse for that pair. It uses relative motion for the separation direction
when it can normalize that vector. Otherwise it separates along the x-axis.

- For an isolated pair, the lower index moves left.
- Within a larger cluster, the heavier body moves left. Equal masses use
  the larger radius, then the lower index to break ties.

Corrections from all neighbors add together. For three identical unit
bodies at rest at the origin, the first default correction gives x positions
of `-0.2`, `0` and `0.2` in vector order. A single correction can leave
overlap, and a small correction can round away in single precision.

## Physics validation

Run `ctest --test-dir build -R PhysicsValidation --output-on-failure` after
building with tests enabled (add `-C Release` on Windows). The test checks every step over 60 simulated
seconds and fails if any pair touches or overlaps at a sampled state.

### Circular orbit

The default binary completes just over ten revolutions. Each body follows
a reference circle of radius 60 with angular speed
`sqrt(1,000,000 / (60 * (120² + epsilon²)))`. The test compares both bodies
with their analytical positions and velocities at the same simulated time.
Radius and position errors are divided by 60, velocity error by orbital speed.

| Step | Updates | Max radius error | Max position and velocity errors |
| --- | ---: | ---: | ---: |
| 1/60 s | 3,600 | 2.5e-4 | 1e-2 |
| 1/120 s | 7,200 | 8e-5 | 3e-3 |

Halving the step must reduce peak position error to at most 40% of the
original. Velocity Verlet's second-order accuracy suggests about 25%.
The margin allows for rounding in the single-precision simulation.

### Conservation

The test computes totals in double precision. For separation `r`, gravity
has magnitude `m / (r² + epsilon²)` per unit target mass. With zero potential
at infinity, each pair contributes `-m1 * m2 * atan(epsilon / r) / epsilon`
to the energy. At zero softening this becomes `-m1 * m2 / r`.

Energy and angular momentum drift are measured relative to the magnitude
of their initial totals. Linear momentum drift is the magnitude of the
change divided by the sum of initial individual momentum magnitudes, so
the binary's zero net momentum is valid.

| System | Theta | Epsilon | Max energy drift | Max linear momentum drift | Max angular momentum drift |
| --- | ---: | --- | ---: | ---: | ---: |
| Binary, both steps | 0.5 | 0.1 | 3e-5 | 1e-6 | 1.5e-5 |
| Three unequal masses | 0 | 0, 0.1, 5 | 2e-4 | 1e-5 | 1.5e-5 |
| Three unequal masses | 0.5 | 0.1, 5 | 4e-4 | 5e-4 | 5e-4 |

The three-body case uses the 1/60 s step and varying pair distances. Strong
softening makes the energy check sensitive to the choice of potential.
Theta zero opens every branch. At theta 0.5, Barnes–Hut can group sources
differently for each target, so forces can lose pairwise symmetry.

These limits cover the specified collision-free trajectories. They give
no bound on individual force errors in larger systems, close encounters
or long-term drift. Inelastic collisions can dissipate energy.

## Known limitations

- Dense clusters can stay overlapped. The collision solver works to a limited
  effort each step, bounces can be suppressed and positions can stall.
- A small overlap correction or velocity change can round away in single
  precision.
- Gravity uses Barnes–Hut with theta 0.5. Total behavior is checked on the
  cases above, but the force on an individual body can have a large relative
  error.
- Seeded scenes and long trajectories can differ slightly between systems,
  because compilers and math libraries round differently.
