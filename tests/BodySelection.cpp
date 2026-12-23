#include "FixedStepScheduler.h"
#include "ParallelExecutor.h"
#include "Renderer.h"

#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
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

void typeText(Renderer &renderer, std::string_view text)
{
  for (char c : text)
  {
    sf::Event event{};
    event.type = sf::Event::TextEntered;
    event.text.unicode = c;
    renderer.handleEvent(event);
  }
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
  auto type = [&](std::string_view text) { typeText(renderer, text); };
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
  check(!renderer.editingBody() && simulation.bodies.size() == 1 &&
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
    check(renderer.editingBody(), "invalid mass");
  }
  type("125");
  press(sf::Keyboard::Backspace);
  type(".5");
  press(sf::Keyboard::Tab);
  press(sf::Keyboard::Backspace);
  press(sf::Keyboard::Enter);
  check(renderer.editingBody(), "empty radius");
  type("101");
  click(440, 465);
  check(renderer.editingBody(), "invalid radius");
  type("3.5");
  sf::Event event{};
  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  check(renderer.editingBody(), "focus loss keeps draft");
  click(440, 465);
  check(!renderer.editingBody() && simulation.bodies.size() == 2,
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
  check(renderer.editingBody(), "zero radius");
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

bool sameBody(const Body &a, const Body &b)
{
  using Fields = std::array<std::uint32_t, 10>;
  for (float value : std::bit_cast<std::array<float, 10>>(a))
    if (!std::isfinite(value))
      return false;
  return std::bit_cast<Fields>(a) == std::bit_cast<Fields>(b);
}

void checkTrackingMotion()
{
  Simulation simulation{
      .bodies = {Body({40, 32}, {600, 0}), Body({-40, 12}, {0, -600})}};
  Simulation reference{.bodies = simulation.bodies};
  ParallelExecutor pool(2, 1);
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  auto step = [&]
  {
    if (scheduler.isPaused())
      scheduler.requestStep();
    ManualClock::current += std::chrono::milliseconds(17);
    scheduler.advance([&] { simulation.update(pool); });
    renderer.updateTracking();
    reference.update();
    for (std::size_t i = 0; i < reference.bodies.size(); ++i)
      check(sameBody(simulation.bodies[i], reference.bodies[i]),
            "tracking preserves serial state bitwise");
  };

  scheduler.togglePause();
  selectAt(renderer, 390, 318);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  sf::Event move{};
  move.type = sf::Event::MouseMoved;
  move.mouseMove = {500, 100};
  renderer.handleEvent(move);
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::T);
  key(renderer, sf::Event::KeyReleased, sf::Keyboard::T);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 200, 200);
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[0],
        "T centers offscreen target and ends pan");

  sf::Event wheel{};
  wheel.type = sf::Event::MouseWheelScrolled;
  wheel.mouseWheelScroll = {sf::Mouse::VerticalWheel, 4, 100, 120};
  renderer.handleEvent(wheel);
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[0],
        "zoom at tracked body");
  step();
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[0], "track paused step");

  // At 2x the second body is now 90 units left and 30 units below.
  selectAt(renderer, 170, 410);
  check(renderer.selectedBody() == &simulation.bodies[1],
        "switch target at 2x");
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[1], "switch centers now");
  scheduler.togglePause();
  step();
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[1], "track after resume");
  key(renderer, sf::Event::KeyPressed, sf::Keyboard::T);
  step();
  selectAt(renderer, 350, 370);
  check(renderer.selectedBody() == &simulation.bodies[1], "T stops in place");
  wheel.mouseWheelScroll = {sf::Mouse::VerticalWheel, -4, 150, 170};
  renderer.handleEvent(wheel);
  selectAt(renderer, 250, 270);
  check(renderer.selectedBody() == &simulation.bodies[1],
        "cursor zoom resumes when tracking stops");
}

void checkTrackingExit()
{
  Simulation simulation{.bodies = {Body({40, 32}, {600, 0})}};
  Renderer renderer({700, 700}, simulation);
  auto press = [&](sf::Keyboard::Key code)
  { key(renderer, sf::Event::KeyPressed, code); };
  auto advance = [&]
  {
    simulation.update();
    renderer.updateTracking();
  };

  press(sf::Keyboard::T);
  selectAt(renderer, 390, 318);
  advance();
  selectAt(renderer, 400, 318);
  check(renderer.selectedBody(), "T without selection does not arm tracking");
  press(sf::Keyboard::T);
  press(sf::Keyboard::F);
  advance();
  selectAt(renderer, 360, 350);
  check(renderer.selectedBody(), "F returns to one-time centering");

  press(sf::Keyboard::T);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  advance();
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 120, 140);
  renderer.updateTracking();
  selectAt(renderer, 380, 390);
  check(renderer.selectedBody(), "right drag takes over from tracking");
  press(sf::Keyboard::T);
  renderer.resetCamera();
  advance();
  selectAt(renderer, 430, 318);
  check(renderer.selectedBody(), "reset stops tracking");

  for (bool escape : {false, true})
  {
    press(sf::Keyboard::T);
    if (escape)
      press(sf::Keyboard::Escape);
    else
      selectAt(renderer, 20, 20);
    check(!renderer.selectedBody(), "clear tracked selection");
    selectAt(renderer, 350, 350);
    check(renderer.selectedBody(), "clearing keeps the current view");
    advance();
    selectAt(renderer, 360, 350);
    check(renderer.selectedBody(), "reselecting does not restart tracking");
  }
}

void checkTrackingGestures()
{
  Simulation simulation{.bodies = {Body({40, 32}, {600, 0})}};
  Renderer renderer({700, 700}, simulation);
  auto press = [&](sf::Keyboard::Key code)
  { key(renderer, sf::Event::KeyPressed, code); };
  selectAt(renderer, 390, 318);
  press(sf::Keyboard::T);
  press(sf::Keyboard::B);
  press(sf::Keyboard::T);
  press(sf::Keyboard::Escape);
  press(sf::Keyboard::E);
  press(sf::Keyboard::Tab);
  press(sf::Keyboard::Tab);
  typeText(renderer, "900");
  press(sf::Keyboard::Enter);
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() && renderer.selectedBody()->position.x == 900,
        "panels keep tracking and apply recenters immediately");

  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 300, 300);
  sf::Event event{};
  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  event.type = sf::Event::GainedFocus;
  renderer.handleEvent(event);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 300, 300);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 370, 370);
  simulation.update();
  renderer.updateTracking();
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 410, 310);
  check(simulation.bodies.size() == 2 &&
            simulation.bodies[1].position == Vec2(920, 12) &&
            simulation.bodies[1].velocity == Vec2(50, 60) &&
            renderer.selectedBody() == &simulation.bodies[0],
        "focus cancels drag and tracking preserves world launch origin");
  simulation.update();
  renderer.updateTracking();
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[0], "track after append");
  simulation.bodies.clear();
  renderer.updateTracking();
  simulation.bodies.emplace_back(Vec2(), Vec2());
  check(!renderer.selectedBody(), "missing target clears tracked index");
}

void checkEditControls()
{
  const Body original(7, 2, {1.2345678f, -0.0f}, {0.000012345678f, -2e6f});
  Simulation simulation{.bodies = {original}};
  Renderer renderer({700, 700}, simulation);
  auto press = [&](sf::Keyboard::Key code)
  { key(renderer, sf::Event::KeyPressed, code); };
  auto click = [&](int x, int y)
  {
    button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, x, y);
    button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, x, y);
  };

  press(sf::Keyboard::E);
  check(!renderer.editingBody(), "E needs a selection");
  press(sf::Keyboard::B);
  typeText(renderer, "9");
  press(sf::Keyboard::Tab);
  typeText(renderer, "4");
  press(sf::Keyboard::Enter);
  selectAt(renderer, 351, 350);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Left, 30, 40);
  button(renderer, sf::Event::MouseButtonPressed, sf::Mouse::Right, 30, 40);
  press(sf::Keyboard::E);
  typeText(renderer, "e");
  press(sf::Keyboard::Enter);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Left, 80, 90);
  button(renderer, sf::Event::MouseButtonReleased, sf::Mouse::Right, 80, 90);
  check(!renderer.editingBody() && simulation.bodies.size() == 1 &&
            sameBody(simulation.bodies.front(), original),
        "E cancels drags and untouched fields round trip exactly");

  press(sf::Keyboard::E);
  typeText(renderer, "21");
  click(330, 510);
  for (auto invalid : {"-1000001", "1000001", "-", "+-2", "1e99", "1.2.3"})
  {
    typeText(renderer, invalid);
    press(sf::Keyboard::Enter);
    check(renderer.editingBody() && sameBody(simulation.bodies[0], original),
          "invalid final field blocks the whole edit");
  }
  click(240, 605);
  check(!renderer.editingBody() && renderer.selectedBody() &&
            sameBody(*renderer.selectedBody(), original),
        "Cancel discards the draft and keeps selection");

  press(sf::Keyboard::E);
  typeText(renderer, "21");
  press(sf::Keyboard::B);
  sf::Event event{};
  event.type = sf::Event::LostFocus;
  renderer.handleEvent(event);
  click(440, 605);
  Body expected = original;
  expected.mass = 21;
  check(!renderer.editingBody() && sameBody(simulation.bodies[0], expected),
        "focus loss keeps a single-field edit and distant velocity");
  click(20, 20);
  check(simulation.bodies.size() == 2 && simulation.bodies[1].mass == 9 &&
            simulation.bodies[1].radius == 4 &&
            simulation.bodies[1].position == Vec2(-330, 330) &&
            renderer.selectedBody() == &simulation.bodies[0],
        "editing preserves launch settings, camera and selection");

  press(sf::Keyboard::E);
  event.type = sf::Event::KeyPressed;
  event.key = {};
  event.key.code = sf::Keyboard::Tab;
  event.key.shift = true;
  renderer.handleEvent(event);
  typeText(renderer, "-1e6");
  click(330, 300);
  typeText(renderer, "+1000000");
  press(sf::Keyboard::Enter);
  expected.position.x = 1e6f;
  expected.velocity.y = -1e6f;
  check(!renderer.editingBody() && renderer.selectedBody() &&
            sameBody(*renderer.selectedBody(), expected),
        "Shift-Tab wraps and signed component limits are inclusive");
  press(sf::Keyboard::F);
  selectAt(renderer, 350, 350);
  check(renderer.selectedBody() == &simulation.bodies[0],
        "center and pick the edited body at its new position");
}

void checkEditStep(bool paused, const std::array<std::string_view, 6> &fields,
                   const Body &edited)
{
  Simulation simulation{
      .bodies = {Body(12, 1, {-10, 0}, {1, 0}), Body(4, 1, {10, 0}, {-1, 0})}};
  simulation.attract();
  Renderer renderer({700, 700}, simulation);
  FixedStepScheduler<ManualClock> scheduler;
  if (paused)
    scheduler.togglePause();
  auto press = [&](sf::Keyboard::Key code)
  {
    key(renderer, sf::Event::KeyPressed, code);
    scheduler.setSuspended(renderer.editingBody());
  };
  selectAt(renderer, 360, 350);
  const auto before = simulation.bodies;
  press(sf::Keyboard::E);
  typeText(renderer, "3");
  press(sf::Keyboard::Escape);
  check(!renderer.editingBody() && scheduler.isPaused() == paused &&
            sameBody(simulation.bodies[1], before[1]) &&
            renderer.selectedBody() == &simulation.bodies[1],
        "Escape restores pause and keeps the selected body");

  press(sf::Keyboard::E);
  for (auto field : fields)
  {
    typeText(renderer, field);
    press(sf::Keyboard::Tab);
  }
  ManualClock::current += std::chrono::seconds(5);
  scheduler.advance([] { check(false, "advanced during edit"); });
  check(scheduler.isPaused() && sameBody(simulation.bodies[1], before[1]),
        "draft stays private while suspended");
  press(sf::Keyboard::Enter);
  scheduler.advance([] { check(false, "caught up on exit"); });
  Body expected = edited;
  expected.acceleration = before[1].acceleration;
  check(!renderer.editingBody() && scheduler.isPaused() == paused &&
            renderer.selectedBody() == &simulation.bodies[1] &&
            sameBody(simulation.bodies[0], before[0]) &&
            sameBody(simulation.bodies[1], expected),
        "Apply changes only selected properties in place");

  Simulation fresh{.bodies = {Body(12, 1, {-10, 0}, {1, 0}), edited}};
  fresh.update();
  ParallelExecutor pool(2, 1);
  if (paused)
    scheduler.requestStep();
  ManualClock::current += std::chrono::milliseconds(17);
  scheduler.advance([&] { simulation.update(pool); });
  for (std::size_t i = 0; i < fresh.bodies.size(); ++i)
    check(sameBody(simulation.bodies[i], fresh.bodies[i]),
          "first step after edit matches fresh serial state bitwise");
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
  checkTrackingMotion();
  checkTrackingExit();
  checkTrackingGestures();
  checkEditControls();
  for (bool paused : {false, true})
  {
    checkEditStep(paused, {"2e2"}, Body(200, 1, {10, 0}, {-1, 0}));
    checkEditStep(paused, {"", "20"}, Body(4, 20, {10, 0}, {-1, 0}));
    checkEditStep(paused, {"", "", "-30"}, Body(4, 1, {-30, 0}, {-1, 0}));
    checkEditStep(paused, {"", "", "", "", "-0", "6.5"},
                  Body(4, 1, {10, 0}, {-0.0f, 6.5f}));
    checkEditStep(paused, {"0.01", "2.5", "-8", "-1", "-1e1", "3"},
                  Body(0.01f, 2.5f, {-8, -1}, {-10, 3}));
  }
  checkGestures();
  return EXIT_SUCCESS;
}
