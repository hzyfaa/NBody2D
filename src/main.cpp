#include <SFML/Graphics.hpp>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>

#include "FixedStepScheduler.h"
#include "ParallelExecutor.h"
#include "Renderer.h"
#include "Startup.h"

int main(int argc, char *argv[])
{
  auto simulation =
      startupSimulation(std::span(argv, argc).subspan(1), std::cerr);
  if (!simulation)
    return EXIT_FAILURE;

  constexpr uint32_t width = 700;
  constexpr uint32_t height = 700;
  constexpr uint32_t fps = 60;

  sf::RenderWindow window(sf::VideoMode(width, height), "N-Body Simulation",
                          sf::Style::Titlebar | sf::Style::Close);

  window.setFramerateLimit(fps);
  window.setKeyRepeatEnabled(false);

  ParallelExecutor pool;
  Renderer renderer(window.getSize(), *simulation);
  FixedStepScheduler scheduler;

  // *** main loop ***
  while (window.isOpen())
  {
    sf::Event event{};
    while (window.pollEvent(event))
    {
      if (event.type == sf::Event::Closed)
        return 0;
      const bool was_paused = scheduler.isPaused();
      if (!renderer.editingLaunch() && event.type == sf::Event::KeyPressed)
      {
        if (event.key.code == sf::Keyboard::Space)
          scheduler.togglePause();
        else if (event.key.code == sf::Keyboard::Period)
          scheduler.requestStep();
        else if (event.key.code == sf::Keyboard::R)
          renderer.resetCamera();
      }
      renderer.handleEvent(event);
      scheduler.setSuspended(renderer.editingLaunch());
      if (scheduler.isPaused() != was_paused)
        window.setTitle(scheduler.isPaused() ? "N-Body Simulation (Paused)"
                                             : "N-Body Simulation");
    }

    scheduler.advance(
        [&]
        {
          if (!simulation->bodies.empty())
            simulation->update(pool);
        });
    window.clear();
    renderer.update(window);
    window.display();
  }

  return 0;
}
