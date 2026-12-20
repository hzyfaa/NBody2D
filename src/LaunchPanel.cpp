#include "LaunchPanel.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <system_error>

namespace
{
const sf::Vector2f panel_size{400, 320};
const sf::FloatRect inputs[] = {{132, 92, 244, 42}, {132, 162, 244, 42}};
const sf::FloatRect cancel_button{24, 254, 168, 42};
const sf::FloatRect apply_button{208, 254, 168, 42};

struct Property
{
  const char *label;
  float minimum, maximum;
};
constexpr Property properties[] = {{"Mass", 0.01f, 1000000},
                                   {"Radius", 0.1f, 100}};
} // namespace

LaunchPanel::LaunchPanel(sf::Vector2u t_size)
    : origin((sf::Vector2f(t_size) - panel_size) * 0.5f)
{
}

void LaunchPanel::focus(std::size_t field)
{
  active = field;
  select_all = true;
  invalid = false;
}

void LaunchPanel::show()
{
  open = true;
  for (std::size_t i = 0; i < values.size(); ++i)
    fields[i] = std::format("{}", values[i]);
  focus(0);
}

void LaunchPanel::apply()
{
  std::array<float, 2> draft{};
  for (std::size_t i = 0; i < fields.size(); ++i)
  {
    const auto &field = fields[i];
    const char *end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, draft[i]);
    if (result.ec != std::errc{} || result.ptr != end ||
        !std::isfinite(draft[i]) || draft[i] < properties[i].minimum ||
        draft[i] > properties[i].maximum)
    {
      focus(i);
      invalid = true;
      return;
    }
  }
  values = draft;
  open = false;
}

void LaunchPanel::handleEvent(const sf::Event &event)
{
  auto &text = fields[active];
  if (event.type == sf::Event::MouseButtonPressed &&
      event.mouseButton.button == sf::Mouse::Left)
  {
    const auto point =
        sf::Vector2f(event.mouseButton.x, event.mouseButton.y) - origin;
    for (std::size_t i = 0; i < fields.size(); ++i)
      if (inputs[i].contains(point))
        focus(i);
    if (apply_button.contains(point))
      apply();
    else if (cancel_button.contains(point))
      open = false;
  }
  else if (event.type == sf::Event::KeyPressed)
  {
    const auto key = event.key.code;
    if (key == sf::Keyboard::Escape)
      open = false;
    else if (key == sf::Keyboard::Enter)
      apply();
    else if (key == sf::Keyboard::Tab)
      focus(1 - active);
    else if (key == sf::Keyboard::A && (event.key.control || event.key.system))
      focus(active);
    else if (key == sf::Keyboard::Backspace || key == sf::Keyboard::Delete)
    {
      if (select_all)
        text.clear();
      else if (!text.empty())
        text.pop_back();
      select_all = invalid = false;
    }
  }
  else if (event.type == sf::Event::TextEntered)
  {
    const auto c = event.text.unicode;
    if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' ||
        c == '-' || c == '+')
    {
      if (select_all)
        text.clear();
      if (text.size() < 15)
        text += static_cast<char>(c);
      select_all = invalid = false;
    }
  }
}

void LaunchPanel::draw(sf::RenderTarget &target, const sf::Font &font) const
{
  const sf::Color accent(135, 222, 247), muted(168, 190, 208);
  const sf::Color edge(65, 88, 108), error(255, 150, 132);
  auto box = [&](sf::FloatRect rect, sf::Color color,
                 sf::Color border = sf::Color::Transparent)
  {
    sf::RectangleShape shape({rect.width, rect.height});
    shape.setPosition(origin + sf::Vector2f(rect.left, rect.top));
    shape.setFillColor(color);
    shape.setOutlineThickness(-1);
    shape.setOutlineColor(border);
    target.draw(shape);
  };
  auto label = [&](const std::string &text, float x, float y, unsigned size,
                   sf::Color color)
  {
    sf::Text line(text, font, size);
    line.setPosition(origin + sf::Vector2f(x, y));
    line.setFillColor(color);
    target.draw(line);
  };

  box({-origin, sf::Vector2f(target.getSize())}, {0, 4, 10, 165});
  box({{}, panel_size}, {13, 23, 34}, edge);
  label("Launch settings", 24, 16, 26, sf::Color::White);
  label("Applies to new bodies only", 24, 51, 17, muted);
  for (std::size_t i = 0; i < fields.size(); ++i)
  {
    const auto &rect = inputs[i];
    const auto &property = properties[i];
    const bool focused = active == i;
    const auto color = focused ? (invalid ? error : accent) : edge;
    label(property.label, 24, rect.top + 7, 20, sf::Color::White);
    box(rect, {6, 14, 23}, color);
    const float x = rect.left + 12;
    const float width =
        sf::Text(fields[i], font, 20).findCharacterPos(fields[i].size()).x;
    if (focused && select_all)
      box({x - 2, rect.top + 7, width + 6, 28}, {36, 82, 112});
    else if (focused)
      box({x + width + 2, rect.top + 10, 1, 22}, accent);
    label(fields[i], x, rect.top + 7, 20, sf::Color::White);
    const bool show_error = focused && invalid;
    label(std::format("{}{} to {:.0f}", show_error ? "Enter " : "",
                      property.minimum, property.maximum),
          rect.left, rect.top + 44, 15, show_error ? error : muted);
  }
  box(cancel_button, {25, 40, 55}, edge);
  box(apply_button, accent);
  label("Cancel", 80, 262, 19, sf::Color::White);
  label("Apply", 269, 262, 19, {6, 22, 34});
}
