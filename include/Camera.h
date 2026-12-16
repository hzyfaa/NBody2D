#ifndef CAMERA_H
#define CAMERA_H

#include "Vec2.h"

class Camera
{
public:
  explicit Camera(Vec2 t_screen_size) : screen_center(t_screen_size * 0.5f) {}

  [[nodiscard]] float scale() const { return pixels_per_unit; }
  [[nodiscard]] Vec2 worldToScreen(Vec2 world_pos) const;
  [[nodiscard]] Vec2 screenToWorld(Vec2 screen_pos) const;
  void reset();
  void centerOn(Vec2 world_pos) { world_center = world_pos; }
  void panTo(Vec2 world_anchor, Vec2 cursor);
  void zoomAt(Vec2 cursor, float delta);

private:
  Vec2 screen_center;
  Vec2 world_center;
  float pixels_per_unit = 1.0f;
};

#endif
