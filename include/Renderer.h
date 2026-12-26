#ifndef RENDERER_H
#define RENDERER_H

#include "InteractionController.h"
#include "Simulation.h"

#include <SFML/Graphics.hpp>
#include <string>
#include <vector>

class Renderer
{
public:
  Renderer(const Simulation &t_simulation,
           const InteractionController &t_interaction)
      : simulation(t_simulation), interaction(t_interaction)
  {
  }

  [[nodiscard]] static std::string formatBodyValues(const Body &body);
  void draw(sf::RenderWindow &window);

private:
  const Simulation &simulation;
  const InteractionController &interaction;
  std::vector<sf::Vertex> body_vertices;

  void drawBodies(sf::RenderWindow &window);
  void drawSelection(sf::RenderWindow &window, const Body &body) const;
  sf::FloatRect drawRing(sf::RenderWindow &window, const Body &body) const;
  void drawReadout(sf::RenderWindow &window, const Body &body,
                   const sf::FloatRect &ring) const;
  void drawSpawnPreview(sf::RenderWindow &window) const;
};

#endif
