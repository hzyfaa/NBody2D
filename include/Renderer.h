#ifndef RENDERER_H
#define RENDERER_H
#include "Camera.h"
#include "Simulation.h"
#include <SFML/Graphics.hpp>
#include <optional>
#include <vector>

class Renderer
{
public:
  Renderer(sf::Vector2u t_size, Simulation &t_simulation)
      : simulation(t_simulation), camera(Vec2(t_size.x, t_size.y))
  {
  }

  void resetCamera();
  void handleMouseEvent(const sf::Event &event);
  void update(sf::RenderWindow &window);

private:
  Simulation &simulation;
  Camera camera;
  std::optional<Vec2> drag_start;
  std::optional<Vec2> pan_anchor;
  std::vector<sf::Vertex> body_vertices;

  void drawBodies(sf::RenderWindow &window);
  void drawSpawnPreview(sf::RenderWindow &window) const;
};

#endif
