#include "Camera.h"
#include "Renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace
{
void check(bool passed, const char *name)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s failed\n", name);
    std::exit(EXIT_FAILURE);
  }
}

void checkPoint(Vec2 actual, Vec2 expected, const char *name)
{
  if (std::abs(actual.x - expected.x) < 0.001f &&
      std::abs(actual.y - expected.y) < 0.001f)
    return;
  std::fprintf(stderr, "%s expected (%g, %g), got (%g, %g)\n", name, expected.x,
               expected.y, actual.x, actual.y);
  std::exit(EXIT_FAILURE);
}

void checkConversions()
{
  Camera camera({801, 601});
  checkPoint(camera.worldToScreen({}), {400.5f, 300.5f}, "screen center");
  checkPoint(camera.screenToWorld({0, 0}), {-400.5f, 300.5f}, "top left");

  const Vec2 cursor{630, 121};
  const Vec2 anchor{229.5f, 179.5f};
  camera.zoomAt(cursor, 0.5f);
  check(camera.scale() > 1 && camera.scale() < 2, "fractional tick");
  checkPoint(camera.worldToScreen(anchor), cursor, "fractional zoom anchor");
  camera.zoomAt(cursor, 3.5f);
  checkPoint(camera.worldToScreen({}), {171, 480}, "off-center zoom");
  checkPoint(camera.screenToWorld({650, 161}), {239.5f, 159.5f}, "axes");

  const Vec2 pixel{77, 518};
  const Vec2 world{-21.75f, 103.25f};
  const Vec2 second_anchor = camera.screenToWorld(pixel);
  camera.zoomAt(pixel, -2.5f);
  checkPoint(camera.screenToWorld(pixel), second_anchor, "second anchor");
  checkPoint(camera.screenToWorld(camera.worldToScreen(world)), world,
             "world round trip");
  checkPoint(camera.worldToScreen(camera.screenToWorld(cursor)), cursor,
             "screen round trip");
  camera.zoomAt(pixel, 2.5f);
  camera.zoomAt(cursor, -4);
  checkPoint(camera.worldToScreen({}), {400.5f, 300.5f}, "zoom reversal");
}

void checkLimits()
{
  Camera camera({700, 700});
  const Vec2 cursor{23, 614};
  const Vec2 anchor = camera.screenToWorld(cursor);
  const float large = std::numeric_limits<float>::max();
  camera.zoomAt(cursor, large);
  check(camera.scale() == 16, "maximum zoom");
  checkPoint(camera.worldToScreen(anchor), cursor, "maximum anchor");
  const Vec2 center = camera.screenToWorld({350, 350});
  camera.zoomAt({680, 20}, 1);
  check(camera.screenToWorld({350, 350}) == center, "no drift at maximum");
  camera.zoomAt(cursor, -large);
  check(camera.scale() == 0.25f, "minimum zoom");
  checkPoint(camera.screenToWorld(cursor), anchor, "minimum anchor");
  const Vec2 origin = camera.worldToScreen({});
  camera.zoomAt({680, 20}, -1);
  camera.zoomAt(cursor, 0);
  camera.zoomAt(cursor, std::numeric_limits<float>::quiet_NaN());
  check(camera.worldToScreen({}) == origin, "no drift at minimum");
  camera.zoomAt(cursor, 4);
  check(camera.scale() == 0.5f, "zoom back from minimum");
}

void checkDrag()
{
  Simulation simulation{.bodies = {}};
  Renderer renderer({700, 700}, simulation);
  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 250, 200};
  renderer.handleMouseEvent(event);
  event.type = sf::Event::MouseButtonPressed;
  event.mouseButton = {sf::Mouse::Left, 190, 160};
  renderer.handleMouseEvent(event);
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 300, 220};
  renderer.handleMouseEvent(event);
  event.mouseWheelScroll = {sf::Mouse::HorizontalWheel, 4, 100, 100};
  renderer.handleMouseEvent(event);
  check(simulation.bodies.empty(), "no spawn before release");

  // The original press now projects to (80, 100) at four pixels per unit.
  event.type = sf::Event::MouseButtonReleased;
  event.mouseButton = {sf::Mouse::Left, 320, 260};
  renderer.handleMouseEvent(event);
  renderer.handleMouseEvent(event);
  check(simulation.bodies.size() == 1, "one spawn per drag");
  const Body &body = simulation.bodies.front();
  checkPoint(body.position, {-130, 170}, "press position");
  checkPoint(body.velocity, {60, -40}, "release velocity");
}
} // namespace

int main()
{
  checkConversions();
  checkLimits();
  checkDrag();
  return EXIT_SUCCESS;
}
