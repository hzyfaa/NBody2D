#ifndef APP_CONTROLS_H
#define APP_CONTROLS_H

#include "FixedStepScheduler.h"
#include "Renderer.h"
#include "Simulation.h"
#include "WorkPartition.h"
#include <SFML/Window/Event.hpp>
#include <chrono>

// Routes window events and drives fixed steps for the application loop.
template <typename Clock = std::chrono::steady_clock> class AppControls
{
  Simulation &simulation;
  Renderer &renderer;
  FixedStepScheduler<Clock> scheduler;

public:
  AppControls(Simulation &t_simulation, Renderer &t_renderer)
      : simulation(t_simulation), renderer(t_renderer)
  {
  }

  [[nodiscard]] bool isPaused() const { return scheduler.isPaused(); }

  // Returns true when the effective pause state changed.
  bool handleEvent(const sf::Event &event)
  {
    const bool was_paused = scheduler.isPaused();
    if (!renderer.editingBody() && event.type == sf::Event::KeyPressed)
    {
      if (event.key.code == sf::Keyboard::Space)
        scheduler.togglePause();
      else if (event.key.code == sf::Keyboard::Period)
        scheduler.requestStep();
      else if (event.key.code == sf::Keyboard::R)
        renderer.resetCamera();
    }
    renderer.handleEvent(event);
    // Per event, so a panel opened and closed in one poll still resets.
    scheduler.setSuspended(renderer.editingBody());
    return scheduler.isPaused() != was_paused;
  }

  void advance(const WorkExecutor &executor = SerialExecutor{})
  {
    scheduler.advance(
        [&]
        {
          // Empty quadtree bounds are non-finite.
          if (!simulation.bodies.empty())
            simulation.update(executor);
        });
    renderer.updateTracking();
  }
};

#endif
