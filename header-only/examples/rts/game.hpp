#pragma once
#include "fawkes.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace rts {
using U = std::uint32_t;
constexpr U width = 1024, height = 576, center = 512, middle = 288;
constexpr U max_units = 50000;
struct Point {
  U x, y;
  bool operator==(const Point &) const = default;
};
struct Unit {
  Point pos;
  U hp;
  bool hit;
  bool operator==(const Unit &) const = default;
};
struct State {
  std::vector<Unit> units;
  Point rally{center, middle};
  U tick = 0;
  std::array<U, 2> control{}, score{}, kills{};
  bool operator==(const State &) const = default;
};
struct Order {
  Point target;
};
struct Tick {};
struct Ordered {
  Point target;
};
struct Advanced {};
struct Secured {
  U team;
};
using Game =
    fawkes::Game<State, fawkes::Commands<Order, Tick>, fawkes::Events<Ordered, Advanced, Secured>>;

// A fixed formation per id keeps replay independent of clocks and random sources.
inline Unit spawn(U i) {
  const U id = i / 2;
  const U x = 24 + (id * 73) % 175;
  return {{i % 2 ? width - 1 - x : x, 24 + (id * 137) % 528}, 4, false};
}
inline U approach(U from, U to) {
  return from < to ? from + std::min(3u, to - from) : from - std::min(3u, from - to);
}
inline U distance(U a, U b) { return std::max(a, b) - std::min(a, b); }

// One tile of padding avoids boundary branches in the 3x3 targeting neighborhood.
constexpr U stride = width / 32 + 2, cells = stride * (height / 32 + 2);
inline U tile(Point p) { return (p.y / 32 + 1) * stride + p.x / 32 + 1; }

inline fawkes::Error advance(State &s, Advanced) {
  constexpr U limit = std::numeric_limits<U>::max();
  if (s.tick == limit)
    return fawkes::Error::overflow;
  ++s.tick;
  s.control = {};
  const U count = static_cast<U>(s.units.size());
  std::array<std::array<U, cells>, 2> head{};
  std::vector<U> next(count), damage(count);
  for (U i = 0; i < count; ++i) {
    auto &u = s.units[i];
    const U id = i / 2, team = i % 2;
    const Point goal = team ? Point{center, middle} : s.rally;
    // Formation offsets fit in the padded map around every legal rally point.
    u.pos.x = approach(u.pos.x, goal.x + (id * 53 + team * 31) % 129 - 64);
    u.pos.y = approach(u.pos.y, goal.y + (id * 97 + team * 23) % 145 - 72);
    u.hit = false;
    auto &first = head[team][tile(u.pos)];
    next[i] = first;
    first = i + 1;
  }
  // Stagger fire. Rotate through each tile's occupants before reusing a target.
  auto cursor = head;
  for (U i = 0; i < count; ++i) {
    if ((i / 2) % 6 != s.tick % 6)
      continue;
    const U enemy = 1 - i % 2, cell = tile(s.units[i].pos);
    for (U neighbor : {cell, cell - 1, cell + 1, cell - stride, cell + stride, cell - stride - 1,
                       cell + stride + 1, cell - stride + 1, cell + stride - 1}) {
      auto &target = cursor[enemy][neighbor];
      if (!target)
        continue;
      const U j = target - 1;
      ++damage[j];
      target = next[j] ? next[j] : head[enemy][neighbor];
      break;
    }
  }
  // Resolve all shots simultaneously. Destroyed units reinforce from their own edge.
  for (U i = 0; i < count; ++i) {
    auto &u = s.units[i];
    if (damage[i] >= u.hp) {
      auto &kills = s.kills[1 - i % 2];
      if (kills == limit)
        return fawkes::Error::overflow;
      ++kills;
      u = spawn(i);
    } else {
      u.hit = damage[i] != 0;
      u.hp -= damage[i];
      if (distance(u.pos.x, center) <= 52 && distance(u.pos.y, middle) <= 52)
        ++s.control[i % 2];
    }
  }
  return fawkes::Error::ok;
}

inline auto build(U count) {
  State initial;
  if (count <= max_units) {
    initial.units.reserve(count);
    for (U i = 0; i < count; ++i)
      initial.units.push_back(spawn(i));
  }
  return Game::builder(std::move(initial))
      .command<Order>([](auto &c) {
        c.require([](const State &, Order o) {
           return o.target.x < width && o.target.y < height;
         }).emit([](const State &, Order o) {
          return Ordered{
              {std::clamp(o.target.x, 64u, width - 65), std::clamp(o.target.y, 72u, height - 73)}};
        });
      })
      .event<Ordered>([](auto &e) { e.reduce([](State &s, Ordered o) { s.rally = o.target; }); })
      .command<Tick>([](auto &c) { c.emit([](const State &, Tick) { return Advanced{}; }); })
      .event<Advanced>([](auto &e) {
        e.reduce(advance).when(
            [](const State &s, Advanced) {
              return s.tick % 30 == 0 && s.control[0] != s.control[1];
            },
            [](const State &s, Advanced) {
              return Secured{s.control[0] > s.control[1] ? 0u : 1u};
            });
      })
      .event<Secured>([](auto &e) { e.reduce([](State &s, Secured e) { ++s.score[e.team]; }); })
      .invariant([](const State &s) {
        return s.units.size() >= 2 && s.units.size() <= max_units && s.units.size() % 2 == 0;
      })
      .build();
}
inline auto act(Game::Session &s, U action, U argument) {
  if (action == 0)
    return s.submit(Tick{});
  if (action != 1 || argument >= width * height)
    return fawkes::Error::rejected;
  return s.submit(Order{{argument % width, argument / width}});
}
inline U read(const State &s, U field, U i) {
  switch (field) {
  case 0:
    return s.tick;
  case 1:
    return static_cast<U>(s.units.size());
  case 2:
    return s.score[i % 2];
  case 3:
    return s.kills[i % 2];
  case 4:
    return s.control[i % 2];
  case 5:
    return s.rally.y * width + s.rally.x;
  case 6:
    if (i < s.units.size()) {
      const auto &u = s.units[i];
      return u.pos.y * width + u.pos.x + (U(u.hit) << 20);
    }
  }
  return 0;
}
} // namespace rts
#ifndef FAWKES_TEST_GAMES
namespace demo = rts;
#endif
