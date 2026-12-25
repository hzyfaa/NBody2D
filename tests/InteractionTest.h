#ifndef INTERACTION_TEST_H
#define INTERACTION_TEST_H

#include "Body.h"
#include <SFML/Window/Event.hpp>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

inline void check(bool passed, const char *name)
{
  if (!passed)
  {
    std::fprintf(stderr, "%s failed\n", name);
    std::exit(EXIT_FAILURE);
  }
}

struct ManualClock
{
  using time_point =
      std::chrono::time_point<ManualClock, std::chrono::nanoseconds>;
  static inline time_point current{};
  static time_point now() { return current; }
};

inline bool sameBody(const Body &a, const Body &b)
{
  using Fields = std::array<std::uint32_t, 10>;
  for (float value : std::bit_cast<std::array<float, 10>>(a))
    if (!std::isfinite(value))
      return false;
  return std::bit_cast<Fields>(a) == std::bit_cast<Fields>(b);
}

// Event helpers return whatever the target's handleEvent returns.
template <typename Target>
auto key(Target &target, sf::Event::EventType type, sf::Keyboard::Key code)
{
  sf::Event event{};
  event.type = type;
  event.key.code = code;
  return target.handleEvent(event);
}

template <typename Target> void typeText(Target &target, std::string_view text)
{
  for (char c : text)
  {
    sf::Event event{};
    event.type = sf::Event::TextEntered;
    event.text.unicode = c;
    target.handleEvent(event);
  }
}

template <typename Target>
auto button(Target &target, sf::Event::EventType type, sf::Mouse::Button which,
            int x, int y)
{
  sf::Event event{};
  event.type = type;
  event.mouseButton = {which, x, y};
  return target.handleEvent(event);
}

template <typename Target> void selectAt(Target &target, int x, int y)
{
  key(target, sf::Event::KeyPressed, sf::Keyboard::LShift);
  button(target, sf::Event::MouseButtonPressed, sf::Mouse::Left, x, y);
  key(target, sf::Event::KeyReleased, sf::Keyboard::LShift);
  button(target, sf::Event::MouseButtonReleased, sf::Mouse::Left, x, y);
}

#endif
