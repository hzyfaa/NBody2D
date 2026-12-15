#include <SFML/Graphics.hpp>
#include <cstdint>

#include "FixedStepScheduler.h"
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
  Renderer renderer(window, simulation);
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
      }
      if (event.type == sf::Event::MouseButtonPressed)
      {
        if (event.mouseButton.button == sf::Mouse::Left)
        {
          renderer.handlePress();
        }
      }
      if (event.type == sf::Event::MouseButtonReleased)
      {
        if (event.mouseButton.button == sf::Mouse::Left)
        {
          renderer.handleRelease();
        }
      }
    }

    scheduler.advance([&] { simulation.update(); });
    window.clear();
    renderer.update();
    window.display();
  }

  return 0;
}
