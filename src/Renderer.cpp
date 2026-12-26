#include "Renderer.h"

#include "BodyInfoFont.h"
#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <vector>

namespace
{
const sf::Font *bodyFont()
{
  static sf::Font font;
  static const bool loaded =
      font.loadFromMemory(body_info_font, sizeof(body_info_font));
  return loaded ? &font : nullptr;
}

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

std::string Renderer::formatBodyValues(const Body &body)
{
  return std::format("{:.7g}\n{:.7g}\n({:.6g}, {:.6g})\n({:.6g}, {:.6g})",
                     body.mass, body.radius, body.position.x, body.position.y,
                     body.velocity.x, body.velocity.y);
}

void Renderer::draw(sf::RenderWindow &window)
{
  drawBodies(window);
  if (const Body *body = interaction.selectedBody())
    drawSelection(window, *body);
  if (interaction.launchStart())
    drawSpawnPreview(window);
  if (interaction.editingBody())
  {
    if (const auto *font = bodyFont())
      interaction.panel().draw(window, *font);
  }
}

void Renderer::drawBodies(sf::RenderWindow &window)
{
  static const auto strip = makeCircleStrip();
  body_vertices.resize(simulation.bodies.size() * strip.size());
  auto vertex = body_vertices.begin();
  const Camera &camera = interaction.view();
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

void Renderer::drawSelection(sf::RenderWindow &window, const Body &body) const
{
  const sf::FloatRect ring = drawRing(window, body);
  if (!interaction.editingBody())
    drawReadout(window, body, ring);
}

sf::FloatRect Renderer::drawRing(sf::RenderWindow &window,
                                 const Body &body) const
{
  const Camera &camera = interaction.view();
  const Vec2 center = camera.worldToScreen(body.position);
  const float radius = std::max(6.0f, body.radius * camera.scale() + 3.0f);
  sf::CircleShape ring(radius);
  ring.setOrigin(radius, radius);
  ring.setPosition(center.x, center.y);
  ring.setFillColor(sf::Color::Transparent);
  ring.setOutlineColor(sf::Color::Cyan);
  ring.setOutlineThickness(2.0f);
  window.draw(ring);
  return ring.getGlobalBounds();
}

// Moves to the bottom when the top corner would cover the selection ring.
void Renderer::drawReadout(sf::RenderWindow &window, const Body &body,
                           const sf::FloatRect &ring) const
{
  const auto *font = bodyFont();
  if (!font)
    return;

  constexpr unsigned size = 22;
  constexpr float margin = 12.0f;
  sf::RectangleShape panel({420.0f, 154.0f});
  panel.setPosition(margin, margin);
  panel.setFillColor(sf::Color(13, 23, 34, 225));
  if (panel.getGlobalBounds().intersects(ring))
    panel.setPosition(margin, window.getSize().y - panel.getSize().y - margin);

  sf::Text labels("Mass\nRadius\nPosition\nVelocity", *font, size);
  labels.setFillColor(sf::Color(146, 215, 235));
  labels.setPosition(panel.getPosition() + sf::Vector2f(14, 6));
  sf::Text values(formatBodyValues(body), *font, size);
  values.setPosition(labels.getPosition() + sf::Vector2f(100, 0));
  sf::Text shortcuts(interaction.isTracking()
                         ? L"E to edit     Tracking \u00b7 T to stop"
                         : L"E to edit     T to track",
                     *font, 17);
  shortcuts.setFillColor(labels.getFillColor());
  shortcuts.setPosition(panel.getPosition() + sf::Vector2f(14, 124));
  window.draw(panel);
  window.draw(labels);
  window.draw(values);
  window.draw(shortcuts);
}

void Renderer::drawSpawnPreview(sf::RenderWindow &window) const
{
  const Camera &camera = interaction.view();
  const Vec2 start = camera.worldToScreen(*interaction.launchStart());
  const sf::Vector2i drag_end = sf::Mouse::getPosition(window);

  sf::VertexArray line(sf::Lines, 2);
  line[0].position = sf::Vector2f(start.x, start.y);
  line[1].position = sf::Vector2f(drag_end.x, drag_end.y);
  line[0].color = sf::Color::Green;
  line[1].color = sf::Color::Green;

  window.draw(line);

  const float radius = interaction.panel().launchRadius() * camera.scale();
  sf::CircleShape shape(radius);
  shape.setOrigin(radius, radius);
  shape.setPosition(start.x, start.y);
  shape.setFillColor(sf::Color::White);

  window.draw(shape);
}
