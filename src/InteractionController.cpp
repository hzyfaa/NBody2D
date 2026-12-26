#include "InteractionController.h"

#include <cstddef>

void InteractionController::resetCamera()
{
  tracking = false;
  pan_anchor.reset();
  camera.reset();
}

void InteractionController::updateTracking()
{
  if (!tracking)
    return;

  if (const Body *body = selectedBody())
    camera.centerOn(body->position);
  else
  {
    selected_index.reset();
    tracking = false;
  }
}

void InteractionController::handleEvent(const sf::Event &event)
{
  if (event.type == sf::Event::LostFocus)
  {
    left_shift = right_shift = false;
    pan_anchor.reset();
    drag_start.reset();
    return;
  }

  const bool key_event = event.type == sf::Event::KeyPressed ||
                         event.type == sf::Event::KeyReleased;
  const bool pressed = event.type == sf::Event::KeyPressed;
  if (key_event && event.key.code == sf::Keyboard::LShift)
    left_shift = pressed;
  if (key_event && event.key.code == sf::Keyboard::RShift)
    right_shift = pressed;

  if (editingBody())
  {
    body_panel.handleEvent(event, simulation.bodies);
    if (!editingBody())
      updateTracking();
    return;
  }

  if (key_event)
  {
    if (pressed)
      handleKey(event.key.code);
  }
  else if (event.type == sf::Event::MouseMoved)
  {
    if (pan_anchor)
      camera.panTo(*pan_anchor, Vec2(event.mouseMove.x, event.mouseMove.y));
  }
  else if (event.type == sf::Event::MouseWheelScrolled)
    handleWheel(event.mouseWheelScroll);
  else if (event.type == sf::Event::MouseButtonPressed ||
           event.type == sf::Event::MouseButtonReleased)
    handleMouseButton(event.mouseButton,
                      event.type == sf::Event::MouseButtonPressed);
}

void InteractionController::handleKey(sf::Keyboard::Key key)
{
  if (key == sf::Keyboard::B || (key == sf::Keyboard::E && selectedBody()))
  {
    pan_anchor.reset();
    drag_start.reset();
    if (key == sf::Keyboard::B)
      body_panel.showLaunch();
    else
      body_panel.showSelected(*selected_index, *selectedBody());
  }
  else if (key == sf::Keyboard::Escape)
  {
    selected_index.reset();
    tracking = false;
  }
  else if (key == sf::Keyboard::T && selectedBody())
  {
    pan_anchor.reset();
    tracking = !tracking;
    updateTracking();
  }
  else if (key == sf::Keyboard::F)
  {
    if (const Body *body = selectedBody())
    {
      tracking = false;
      pan_anchor.reset();
      camera.centerOn(body->position);
    }
  }
}

void InteractionController::handleWheel(
    const sf::Event::MouseWheelScrollEvent &wheel)
{
  if (wheel.wheel == sf::Mouse::VerticalWheel)
  {
    camera.zoomAt(Vec2(wheel.x, wheel.y), wheel.delta);
    updateTracking();
  }
}

void InteractionController::handleMouseButton(
    const sf::Event::MouseButtonEvent &button, bool pressed)
{
  const Vec2 cursor(button.x, button.y);
  if (button.button == sf::Mouse::Right)
    handlePanButton(cursor, pressed);
  else if (button.button == sf::Mouse::Left)
    handleLaunchButton(cursor, pressed);
}

void InteractionController::handlePanButton(Vec2 cursor, bool pressed)
{
  if (pressed)
  {
    tracking = false;
    pan_anchor = camera.screenToWorld(cursor);
  }
  else if (pan_anchor)
  {
    camera.panTo(*pan_anchor, cursor);
    pan_anchor.reset();
  }
}

// Shift selects. A plain drag launches a body on release.
void InteractionController::handleLaunchButton(Vec2 cursor, bool pressed)
{
  if (pressed)
  {
    if (left_shift || right_shift)
    {
      drag_start.reset();
      selectBodyAt(cursor);
      updateTracking();
    }
    else
      drag_start = camera.screenToWorld(cursor);
  }
  else if (drag_start)
  {
    const Vec2 position = camera.screenToWorld(cursor);
    simulation.bodies.emplace_back(body_panel.launchMass(),
                                   body_panel.launchRadius(), *drag_start,
                                   position - *drag_start);
    drag_start.reset();
  }
}

void InteractionController::selectBodyAt(Vec2 cursor)
{
  constexpr float pick_radius = 5.0f;
  float best_distance_sq = pick_radius * pick_radius;
  bool direct_hit = false;
  selected_index.reset();
  for (std::size_t i = 0; i < simulation.bodies.size(); ++i)
  {
    const Body &body = simulation.bodies[i];
    const float radius = body.radius * camera.scale();
    const float distance_sq =
        (camera.worldToScreen(body.position) - cursor).mag_sq();
    const bool inside = distance_sq <= radius * radius;
    // Prefer a disk under the cursor, then the nearest center, then draw order.
    if (direct_hit && !inside)
      continue;
    if ((inside && !direct_hit) || distance_sq <= best_distance_sq)
    {
      selected_index = i;
      best_distance_sq = distance_sq;
      direct_hit = inside;
    }
  }
}

const Body *InteractionController::selectedBody() const
{
  // Spawning can reallocate the vector, but existing indices stay in order.
  if (!selected_index || *selected_index >= simulation.bodies.size())
    return nullptr;
  return &simulation.bodies[*selected_index];
}
