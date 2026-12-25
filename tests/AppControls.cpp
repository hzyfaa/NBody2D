#include "AppControls.h"
#include "InteractionController.h"
#include "InteractionTest.h"
#include "ParallelExecutor.h"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <utility>
#include <vector>

namespace
{
using namespace std::chrono_literals;

// The same objects and event route as main, driven by a manual clock.
struct App
{
  Simulation simulation;
  InteractionController interaction;
  AppControls<ManualClock> controls;

  explicit App(std::vector<Body> t_bodies)
      : simulation{.bodies = std::move(t_bodies)},
        interaction({700, 700}, simulation), controls(simulation, interaction)
  {
  }

  bool handleEvent(const sf::Event &event)
  {
    return controls.handleEvent(event);
  }

  bool press(sf::Keyboard::Key code)
  {
    return key(*this, sf::Event::KeyPressed, code);
  }

  bool release(sf::Keyboard::Key code)
  {
    return key(*this, sf::Event::KeyReleased, code);
  }

  bool mouse(sf::Event::EventType type, sf::Mouse::Button which, int x, int y)
  {
    return button(*this, type, which, x, y);
  }

  void drag(int x, int y, int to_x, int to_y)
  {
    mouse(sf::Event::MouseButtonPressed, sf::Mouse::Left, x, y);
    mouse(sf::Event::MouseButtonReleased, sf::Mouse::Left, to_x, to_y);
  }

  void click(int x, int y) { drag(x, y, x, y); }

  void zoom(float delta, int x, int y)
  {
    sf::Event event{};
    event.type = sf::Event::MouseWheelScrolled;
    event.mouseWheelScroll = {sf::Mouse::VerticalWheel, delta, x, y};
    handleEvent(event);
  }

  void move(int x, int y)
  {
    sf::Event event{};
    event.type = sf::Event::MouseMoved;
    event.mouseMove = {x, y};
    handleEvent(event);
  }

  void loseFocus()
  {
    sf::Event event{};
    event.type = sf::Event::LostFocus;
    handleEvent(event);
  }

  void frame(std::chrono::nanoseconds elapsed = 17ms)
  {
    ManualClock::current += elapsed;
    controls.advance();
  }

  bool selected(std::size_t index) const
  {
    return interaction.selectedBody() == &simulation.bodies[index];
  }
};

void checkPanelMatrix(bool paused, bool edit, bool apply, bool mouse)
{
  App app({Body({40, 32}, {600, 0}), Body({-100, -100}, {})});
  ParallelExecutor pool(2, 1);
  selectAt(app, 390, 318);
  if (paused)
  {
    check(app.press(sf::Keyboard::Space), "pause reports a change");
    check(!app.press(sf::Keyboard::Period), "step keeps the title");
  }
  else
    ManualClock::current += 1s;
  check(app.controls.isPaused() == paused, "pause before the panel");

  const auto before = app.simulation.bodies;
  check(app.press(edit ? sf::Keyboard::E : sf::Keyboard::B) == !paused,
        "opening reports only an effective change");
  check(app.interaction.editingBody() && app.controls.isPaused(), "suspended");
  typeText(app, "3");
  app.frame(5s);
  check(sameBody(app.simulation.bodies[0], before[0]) &&
            sameBody(app.simulation.bodies[1], before[1]),
        "no updates while editing");

  bool changed = false;
  if (mouse)
  {
    changed = app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Left,
                        apply ? 440 : 240, edit ? 605 : 465);
    check(!app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Left,
                     apply ? 440 : 240, edit ? 605 : 465),
          "release after exit keeps the title");
  }
  else
    changed = app.press(apply ? sf::Keyboard::Enter : sf::Keyboard::Escape);
  check(changed == !paused, "closing reports only an effective change");
  check(!app.interaction.editingBody() && app.controls.isPaused() == paused,
        "prior pause restored");
  check(app.simulation.bodies.size() == 2, "panel exit never launches");

  auto expected = before;
  if (edit && apply)
    expected[0].mass = 3;
  app.frame(0ns);
  check(sameBody(app.simulation.bodies[0], expected[0]) &&
            sameBody(app.simulation.bodies[1], expected[1]),
        "no catch-up on exit");

  Simulation reference{.bodies = expected};
  if (!paused)
    reference.update();
  ManualClock::current += 17ms;
  app.controls.advance(pool);
  for (std::size_t i = 0; i < reference.bodies.size(); ++i)
    check(sameBody(app.simulation.bodies[i], reference.bodies[i]),
          "queued steps cleared and first step matches serial");
}

void checkBlockedShortcuts(bool paused)
{
  App app({Body({40, 32}, {600, 0})});
  app.zoom(4, 350, 350);
  selectAt(app, 430, 286);
  if (paused)
    app.press(sf::Keyboard::Space);
  check(!app.press(sf::Keyboard::E) == paused, "open editor");

  check(!app.press(sf::Keyboard::Space), "Space blocked");
  check(!app.press(sf::Keyboard::Period), "period blocked");
  check(!app.press(sf::Keyboard::R), "R blocked");
  app.press(sf::Keyboard::Escape);
  check(app.controls.isPaused() == paused, "Space did not toggle");
  selectAt(app, 0, 0);
  selectAt(app, 430, 286);
  check(app.selected(0), "R did not reset the camera");
  if (paused)
  {
    app.frame();
    check(app.simulation.bodies[0].position == Vec2(40, 32),
          "period did not queue");
  }
}

void checkTitleTransitions()
{
  App app({Body({}, {60, 0})});
  check(!app.press(sf::Keyboard::Period), "step while running");
  check(!app.press(sf::Keyboard::E), "E without selection");
  check(!app.press(sf::Keyboard::R), "reset");
  check(app.press(sf::Keyboard::Space) && app.controls.isPaused(), "pause");
  check(!app.release(sf::Keyboard::Space), "release");
  app.frame(1s);
  check(app.simulation.bodies[0].position == Vec2(), "paused");
  app.press(sf::Keyboard::Period);
  app.frame();
  app.frame();
  check(app.simulation.bodies[0].position == Vec2(1, 0), "one step");
  check(app.press(sf::Keyboard::Space) && !app.controls.isPaused(), "resume");
  app.frame(0ns);
  check(app.simulation.bodies[0].position == Vec2(1, 0), "resume resets clock");
}

void checkPanelBetweenFrames(bool paused)
{
  App app({Body({}, {60, 0})});
  if (paused)
  {
    app.press(sf::Keyboard::Space);
    app.press(sf::Keyboard::Period);
  }
  else
    ManualClock::current += 1s;
  app.press(sf::Keyboard::B);
  app.press(sf::Keyboard::Escape);
  app.frame(0ns);
  check(app.simulation.bodies[0].position == Vec2(),
        "panel within one poll batch clears clock and queue");
}

void checkShiftAndFocus()
{
  App app({Body({}, {})});
  for (auto shift : {sf::Keyboard::LShift, sf::Keyboard::RShift})
  {
    selectAt(app, 0, 0);
    app.press(shift);
    app.click(350, 350);
    app.release(shift);
    check(app.selected(0) && app.simulation.bodies.size() == 1,
          "either Shift selects");
  }

  app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Left, 100, 100);
  app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  app.loseFocus();
  app.move(180, 60);
  app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Right, 200, 80);
  app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Left, 200, 80);
  selectAt(app, 350, 350);
  check(app.selected(0) && app.simulation.bodies.size() == 1,
        "focus loss cancels drag and pan");

  app.press(sf::Keyboard::LShift);
  app.loseFocus();
  app.click(20, 20);
  check(app.simulation.bodies.size() == 2, "focus loss releases Shift");

  app.press(sf::Keyboard::B);
  typeText(app, "9");
  app.loseFocus();
  check(app.interaction.editingBody(), "focus loss keeps draft");
  app.press(sf::Keyboard::Enter);
  app.click(600, 600);
  check(app.simulation.bodies.back().mass == 9, "draft applied");

  const Body original = app.simulation.bodies[0];
  app.press(sf::Keyboard::E);
  typeText(app, "21");
  app.press(sf::Keyboard::Tab);
  app.press(sf::Keyboard::Tab);
  typeText(app, "1e99");
  app.press(sf::Keyboard::Enter);
  check(app.interaction.editingBody() &&
            sameBody(app.simulation.bodies[0], original),
        "invalid field blocks the whole edit");
}

void checkTracking()
{
  App app({Body({40, 32}, {600, 0}), Body({-40, 12}, {0, -600})});
  app.press(sf::Keyboard::Space);
  selectAt(app, 390, 318);
  app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  app.move(900, 100);
  app.press(sf::Keyboard::T);
  app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Right, 900, 100);
  selectAt(app, 350, 350);
  check(app.selected(0), "T centers an offscreen body");
  app.zoom(4, 100, 120);
  selectAt(app, 350, 350);
  check(app.selected(0), "zoom stays on the tracked body");

  selectAt(app, 190, 390);
  check(app.selected(1), "switch target");
  selectAt(app, 350, 350);
  check(app.selected(1), "switch centers immediately");
  app.press(sf::Keyboard::Period);
  app.frame();
  selectAt(app, 350, 350);
  check(app.selected(1), "tracking follows a step");

  app.press(sf::Keyboard::R);
  selectAt(app, 400, 318);
  check(app.selected(0), "R resets the view");
  app.press(sf::Keyboard::F);
  selectAt(app, 350, 350);
  check(app.selected(0), "F centers once");
  app.press(sf::Keyboard::Period);
  app.frame();
  selectAt(app, 360, 350);
  check(app.selected(0), "F does not follow");

  app.press(sf::Keyboard::T);
  app.press(sf::Keyboard::Escape);
  check(!app.interaction.selectedBody(), "Escape clears selection");
  app.press(sf::Keyboard::Period);
  app.frame();
  selectAt(app, 360, 350);
  check(app.selected(0), "Escape stops tracking");
}

void checkHits()
{
  App app({Body(1, 10, {}, {}), Body({12, 0}, {}), Body({17, 0}, {})});
  selectAt(app, 360, 350);
  check(app.selected(0), "disk before nearby center");
  selectAt(app, 364, 350);
  check(app.selected(1), "nearest center");
  app.simulation.bodies.emplace_back(Vec2(12, 0), Vec2());
  selectAt(app, 362, 350);
  check(app.selected(3), "last drawn on tie");
}

void checkLaunchAnchor()
{
  App app({Body({40, 32}, {600, 0})});
  selectAt(app, 390, 318);
  app.press(sf::Keyboard::T);
  app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Left, 370, 370);
  app.frame();
  app.zoom(4, 100, 100);
  app.mouse(sf::Event::MouseButtonPressed, sf::Mouse::Right, 100, 100);
  app.move(200, 250);
  app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Right, 200, 250);
  app.press(sf::Keyboard::R);
  app.mouse(sf::Event::MouseButtonReleased, sf::Mouse::Left, 410, 310);
  check(app.simulation.bodies.size() == 2 &&
            app.simulation.bodies[1].position == Vec2(60, 12) &&
            app.simulation.bodies[1].velocity == Vec2(0, 28),
        "launch anchor is fixed in world space");
}

void checkEmptyScene()
{
  App app({});
  app.frame();
  check(app.simulation.qtree.nodes.empty(), "due step skipped");
  app.press(sf::Keyboard::Space);
  app.press(sf::Keyboard::Period);
  app.frame();
  check(app.simulation.qtree.nodes.empty(), "queued step skipped");
  app.press(sf::Keyboard::Space);

  app.drag(350, 350, 410, 350);
  check(app.simulation.bodies.size() == 1, "first launch");
  Simulation reference{.bodies = app.simulation.bodies};
  reference.update();
  app.frame();
  check(sameBody(app.simulation.bodies[0], reference.bodies[0]) &&
            app.simulation.bodies[0].position == Vec2(1, 0),
        "first body takes its first step");
}

void checkReallocation()
{
  App app({Body({}, {})});
  selectAt(app, 350, 350);
  const Body *storage = app.simulation.bodies.data();
  while (app.simulation.bodies.data() == storage)
    app.click(20, 20);
  check(app.selected(0), "selection survives reallocation");
}
} // namespace

int main()
{
  for (bool paused : {false, true})
  {
    for (bool edit : {false, true})
      for (bool apply : {false, true})
        for (bool mouse : {false, true})
          checkPanelMatrix(paused, edit, apply, mouse);
    checkBlockedShortcuts(paused);
    checkPanelBetweenFrames(paused);
  }
  checkTitleTransitions();
  checkShiftAndFocus();
  checkTracking();
  checkHits();
  checkLaunchAnchor();
  checkEmptyScene();
  checkReallocation();
  return EXIT_SUCCESS;
}
