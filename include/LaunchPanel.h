#ifndef LAUNCH_PANEL_H
#define LAUNCH_PANEL_H

#include <SFML/Graphics.hpp>
#include <array>
#include <cstddef>
#include <string>

class LaunchPanel
{
public:
  explicit LaunchPanel(sf::Vector2u t_size);

  [[nodiscard]] bool isOpen() const { return open; }
  [[nodiscard]] float mass() const { return values[0]; }
  [[nodiscard]] float radius() const { return values[1]; }

  void show();
  void handleEvent(const sf::Event &event);
  void draw(sf::RenderTarget &target, const sf::Font &font) const;

private:
  sf::Vector2f origin;
  std::array<float, 2> values{1, 1};
  std::array<std::string, 2> fields;
  std::size_t active = 0;
  bool open = false;
  bool select_all = false;
  bool invalid = false;

  void focus(std::size_t field);
  void apply();
};

#endif
