#include "FixedStepScheduler.h"
#include "Renderer.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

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

struct ManualClock
{
  using time_point =
      std::chrono::time_point<ManualClock, std::chrono::nanoseconds>;
  static inline time_point current{};
  static time_point now() { return current; }
};

void checkReadout()
{
  Simulation simulation{.bodies = {Body(123.5f, 2.25f, {8, -10}, {-60, 120})}};
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  const auto frame = [&]
  {
    ManualClock::current += std::chrono::milliseconds(17);
    scheduler.advance([&] { simulation.update(); });
  };
  const auto values = [&]
  {
    const Body *body = renderer.selectedBody();
    return body ? Renderer::formatBodyValues(*body) : std::string{};
  };

  check(values().empty(), "no initial readout");
  selectAt(renderer, 358, 360);
  const auto initial = values();
  check(initial == "123.5\n2.25\n(8, -10)\n(-60, 120)", "selected values");
  scheduler.togglePause();
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 200, 150);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 80, 100);
  sf::Event zoom{};
  zoom.type = sf::Event::MouseWheelScrolled;
  zoom.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 350, 350};
  renderer.handleEvent(zoom);
  frame();
  check(values() == initial, "paused world values after pan and zoom");
  renderer.resetCamera();
  scheduler.requestStep();
  frame();
  const auto stepped = values();
  check(stepped == "123.5\n2.25\n(7, -8)\n(-60, 120)", "stepped values");
  frame();
  check(values() == stepped, "stable after single step");
  scheduler.togglePause();
  frame();
  const auto resumed = values();
  check(resumed == "123.5\n2.25\n(6, -6)\n(-60, 120)", "resumed values");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 20, 20);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 40, 60);
  check(values() == resumed, "readout kept after spawn");
  selectAt(renderer, 20, 20);
  check(values() == "1\n1\n(-330, 330)\n(20, -40)", "new selection values");
  selectAt(renderer, 0, 0);
  check(values().empty(), "cleared readout");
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

void checkCenterSelection()
{
  Simulation simulation{.bodies = {Body({40, 32}, {600, 0})}};
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  scheduler.togglePause();
  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 350, 350};
  renderer.handleEvent(event);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::F);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::F);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 140, 80);
  selectAt(renderer, 470, 266);
  check(renderer.selectedBody(), "F without selection preserves pan and zoom");

  // Pan the selection offscreen and center it before releasing the mouse.
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  event.type = sf::Event::MouseMoved;
  event.mouseMove = {500, 100};
  renderer.handleEvent(event);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::F);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 550, 110);
  scheduler.advance([&] { simulation.update(); });
  check(renderer.selectedBody() == &simulation.bodies[0], "F keeps selection");
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody(), "F centers offscreen body and ends pan");

  scheduler.requestStep();
  scheduler.advance([&] { simulation.update(); });
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::F);
  scheduler.togglePause();
  ManualClock::current += std::chrono::milliseconds(17);
  scheduler.advance([&] { simulation.update(); });
  selectAt(renderer, 390, 350);
  check(renderer.selectedBody(), "no following after step and resume at 2x");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 350, 350);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::F);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 390, 410);
  check(simulation.bodies.size() == 2, "one launch across F");
  check(simulation.bodies[1].position == Vec2(40, 32) &&
            simulation.bodies[1].velocity == Vec2(40, -30),
        "launch uses original start and newly centered view");
  renderer.resetCamera();
  selectAt(renderer, 410, 318);
  check(renderer.selectedBody() == &simulation.bodies[0], "reset after F");
}

void checkClearSelection(bool paused)
{
  Simulation simulation{.bodies = {Body({40, 32}, {600, 0})}};
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  if (paused)
    scheduler.togglePause();

  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 350, 350};
  renderer.handleEvent(event);
  selectAt(renderer, 430, 286);
  check(renderer.selectedBody(), "pick before Escape");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  event.type = sf::Event::MouseMoved;
  event.mouseMove = {140, 80};
  renderer.handleEvent(event);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::Escape);
  check(!renderer.selectedBody(), "Escape clears selection during pan");
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::F);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::F);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 180, 60);
  ManualClock::current += std::chrono::milliseconds(17);
  scheduler.advance([&] { simulation.update(); });
  check(!renderer.selectedBody(), "still clear after F and next frame");

  // At 2x the pan adds (80, -40) pixels and a running step adds (20, 0).
  selectAt(renderer, paused ? 510 : 530, 246);
  check(renderer.selectedBody(), "reselect after uninterrupted pan");
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::Escape);
  check(renderer.selectedBody(), "Escape release keeps new selection");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 450, 350);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::Escape);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::Escape);
  check(!renderer.selectedBody(), "Escape clears selection during launch");
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::Escape);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::F);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 490, 410);
  check(!renderer.selectedBody(), "still clear after launch");
  check(simulation.bodies.size() == 2, "one launch across Escape");
  check(simulation.bodies[1].position == Vec2(10, -20) &&
            simulation.bodies[1].velocity == Vec2(20, -30),
        "Escape and F preserve launch point, camera and zoom");
}

void checkFocusLoss(bool paused)
{
  Simulation simulation{.bodies = {Body({}, {60, 0})}};
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  if (paused)
    scheduler.togglePause();

  selectAt(renderer, 350, 350);
  sf::Event event{};
  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 350, 350};
  renderer.handleEvent(event);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 100, 100);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  event.type = sf::Event::MouseMoved;
  event.mouseMove = {180, 60};
  renderer.handleEvent(event);

  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  ManualClock::current += std::chrono::milliseconds(17);
  scheduler.advance([&] { simulation.update(); });
  event.type = sf::Event::GainedFocus;
  renderer.handleEvent(event);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 200, 80);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 200, 80);
  check(simulation.bodies.size() == 1, "no launch on release after refocus");
  check(renderer.selectedBody() == &simulation.bodies[0], "kept selection");
  check(renderer.selectedBody()->position == Vec2(paused ? 0 : 1, 0),
        "selected body motion across focus loss");

  // The origin is still at (430, 310) at two pixels per unit.
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 450, 350);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 490, 410);
  check(simulation.bodies.size() == 2, "fresh launch after refocus");
  check(simulation.bodies[1].position == Vec2(10, -20) &&
            simulation.bodies[1].velocity == Vec2(20, -30),
        "focus loss preserves camera position and zoom");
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

void checkFirstLaunch()
{
  Simulation simulation{.bodies = {}};
  Renderer renderer({700, 700}, simulation);
  selectAt(renderer, 350, 350);
  check(!renderer.selectedBody() && simulation.bodies.empty(), "empty start");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 350, 350);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 410, 350);
  check(simulation.bodies.size() == 1, "first launch");
  simulation.update();
  selectAt(renderer, 351, 350);
  check(renderer.selectedBody() == &simulation.bodies.front() &&
            renderer.selectedBody()->position == Vec2(1, 0),
        "first body moves and can be selected");
}

void checkLaunchSettings()
{
  Simulation simulation{.bodies = {Body({}, {})}};
  Renderer renderer({700, 700}, simulation);
  auto press = [&](sf::Keyboard::Key code)
  { key(renderer, sf::Event::KeyPressed, code); };
  auto type = [&](std::string_view text)
  {
    for (char c : text)
    {
      sf::Event event{};
      event.type = sf::Event::TextEntered;
      event.text.unicode = c;
      renderer.handleEvent(event);
    }
  };
  auto click = [&](int x, int y)
  {
    button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, x, y);
    button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, x, y);
  };

  selectAt(renderer, 350, 350);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 50, 50);
  press(sf::Keyboard::B);
  type("b");
  click(50, 50);
  type("99");
  press(sf::Keyboard::Escape);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 50, 50);
  check(!renderer.editingLaunch() && simulation.bodies.size() == 1 &&
            renderer.selectedBody() == &simulation.bodies.front(),
        "opening cancels drag and Escape keeps selection");
  click(20, 20);
  check(simulation.bodies.back().mass == 1 &&
            simulation.bodies.back().radius == 1,
        "cancel preserves defaults");

  press(sf::Keyboard::B);
  for (auto invalid : {"0", "-1", "0.001", "1000001", "2.1.2", "1e99"})
  {
    type(invalid);
    press(sf::Keyboard::Enter);
    check(renderer.editingLaunch(), "invalid mass");
  }
  type("125");
  press(sf::Keyboard::Backspace);
  type(".5");
  press(sf::Keyboard::Tab);
  press(sf::Keyboard::Backspace);
  press(sf::Keyboard::Enter);
  check(renderer.editingLaunch(), "empty radius");
  type("101");
  click(440, 465);
  check(renderer.editingLaunch(), "invalid radius");
  type("3.5");
  sf::Event event{};
  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  check(renderer.editingLaunch(), "focus loss keeps draft");
  click(440, 465);
  check(!renderer.editingLaunch() && simulation.bodies.size() == 2,
        "Apply never launches");

  event.type = sf::Event::MouseWheelScrolled;
  event.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 350, 350};
  renderer.handleEvent(event);
  press(sf::Keyboard::B);
  renderer.handleEvent(event);
  type("100");
  click(320, 370);
  type("0");
  press(sf::Keyboard::Enter);
  check(renderer.editingLaunch(), "zero radius");
  click(250, 465);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 370, 370);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 410, 310);
  const auto &body = simulation.bodies.back();
  check(simulation.bodies.size() == 3 && body.mass == 12.5f &&
            body.radius == 3.5f && body.position == Vec2(10, -10) &&
            body.velocity == Vec2(20, 30),
        "atomic settings and world launch at zoom");
  check(renderer.selectedBody() == &simulation.bodies.front() &&
            renderer.selectedBody()->mass == 1 &&
            renderer.selectedBody()->radius == 1,
        "selected body unchanged after new launches");

  press(sf::Keyboard::B);
  type("1e6");
  press(sf::Keyboard::Tab);
  type("0.1");
  press(sf::Keyboard::Enter);
  click(600, 600);
  check(simulation.bodies.back().mass == 1e6f &&
            simulation.bodies.back().radius == 0.1f,
        "keyboard apply at limits");

  press(sf::Keyboard::B);
  press(sf::Keyboard::LShift);
  press(sf::Keyboard::Escape);
  click(350, 350);
  check(simulation.bodies.size() == 4, "Shift held across panel exit selects");
  press(sf::Keyboard::B);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::LShift);
  press(sf::Keyboard::Escape);
  click(120, 120);
  check(simulation.bodies.size() == 5, "Shift released in panel allows launch");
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
  checkReadout();
  checkCamera(false);
  checkCamera(true);
  checkCenterSelection();
  checkClearSelection(false);
  checkClearSelection(true);
  checkFocusLoss(false);
  checkFocusLoss(true);
  checkHits();
  checkFirstLaunch();
  checkLaunchSettings();
  checkGestures();
  return EXIT_SUCCESS;
}
