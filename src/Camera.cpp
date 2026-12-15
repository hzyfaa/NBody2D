#include "Camera.h"

#include <algorithm>
#include <cmath>

Vec2 Camera::worldToScreen(Vec2 world_pos) const
{
  const Vec2 offset = (world_pos - world_center) * pixels_per_unit;
  return {screen_center.x + offset.x, screen_center.y - offset.y};
}

Vec2 Camera::screenToWorld(Vec2 screen_pos) const
{
  const Vec2 offset = screen_pos - screen_center;
  return world_center + Vec2(offset.x, -offset.y) / pixels_per_unit;
}

void Camera::reset()
{
  world_center = {};
  pixels_per_unit = 1.0f;
}

void Camera::panTo(Vec2 world_anchor, Vec2 cursor)
{
  world_center += world_anchor - screenToWorld(cursor);
}

void Camera::zoomAt(Vec2 cursor, float delta)
{
  if (!std::isfinite(delta) || delta == 0.0f)
    return;

  // Four wheel ticks double the scale. Clamp before exponentiation.
  const float level = std::log2(pixels_per_unit) + delta / 4.0f;
  const float next_scale = std::exp2(std::clamp(level, -2.0f, 4.0f));
  if (next_scale == pixels_per_unit)
    return;

  const Vec2 anchor = screenToWorld(cursor);
  pixels_per_unit = next_scale;
  panTo(anchor, cursor);
}
