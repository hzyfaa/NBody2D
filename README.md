# NBody2D

An interactive 2D gravity simulation written in C++20 with SFML.

![demo](https://github.com/user-attachments/assets/4f4e8fec-2629-4c4c-adc3-06545ae2ecf2)

## Features

- **Hundreds of bodies at once.** Barnes-Hut approximates distant groups.
- **Steady motion.** Velocity Verlet advances the simulation in fixed steps.
- **Collisions.** Touching bodies push apart and bounce.
- **Hands-on control.** Launch, inspect and edit bodies while it runs.
- **Camera tools.** Pan, zoom and follow a body.
- **Repeatable scenes.** Seeded starting scenes set up the same experiment.

## Quick start

### Windows download

1. Open the latest successful run on the
   [Actions page](https://github.com/hzyfaa/NBody2D/actions/workflows/ci.yml?query=branch%3Amain).
2. Download the `NBody-windows-x64` artifact and extract it.
3. Run `NBody.exe`.

Downloading needs a GitHub account, and artifacts expire after a while.
The program is unsigned, so Windows SmartScreen may show a warning.

### Build from source

You need CMake 3.28 or later, Git and a C++20 compiler with `<format>`.
The first configure needs an internet connection to fetch SFML 2.6.

```
git clone https://github.com/hzyfaa/NBody2D.git
cd NBody2D
```

**macOS.** Install Apple's command line tools (`xcode-select --install`)
and CMake.

**Ubuntu.** Install the compiler and SFML's dependencies.

```
sudo apt-get update
sudo apt-get install build-essential cmake git libx11-dev libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev libfreetype-dev
```

Then build and run on macOS or Linux.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/NBody
```

**Windows.** Install Visual Studio 2022 with the **Desktop development with
C++** workload, CMake and Git.

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\bin\Release\NBody.exe
```

## Starting scenes

The program starts with a 500-body spiral. Pick another scene by name.

```
./build/bin/NBody --scenario disc
```

On Windows, use `build\bin\Release\NBody.exe`, or `.\NBody.exe` for the
download.

| Name | Scene |
| --- | --- |
| *(no option)* | 500-body spiral |
| `disc` | 500-body rotating disc |
| `binary` | Two equal masses in a circular orbit |
| `cloud` | 500 bodies collapsing from rest |
| `encounter` | Two approaching discs with 250 bodies each |
| `empty` | No bodies, ready for your first launch |

Randomized scenes use seed 42. Invalid arguments print the valid names and
exit with an error before the window opens.

## Controls

| Action | Input |
| --- | --- |
| Launch a body | Left-drag and release |
| Set launch mass and radius | B |
| Select a body / clear the selection | Shift-click / Escape |
| Edit the selected body | E |
| Track / center the selected body | T / F |
| Pan / zoom / reset the view | Right-drag / scroll / R |
| Pause / advance one step | Space / . |

The [controls guide](docs/controls.md) covers every rule.

## How it works

**Gravity.** A quadtree groups the bodies. Barnes-Hut treats a distant group
as a single mass, with an opening angle (theta) of 0.5.

**Integration.** Velocity Verlet moves every body in fixed steps of 1/60 of
a second.

**Collisions.** Touching bodies are grouped into clusters. Each cluster is
separated, then solved for bounce impulses. Independent clusters can run in
parallel.

## Tests

After building, run this on macOS or Linux.

```
ctest --test-dir build --output-on-failure
```

On Windows, run this instead.

```bat
ctest --test-dir build -C Release --output-on-failure
```

Each test has a 5 second limit. For Debug, sanitizer or slow machines, set a
longer one when configuring, for example `-DNBODY_TEST_TIMEOUT=300`.

| System | Tested in CI with |
| --- | --- |
| Windows x64 (Windows Server 2022 runner) | Visual Studio 2022, MSVC 19.44 |
| Ubuntu 24.04 x64 | GCC 13.3 |
| macOS 15 arm64 | Apple Clang 17 |

CI builds and runs the automated tests. It does not open the window or check
keyboard and mouse input.

## Known limitations

- Dense clusters can stay overlapped, lose bounces or stall.
- Very small overlap corrections or velocity changes can round away.
- The Barnes-Hut force on an individual body can have a large relative error.
- Seeded scenes and long runs can differ slightly between systems.

## Guides

- [Controls](docs/controls.md)
- [Starting scenes](docs/scenarios.md)
- [Physics and validation](docs/physics.md)
