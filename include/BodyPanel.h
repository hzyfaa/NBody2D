#ifndef BODY_PANEL_H
#define BODY_PANEL_H

#include "Body.h"

#include <SFML/Graphics.hpp>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>

class BodyPanel
{
public:
  explicit BodyPanel(sf::Vector2u t_size) : center(sf::Vector2f(t_size) * 0.5f)
  {
  }

  [[nodiscard]] bool isOpen() const { return open; }
  [[nodiscard]] float launchMass() const { return launch_mass; }
  [[nodiscard]] float launchRadius() const { return launch_radius; }

  void showLaunch();
  void showSelected(std::size_t index, const Body &body);
  void handleEvent(const sf::Event &event, std::span<Body> bodies);
  void draw(sf::RenderTarget &target, const sf::Font &font) const;

private:
  sf::Vector2f center;
  float launch_mass = 1, launch_radius = 1;
  std::optional<std::size_t> target_index;
  std::array<float, 6> original{};
  std::array<std::string, 6> fields;
  std::size_t active = 0;
  bool open = false;
  bool select_all = false;
  bool invalid = false;

  [[nodiscard]] std::size_t fieldCount() const { return target_index ? 6 : 2; }
  void show(std::array<float, 6> values);
  void focus(std::size_t field);
  void apply(std::span<Body> bodies);
  void handleClick(const sf::Event::MouseButtonEvent &click,
                   std::span<Body> bodies);
  void handleKey(const sf::Event::KeyEvent &press, std::span<Body> bodies);
  void handleText(sf::Uint32 c);
  void drawField(sf::RenderTarget &target, const sf::Font &font,
                 sf::Vector2f origin, sf::FloatRect rect,
                 std::size_t index) const;
};

#endif
