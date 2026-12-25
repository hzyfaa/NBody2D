#include "Camera.h"
#include "InteractionController.h"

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

void checkPan(float ticks, float scale)
{
  Camera camera({700, 700});
  const Vec2 center{350, 350};
  const Vec2 start{170, 260};
  const Vec2 end{250, 212};
  camera.zoomAt(center, ticks);
  const Vec2 anchor = camera.screenToWorld(start);
  camera.panTo(anchor, end);
  check(camera.scale() == scale, "pan preserves zoom");
  checkPoint(camera.worldToScreen(anchor), end, "grab follows cursor");
  checkPoint(camera.worldToScreen({}), {430, 302}, "pan right and up");
  checkPoint(camera.screenToWorld(center), Vec2(-80, -48) / scale,
             "pan distance in world units");
  camera.panTo(anchor, start);
  checkPoint(camera.worldToScreen({}), center, "pan left and down");

  camera.panTo(anchor, end);
  camera.reset();
  check(camera.scale() == 1, "reset restores unit scale");
  checkPoint(camera.worldToScreen({}), center, "reset centers origin");
  checkPoint(camera.screenToWorld({410, 390}), {60, -40}, "reset axes");
}

void checkDrag()
{
  Simulation simulation{.bodies = {}};
  InteractionController interaction({700, 700}, simulation);
  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 250, 200};
  interaction.handleEvent(event);
  event.type = sf::Event::MouseButtonPressed;
  event.mouseButton = {sf::Mouse::Left, 190, 160};
  interaction.handleEvent(event);
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 300, 220};
  interaction.handleEvent(event);
  event.mouseWheelScroll = {sf::Mouse::HorizontalWheel, 4, 100, 100};
  interaction.handleEvent(event);
  check(simulation.bodies.empty(), "no spawn before release");

  // The original press now projects to (80, 100) at four pixels per unit.
  event.type = sf::Event::MouseButtonReleased;
  event.mouseButton = {sf::Mouse::Left, 320, 260};
  interaction.handleEvent(event);
  interaction.handleEvent(event);
  check(simulation.bodies.size() == 1, "one spawn per drag");
  const Body &body = simulation.bodies.front();
  checkPoint(body.position, {-130, 170}, "press position");
  checkPoint(body.velocity, {60, -40}, "release velocity");
}

void checkPanDrag()
{
  Simulation simulation{.bodies = {}};
  InteractionController interaction({700, 700}, simulation);
  sf::Event event{};
  const auto button =
      [&](sf::Event::EventType type, sf::Mouse::Button which, int x, int y)
  {
    event.type = type;
    event.mouseButton = {which, x, y};
    interaction.handleEvent(event);
  };
  const auto move = [&](int x, int y)
  {
    event.type = sf::Event::MouseMoved;
    event.mouseMove = {x, y};
    interaction.handleEvent(event);
  };

  button(sf::Event::MouseButtonPressed, sf::Mouse::Left, 310, 290);
  button(sf::Event::MouseButtonPressed, sf::Mouse::Right, 330, 310);
  move(410, 270);
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 410, 270};
  interaction.handleEvent(event);
  button(sf::Event::MouseButtonReleased, sf::Mouse::Right, 380, 320);
  move(460, 360);
  check(simulation.bodies.empty(), "pan does not spawn");

  // The launch point now projects to (340, 280) at two pixels per unit.
  button(sf::Event::MouseButtonReleased, sf::Mouse::Left, 460, 360);
  check(simulation.bodies.size() == 1, "one spawn across pan and zoom");
  checkPoint(simulation.bodies[0].position, {-40, 60}, "fixed launch point");
  checkPoint(simulation.bodies[0].velocity, {60, -40}, "panned velocity");

  button(sf::Event::MouseButtonPressed, sf::Mouse::Right, 340, 280);
  move(300, 300);
  event.type = sf::Event::LostFocus;
  interaction.handleEvent(event);
  move(100, 120);
  button(sf::Event::MouseButtonReleased, sf::Mouse::Right, 100, 120);
  button(sf::Event::MouseButtonPressed, sf::Mouse::Left, 300, 300);
  button(sf::Event::MouseButtonReleased, sf::Mouse::Left, 300, 300);
  check(simulation.bodies.size() == 2, "spawn after focus loss");
  checkPoint(simulation.bodies[1].position, {-40, 60}, "focus loss ends pan");

  // Reset with both buttons down. Only the world-space launch survives.
  button(sf::Event::MouseButtonPressed, sf::Mouse::Left, 300, 300);
  button(sf::Event::MouseButtonPressed, sf::Mouse::Right, 300, 300);
  move(380, 240);
  interaction.resetCamera();
  move(430, 250);
  button(sf::Event::MouseButtonReleased, sf::Mouse::Right, 450, 260);
  check(simulation.bodies.size() == 2, "reset does not spawn");
  button(sf::Event::MouseButtonReleased, sf::Mouse::Left, 370, 330);
  check(simulation.bodies.size() == 3, "one spawn across reset");
  checkPoint(simulation.bodies[2].position, {-40, 60}, "reset keeps launch");
  checkPoint(simulation.bodies[2].velocity, {60, -40}, "reset ends pan");
}
} // namespace

int main()
{
  checkConversions();
  checkLimits();
  checkPan(-8, 0.25f);
  checkPan(0, 1);
  checkPan(4, 2);
  checkPan(16, 16);
  checkDrag();
  checkPanDrag();
  return EXIT_SUCCESS;
}
