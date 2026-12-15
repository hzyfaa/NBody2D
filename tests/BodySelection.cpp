#include "FixedStepScheduler.h"
#include "Renderer.h"

#include <cstdio>
#include <cstdlib>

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

void key(Renderer &renderer, sf::Event::EventType type, sf::Keyboard::Key code)
{
  sf::Event event{};
  event.type = type;
  event.key.code = code;
  renderer.handleEvent(event);
}

void button(Renderer &renderer, sf::Event::EventType type,
            sf::Mouse::Button which, int x, int y)
{
  sf::Event event{};
  event.type = type;
  event.mouseButton = {which, x, y};
  renderer.handleEvent(event);
}

void selectAt(Renderer &renderer, int x, int y)
{
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::LShift);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, x, y);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::LShift);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, x, y);
}

void checkCamera(bool paused)
{
  Simulation simulation{.bodies = {Body({40, 32}, {600, 0})}};
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler scheduler;
  if (paused)
    scheduler.togglePause();

  check(!renderer.selectedBody(), "initially unselected");
  selectAt(renderer, 390, 318);
  check(renderer.selectedBody() == &simulation.bodies[0], "initial pick");
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 170, 260);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 250, 212);
  check(renderer.selectedBody() == &simulation.bodies[0], "kept after pan");
  selectAt(renderer, 390, 318);
  check(!renderer.selectedBody(), "old pixel after pan");
  selectAt(renderer, 470, 270);
  check(renderer.selectedBody() == &simulation.bodies[0], "panned pick");

  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, -8, 430, 302};
  renderer.handleEvent(event);
  check(renderer.selectedBody() == &simulation.bodies[0], "kept after zoom");
  selectAt(renderer, 446, 294);
  check(!renderer.selectedBody(), "outside minimum pick radius");
  selectAt(renderer, 443, 298);
  check(renderer.selectedBody() == &simulation.bodies[0], "5 pixels at 1/4x");

  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 24, 440, 294};
  renderer.handleEvent(event);
  selectAt(renderer, 457, 294);
  check(!renderer.selectedBody(), "outside magnified disk");
  selectAt(renderer, 456, 294);
  check(renderer.selectedBody() == &simulation.bodies[0], "disk edge at 16x");

  renderer.resetCamera();
  check(renderer.selectedBody() == &simulation.bodies[0], "kept after reset");
  selectAt(renderer, 440, 294);
  check(!renderer.selectedBody(), "old pixel after reset");
  selectAt(renderer, 390, 318);
  check(renderer.selectedBody() == &simulation.bodies[0], "pick after reset");
  check(simulation.bodies.size() == 1, "selection never spawns");

  if (paused)
  {
    scheduler.advance([&] { simulation.update(); });
    check(renderer.selectedBody()->position == Vec2(40, 32), "paused pick");
    scheduler.requestStep();
    scheduler.advance([&] { simulation.update(); });
  }
  else
    simulation.update();
  check(renderer.selectedBody()->position == Vec2(50, 32), "follow motion");
  selectAt(renderer, 390, 318);
  check(!renderer.selectedBody(), "old pixel after motion");
  selectAt(renderer, 400, 318);
  check(renderer.selectedBody() == &simulation.bodies[0], "pick after motion");
}

void checkHits()
{
  Simulation simulation{.bodies = {Body(1, 10, {}, {}), Body({12, 0}, {}),
                                   Body({17, 0}, {})}};
  Renderer renderer({700, 700}, simulation);
  selectAt(renderer, 360, 350);
  check(renderer.selectedBody() == &simulation.bodies[0], "disk before nearby");
  selectAt(renderer, 364, 350);
  check(renderer.selectedBody() == &simulation.bodies[1], "nearest center");
  simulation.bodies.emplace_back(Vec2(12, 0), Vec2());
  selectAt(renderer, 362, 350);
  check(renderer.selectedBody() == &simulation.bodies[3], "last drawn on tie");
  simulation.bodies.clear();
  check(!renderer.selectedBody(), "missing body");
  selectAt(renderer, 350, 350);
  check(!renderer.selectedBody(), "empty scene");
}

void checkGestures()
{
  Simulation simulation{.bodies = {Body({}, {})}};
  Renderer renderer({700, 700}, simulation);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::RShift);
  selectAt(renderer, 0, 0);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 350, 350);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 400, 300);
  check(renderer.selectedBody() == &simulation.bodies[0], "right Shift held");
  check(simulation.bodies.size() == 1, "selection drag does not spawn");

  sf::Event event{};
  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 350, 350);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::LShift);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 410, 390);
  check(simulation.bodies.size() == 2, "Shift during launch still spawns");
  check(simulation.bodies[1].position == Vec2() &&
            simulation.bodies[1].velocity == Vec2(60, -40),
        "unchanged launch");
  check(renderer.selectedBody() == &simulation.bodies[0], "kept after spawn");
}
} // namespace

int main()
{
  checkCamera(false);
  checkCamera(true);
  checkHits();
  checkGestures();
  return EXIT_SUCCESS;
}
