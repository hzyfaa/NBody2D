#include <SFML/Graphics.hpp>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>

#include "AppControls.h"
#include "InteractionController.h"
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
  InteractionController interaction(window.getSize(), *simulation);
  Renderer renderer(*simulation, interaction);
  AppControls controls(*simulation, interaction);

  // *** main loop ***
  while (window.isOpen())
  {
    sf::Event event{};
    while (window.pollEvent(event))
    {
      if (event.type == sf::Event::Closed)
        return 0;
      if (controls.handleEvent(event))
        window.setTitle(controls.isPaused() ? "N-Body Simulation (Paused)"
                                            : "N-Body Simulation");
    }

    controls.advance(pool);
    window.clear();
    renderer.draw(window);
    window.display();
  }

  return 0;
}
