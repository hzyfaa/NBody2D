#ifndef INTERACTION_CONTROLLER_H
#define INTERACTION_CONTROLLER_H

#include "BodyPanel.h"
#include "Camera.h"
#include "Simulation.h"

#include <SFML/Graphics.hpp>
#include <cstddef>
#include <optional>

// Turns input events into camera, selection, launch and edit state.
class InteractionController
{
public:
  InteractionController(sf::Vector2u t_size, Simulation &t_simulation)
      : simulation(t_simulation), camera(Vec2(t_size.x, t_size.y)),
        body_panel(t_size)
  {
  }

  void resetCamera();
  void updateTracking();
  void handleEvent(const sf::Event &event);
  [[nodiscard]] bool editingBody() const { return body_panel.isOpen(); }
  [[nodiscard]] const Body *selectedBody() const;
  [[nodiscard]] const Camera &view() const { return camera; }
  [[nodiscard]] const BodyPanel &panel() const { return body_panel; }
  [[nodiscard]] const std::optional<Vec2> &launchStart() const
  {
    return drag_start;
  }
  [[nodiscard]] bool isTracking() const { return tracking; }

private:
  Simulation &simulation;
  Camera camera;
  BodyPanel body_panel;
  std::optional<Vec2> drag_start;
  std::optional<Vec2> pan_anchor;
  bool left_shift = false;
  bool right_shift = false;
  std::optional<std::size_t> selected_index;
  bool tracking = false;

  void handleKey(sf::Keyboard::Key key);
  void handleWheel(const sf::Event::MouseWheelScrollEvent &wheel);
  void handleMouseButton(const sf::Event::MouseButtonEvent &button,
                         bool pressed);
  void handlePanButton(Vec2 cursor, bool pressed);
  void handleLaunchButton(Vec2 cursor, bool pressed);
  void selectBodyAt(Vec2 cursor);
};

#endif
