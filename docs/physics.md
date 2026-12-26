# Physics and validation

## Update order

Each call to `Simulation::update()` does the following.

1. Resolve contacts.
2. Refresh gravity if the previous calculation cannot be reused.
3. Move the bodies.
4. Calculate gravity at the new positions.
5. Update the velocities.

## Gravity cache

The reuse check compares the mass, position and stored acceleration of every
body in vector order, including the sign of zero. A mismatch refreshes
gravity for **all** bodies, even if the body count stayed the same. Changing
velocity alone leaves gravity valid.

The interactive controls only append bodies. Selection follows a vector
index. Replacing or reordering bodies in C++ can change which body that
index refers to.

## Coincident centers

Two overlapping bodies that share a center have no unique impact direction.
The solver separates them without applying a bounce impulse for that pair.

It separates them along their relative motion when that vector can be
normalized. Otherwise it separates them along the x-axis.

- For an isolated pair, the lower index moves left.
- Within a larger cluster, the heavier body moves left.
- Equal masses use the larger radius, then the lower index.

Corrections from all neighbors add together. Take three identical unit
bodies at rest at the origin. The first default correction gives x positions
of `-0.2`, `0` and `0.2` in vector order.

A single correction can leave overlap, and a small correction can round away
in single precision.

## Validation

After building with tests enabled, run this command. Add `-C Release` on
Windows.

```
ctest --test-dir build -R PhysicsValidation --output-on-failure
```

The test covers 60 simulated seconds. It checks every step and fails if any
pair touches or overlaps at a sampled state.

### Circular orbit

The default binary completes just over ten revolutions. Each body follows a
reference circle of radius 60 with angular speed
`sqrt(1,000,000 / (60 * (120² + epsilon²)))`.

The test compares both bodies with their analytical positions and velocities
at the same simulated time. Radius and position errors are divided by 60,
and velocity error by orbital speed.

| Step | Updates | Max radius error | Max position and velocity errors |
| --- | ---: | ---: | ---: |
| 1/60 s | 3,600 | 2.5e-4 | 1e-2 |
| 1/120 s | 7,200 | 8e-5 | 3e-3 |

Halving the step must reduce peak position error to at most 40% of the
original. Velocity Verlet's second-order accuracy suggests about 25%. The
margin allows for rounding in the single-precision simulation.

### Conservation

The test computes totals in double precision. For separation `r`, gravity
has magnitude `m / (r² + epsilon²)` per unit target mass.

With zero potential at infinity, each pair contributes
`-m1 * m2 * atan(epsilon / r) / epsilon` to the energy. At zero softening
this becomes `-m1 * m2 / r`.

Energy and angular momentum drift are relative to the magnitude of their
initial totals. Linear momentum drift is the change divided by the sum of
initial individual momentum magnitudes. This keeps the binary's zero net
momentum valid.

| System | Theta | Epsilon | Max energy drift | Max linear momentum drift | Max angular momentum drift |
| --- | ---: | --- | ---: | ---: | ---: |
| Binary, both steps | 0.5 | 0.1 | 3e-5 | 1e-6 | 1.5e-5 |
| Three unequal masses | 0 | 0, 0.1, 5 | 2e-4 | 1e-5 | 1.5e-5 |
| Three unequal masses | 0.5 | 0.1, 5 | 4e-4 | 5e-4 | 5e-4 |

The three-body case uses the 1/60 s step and varying pair distances. Strong
softening makes the energy check sensitive to the choice of potential.

Theta zero opens every branch. At theta 0.5, Barnes-Hut can group sources
differently for each target, so forces can lose pairwise symmetry.

## Limits

These error limits cover the collision-free trajectories above. They give no
bound on individual force errors in larger systems, close encounters or
long-term drift. Inelastic collisions can dissipate energy.

- Dense clusters can stay overlapped. The collision solver works to a
  limited effort each step.
- Bounces can be suppressed in those clusters.
- Positions can stall.
- A small velocity change can round away in single precision.
- Seeded scenes and long trajectories can differ between systems, because
  compilers and math libraries round differently.
