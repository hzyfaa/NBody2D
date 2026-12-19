#include <SFML/Graphics.hpp>
#include <cstdint>

#include "FixedStepScheduler.h"
#include "GravityExecutor.h"
#include "Renderer.h"
#include "Simulation.h"

int main()
{
  constexpr uint32_t width = 700;
  constexpr uint32_t height = 700;
  constexpr uint32_t fps = 60;

  sf::RenderWindow window(sf::VideoMode(width, height), "N-Body Simulation",
                          sf::Style::Titlebar | sf::Style::Close);

  window.setFramerateLimit(fps);
  window.setKeyRepeatEnabled(false);

  Simulation simulation;
  GravityExecutor gravity;
  Renderer renderer(window.getSize(), simulation);
  FixedStepScheduler scheduler;

  // *** main loop ***
  while (window.isOpen())
  {
    sf::Event event{};
    while (window.pollEvent(event))
    {
      if (event.type == sf::Event::Closed)
        return 0;
      if (event.type == sf::Event::KeyPressed)
      {
        if (event.key.code == sf::Keyboard::Space)
        {
          scheduler.togglePause();
          window.setTitle(scheduler.isPaused() ? "N-Body Simulation (Paused)"
                                               : "N-Body Simulation");
        }
        else if (event.key.code == sf::Keyboard::Period)
          scheduler.requestStep();
        else if (event.key.code == sf::Keyboard::R)
          renderer.resetCamera();
      }
      renderer.handleEvent(event);
    }

    scheduler.advance([&] { simulation.update(gravity); });
    window.clear();
    renderer.update(window);
    window.display();
  }

  return 0;
}
