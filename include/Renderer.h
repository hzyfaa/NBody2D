#ifndef RENDERER_H
#define RENDERER_H
#include "BodyPanel.h"
#include "Camera.h"
#include "Simulation.h"
#include <SFML/Graphics.hpp>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class Renderer
{
public:
  Renderer(sf::Vector2u t_size, Simulation &t_simulation)
      : simulation(t_simulation), camera(Vec2(t_size.x, t_size.y)),
        body_panel(t_size)
  {
  }

  void resetCamera();
  void updateTracking();
  void handleEvent(const sf::Event &event);
  [[nodiscard]] bool editingBody() const { return body_panel.isOpen(); }
  [[nodiscard]] const Body *selectedBody() const;
  [[nodiscard]] static std::string formatBodyValues(const Body &body);
  void update(sf::RenderWindow &window);

private:
  Simulation &simulation;
  Camera camera;
  BodyPanel body_panel;
  std::optional<Vec2> drag_start;
  std::optional<Vec2> pan_anchor;
  bool left_shift = false;
  bool right_shift = false;
  std::optional<std::size_t> selected_index;
  bool tracking = false;
  std::vector<sf::Vertex> body_vertices;

  void selectBodyAt(Vec2 cursor);
  void drawBodies(sf::RenderWindow &window);
  void drawSelection(sf::RenderWindow &window, const Body &body) const;
  void drawSpawnPreview(sf::RenderWindow &window) const;
};

#endif
