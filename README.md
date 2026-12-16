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
