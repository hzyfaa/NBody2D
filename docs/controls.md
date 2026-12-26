# Controls

## Launching

- Drag with the left mouse button to preview a launch.
- Release the button to spawn the body.
- The drag vector in world coordinates sets its velocity.
- The starting point stays fixed in the simulation if you move, zoom or
  reset the camera during the drag.
- You can spawn bodies while paused.

Press **B** to set the mass and radius of future launches. Both start at 1.
Existing bodies stay unchanged.

## Selecting

- Hold **Shift** and left-click a body to select it.
- A cyan ring follows the selected body.
- The readout shows mass, radius, position and velocity in simulation units.
- Press **Escape** or Shift-click empty space to clear the selection. This
  also stops tracking.
- **Escape** leaves the view and any pan or launch drag unchanged.
- You can select and clear while paused.

## Editing

Press **E** to edit the selected body. Without a selection, **E** does
nothing. The selection and launch settings stay intact.

| Value | Accepted range |
| --- | --- |
| Mass | 0.01 to 1,000,000 |
| Radius | 0.1 to 100 |
| Position x and y | −1,000,000 to 1,000,000 |
| Velocity x and y | −1,000,000 to 1,000,000 |

Motion can carry a value outside its range. You can leave such a value
unchanged.

### Using a panel

These rules apply to both the **B** and **E** panels.

- Opening a panel pauses the simulation and cancels any drag.
- Click a field, or use **Tab** and **Shift+Tab**, to switch fields.
- Type to replace the highlighted number.
- **Apply** or **Enter** saves the changes.
- **Cancel** or **Escape** discards them.
- One invalid field blocks the entire edit.
- Closing the panel restores the previous pause state.
- Switching away from the window keeps the draft open.

Edits appear immediately. If bodies then overlap, the simulation handles the
contact on the next physics step.

## Camera

- Scroll up or down to zoom around the cursor, from ¼× to 16×.
- Drag with the right mouse button to move the scene with the cursor.
  Pressing the button stops tracking.
- Press **R** to return to the origin at 1× zoom. This ends a pan and stops
  tracking.
- All camera controls work while paused.

### Following a body

**T** and **F** need a selection. Both also work on offscreen bodies.

- **T** ends a pan and keeps the selected body centered at the current zoom.
- Press **T** again to stop tracking and leave the view in place.
- While tracking, Shift-click another body to follow it instead.
- While tracking, zoom centers on the tracked body.
- Tracking continues through single steps, edits and launches.
- **F** centers the selected body once. It ends a pan and stops tracking.

## Time and focus

- Press **Space** to pause or resume.
- Press **.** (period) while paused to advance one physics step (1/60 s).

Losing window focus cancels a pending launch and ends any pan. It keeps the
selection, tracking and zoom.
