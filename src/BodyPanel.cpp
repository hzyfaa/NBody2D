#include "BodyPanel.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <ios>
#include <locale>
#include <span>
#include <sstream>
#include <string>

namespace
{
struct Layout
{
  sf::Vector2f size, origin;
  sf::FloatRect cancel_button, apply_button;

  Layout(sf::Vector2f t_center, std::size_t t_count)
      : size(400, 180 + 70 * t_count), origin(t_center - size * 0.5f),
        cancel_button(24, size.y - 66, 168, 42),
        apply_button(208, size.y - 66, 168, 42)
  {
  }

  sf::FloatRect input(std::size_t index) const
  {
    return {132, 92 + 70.0f * index, 244, 42};
  }
};

struct Property
{
  const char *label;
  float minimum, maximum;
};
constexpr Property properties[] = {
    {"Mass", 0.01f, 1000000},    {"Radius", 0.1f, 100},
    {"Position X", -1e6f, 1e6f}, {"Position Y", -1e6f, 1e6f},
    {"Velocity X", -1e6f, 1e6f}, {"Velocity Y", -1e6f, 1e6f}};

const sf::Color accent(135, 222, 247), muted(168, 190, 208);
const sf::Color edge(65, 88, 108), error(255, 150, 132);

void drawBox(sf::RenderTarget &target, sf::Vector2f origin, sf::FloatRect rect,
             sf::Color color, sf::Color border)
{
  sf::RectangleShape shape({rect.width, rect.height});
  shape.setPosition(origin + sf::Vector2f(rect.left, rect.top));
  shape.setFillColor(color);
  shape.setOutlineThickness(-1);
  shape.setOutlineColor(border);
  target.draw(shape);
}

void drawLabel(sf::RenderTarget &target, const sf::Font &font,
               sf::Vector2f position, const std::string &text, unsigned size,
               sf::Color color)
{
  sf::Text line(text, font, size);
  line.setPosition(position);
  line.setFillColor(color);
  target.draw(line);
}

std::string formatValue(float value)
{
  if (std::abs(value) <= 1e6f && value == std::trunc(value))
    return std::format("{:.0f}", value);
  return std::format("{}", value);
}

// Older Apple toolchains lack std::from_chars for float.
bool parseValue(const std::string &field, float &value)
{
  std::istringstream stream(field);
  stream.imbue(std::locale::classic());
  stream >> std::noskipws >> value;
  // Libraries disagree on underflow, so reject every value too small to be
  // a normal float.
  const bool underflow = std::fpclassify(value) == FP_SUBNORMAL ||
                         (value == 0 && field.find_first_of("123456789") <
                                            field.find_first_of("eE"));
  return !stream.fail() && stream.eof() && !underflow;
}
} // namespace

void BodyPanel::focus(std::size_t field)
{
  active = field;
  select_all = true;
  invalid = false;
}

void BodyPanel::showLaunch()
{
  target_index.reset();
  show({launch_mass, launch_radius});
}

void BodyPanel::showSelected(std::size_t index, const Body &body)
{
  target_index = index;
  show({body.mass, body.radius, body.position.x, body.position.y,
        body.velocity.x, body.velocity.y});
}

void BodyPanel::show(std::array<float, 6> values)
{
  open = true;
  original = values;
  for (std::size_t i = 0; i < fieldCount(); ++i)
    fields[i] = formatValue(values[i]);
  focus(0);
}

void BodyPanel::apply(std::span<Body> bodies)
{
  auto draft = original;
  for (std::size_t i = 0; i < fieldCount(); ++i)
  {
    const auto &field = fields[i];
    // An orbit can take an unchanged coordinate beyond the input limits.
    if (field == formatValue(original[i]) && std::isfinite(original[i]))
      continue;
    if (!parseValue(field, draft[i]) || !std::isfinite(draft[i]) ||
        draft[i] < properties[i].minimum || draft[i] > properties[i].maximum)
    {
      focus(i);
      invalid = true;
      return;
    }
  }
  if (!target_index)
  {
    launch_mass = draft[0];
    launch_radius = draft[1];
  }
  else if (*target_index < bodies.size())
  {
    Body &body = bodies[*target_index];
    body.mass = draft[0];
    body.radius = draft[1];
    body.position = {draft[2], draft[3]};
    body.velocity = {draft[4], draft[5]};
  }
  open = false;
}

void BodyPanel::handleEvent(const sf::Event &event, std::span<Body> bodies)
{
  if (event.type == sf::Event::MouseButtonPressed &&
      event.mouseButton.button == sf::Mouse::Left)
    handleClick(event.mouseButton, bodies);
  else if (event.type == sf::Event::KeyPressed)
    handleKey(event.key, bodies);
  else if (event.type == sf::Event::TextEntered)
    handleText(event.text.unicode);
}

void BodyPanel::handleClick(const sf::Event::MouseButtonEvent &click,
                            std::span<Body> bodies)
{
  const Layout layout(center, fieldCount());
  const auto point = sf::Vector2f(click.x, click.y) - layout.origin;
  for (std::size_t i = 0; i < fieldCount(); ++i)
    if (layout.input(i).contains(point))
      focus(i);
  if (layout.apply_button.contains(point))
    apply(bodies);
  else if (layout.cancel_button.contains(point))
    open = false;
}

void BodyPanel::handleKey(const sf::Event::KeyEvent &press,
                          std::span<Body> bodies)
{
  const auto key = press.code;
  if (key == sf::Keyboard::Escape)
    open = false;
  else if (key == sf::Keyboard::Enter)
    apply(bodies);
  else if (key == sf::Keyboard::Tab)
    focus((active + (press.shift ? fieldCount() - 1 : 1)) % fieldCount());
  else if (key == sf::Keyboard::A && (press.control || press.system))
    focus(active);
  else if (key == sf::Keyboard::Backspace || key == sf::Keyboard::Delete)
  {
    auto &text = fields[active];
    if (select_all)
      text.clear();
    else if (!text.empty())
      text.pop_back();
    select_all = invalid = false;
  }
}

void BodyPanel::handleText(sf::Uint32 c)
{
  auto &text = fields[active];
  // The E shortcut also emits a text event. Exponents need a mantissa.
  if ((c == 'e' || c == 'E') && (select_all || text.empty()))
    return;
  if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '-' ||
      c == '+')
  {
    if (select_all)
      text.clear();
    if (text.size() < 15)
      text += static_cast<char>(c);
    select_all = invalid = false;
  }
}

void BodyPanel::draw(sf::RenderTarget &target, const sf::Font &font) const
{
  const Layout layout(center, fieldCount());
  const auto origin = layout.origin;
  auto box = [&](sf::FloatRect rect, sf::Color color,
                 sf::Color border = sf::Color::Transparent)
  { drawBox(target, origin, rect, color, border); };
  auto label = [&](const std::string &text, float x, float y, unsigned size,
                   sf::Color color)
  { drawLabel(target, font, origin + sf::Vector2f(x, y), text, size, color); };

  box({-origin, sf::Vector2f(target.getSize())}, {0, 4, 10, 165});
  box({{}, layout.size}, {13, 23, 34}, edge);
  label(target_index ? "Edit selected body" : "Launch settings", 24, 16, 26,
        sf::Color::White);
  label(target_index ? "Position and velocity in simulation units"
                     : "Applies to new bodies only",
        24, 51, 17, muted);
  for (std::size_t i = 0; i < fieldCount(); ++i)
    drawField(target, font, origin, layout.input(i), i);
  box(layout.cancel_button, {25, 40, 55}, edge);
  box(layout.apply_button, accent);
  label("Cancel", 80, layout.cancel_button.top + 8, 19, sf::Color::White);
  label("Apply", 269, layout.apply_button.top + 8, 19, {6, 22, 34});
}

void BodyPanel::drawField(sf::RenderTarget &target, const sf::Font &font,
                          sf::Vector2f origin, sf::FloatRect rect,
                          std::size_t index) const
{
  auto box = [&](sf::FloatRect area, sf::Color color,
                 sf::Color border = sf::Color::Transparent)
  { drawBox(target, origin, area, color, border); };
  auto label = [&](const std::string &text, float x, float y, unsigned size,
                   sf::Color color)
  { drawLabel(target, font, origin + sf::Vector2f(x, y), text, size, color); };

  const auto &property = properties[index];
  const bool focused = active == index;
  const auto color = focused ? (invalid ? error : accent) : edge;
  label(property.label, 24, rect.top + 7, 20, sf::Color::White);
  box(rect, {6, 14, 23}, color);
  const float x = rect.left + 12;
  const float width = sf::Text(fields[index], font, 20)
                          .findCharacterPos(fields[index].size())
                          .x;
  if (focused && select_all)
    box({x - 2, rect.top + 7, width + 6, 28}, {36, 82, 112});
  else if (focused)
    box({x + width + 2, rect.top + 10, 1, 22}, accent);
  label(fields[index], x, rect.top + 7, 20, sf::Color::White);
  const bool show_error = focused && invalid;
  label(std::format("{}{} to {}", show_error ? "Enter " : "",
                    formatValue(property.minimum),
                    formatValue(property.maximum)),
        rect.left, rect.top + 44, 15, show_error ? error : muted);
}
