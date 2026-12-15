#include "Renderer.h"

#include <cstddef>
#include <vector>

namespace
{
std::vector<sf::Vector2f> makeCircleStrip()
{
  const sf::CircleShape circle(1.0f);
  const std::size_t count = circle.getPointCount();
  std::vector<sf::Vector2f> strip;
  strip.reserve(count + 2);

  // Alternate sides of the rim. Repeated ends make the joins zero-area.
  strip.push_back(circle.getPoint(0));
  for (std::size_t i = 0; i < count; ++i)
    strip.push_back(circle.getPoint(i % 2 == 0 ? i / 2 : count - 1 - i / 2));
  strip.push_back(strip.back());
  return strip;
}
} // namespace

void Renderer::resetCamera()
{
  pan_anchor.reset();
  camera.reset();
}

void Renderer::handleMouseEvent(const sf::Event &event)
{
  if (event.type == sf::Event::LostFocus)
  {
    pan_anchor.reset();
    return;
  }

  if (event.type == sf::Event::MouseMoved)
  {
    if (pan_anchor)
      camera.panTo(*pan_anchor, Vec2(event.mouseMove.x, event.mouseMove.y));
    return;
  }

  if (event.type == sf::Event::MouseWheelScrolled)
  {
    const auto &wheel = event.mouseWheelScroll;
    if (wheel.wheel == sf::Mouse::VerticalWheel)
      camera.zoomAt(Vec2(wheel.x, wheel.y), wheel.delta);
    return;
  }

  if (event.type != sf::Event::MouseButtonPressed &&
      event.type != sf::Event::MouseButtonReleased)
    return;
  const auto &button = event.mouseButton;
  const Vec2 cursor(button.x, button.y);
  if (button.button == sf::Mouse::Right)
  {
    if (event.type == sf::Event::MouseButtonPressed)
      pan_anchor = camera.screenToWorld(cursor);
    else if (pan_anchor)
    {
      camera.panTo(*pan_anchor, cursor);
      pan_anchor.reset();
    }
    return;
  }

  if (button.button != sf::Mouse::Left)
    return;

  const Vec2 position = camera.screenToWorld(cursor);
  if (event.type == sf::Event::MouseButtonPressed)
    drag_start = position;
  else if (drag_start)
  {
    simulation.bodies.emplace_back(*drag_start, position - *drag_start);
    drag_start.reset();
  }
}

void Renderer::update(sf::RenderWindow &window)
{
  drawBodies(window);
  if (drag_start)
    drawSpawnPreview(window);
}

void Renderer::drawBodies(sf::RenderWindow &window)
{
  static const auto strip = makeCircleStrip();
  body_vertices.resize(simulation.bodies.size() * strip.size());
  auto vertex = body_vertices.begin();
  for (const auto &body : simulation.bodies)
  {
    const Vec2 center = camera.worldToScreen(body.position);
    const float radius = body.radius * camera.scale();
    const sf::Vector2f origin(center.x - radius, center.y - radius);
    for (const auto &point : strip)
    {
      vertex->position = origin + point * radius;
      ++vertex;
    }
  }
  window.draw(body_vertices.data(), body_vertices.size(), sf::TriangleStrip);
}

void Renderer::drawSpawnPreview(sf::RenderWindow &window) const
{
  const Vec2 start = camera.worldToScreen(*drag_start);
  const sf::Vector2i drag_end = sf::Mouse::getPosition(window);

  sf::VertexArray line(sf::Lines, 2);
  line[0].position = sf::Vector2f(start.x, start.y);
  line[1].position = sf::Vector2f(drag_end.x, drag_end.y);
  line[0].color = sf::Color::Green;
  line[1].color = sf::Color::Green;

  window.draw(line);

  const float radius = camera.scale();
  sf::CircleShape shape(radius);
  shape.setOrigin(radius, radius);
  shape.setPosition(start.x, start.y);
  shape.setFillColor(sf::Color::White);

  window.draw(shape);
}
