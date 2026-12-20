#ifndef RENDERER_H
#define RENDERER_H
#include "Camera.h"
#include "LaunchPanel.h"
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
        launch_panel(t_size)
  {
  }

  void resetCamera();
  void handleEvent(const sf::Event &event);
  [[nodiscard]] bool editingLaunch() const { return launch_panel.isOpen(); }
  [[nodiscard]] const Body *selectedBody() const;
  [[nodiscard]] static std::string formatBodyValues(const Body &body);
  void update(sf::RenderWindow &window);

private:
  Simulation &simulation;
  Camera camera;
  LaunchPanel launch_panel;
  std::optional<Vec2> drag_start;
  std::optional<Vec2> pan_anchor;
  bool left_shift = false;
  bool right_shift = false;
  std::optional<std::size_t> selected_index;
  std::vector<sf::Vertex> body_vertices;

  void selectBodyAt(Vec2 cursor);
  void drawBodies(sf::RenderWindow &window);
  void drawSelection(sf::RenderWindow &window, const Body &body) const;
  void drawSpawnPreview(sf::RenderWindow &window) const;
};

#endif
