#pragma once
#include "fawkes.hpp"
#include <array>

namespace four {
using U = std::uint32_t;
struct Drop {
  U column;
};
struct Placed {
  U cell, player;
};
struct Finished {
  U result;
};
struct State {
  std::array<U, 42> board{};
  std::array<U, 7> height{};
  U moves = 0, result = 0;
};
using Game = fawkes::Game<State, fawkes::Commands<Drop>, fawkes::Events<Placed, Finished>>;
// Rows start at the bottom. Check each possible four-cell segment through the last move.
inline bool wins(const State &s, U cell) {
  using I = std::int32_t;
  const I x = I(cell % 7), y = I(cell / 7);
  for (auto [dx, dy] : {std::pair{1, 0}, {0, 1}, {1, 1}, {1, -1}}) {
    I run = 0;
    for (I d = -3; d <= 3; ++d) {
      const I c = x + dx * d, r = y + dy * d;
      if (c >= 0 && c < 7 && r >= 0 && r < 6 && s.board[U(r * 7 + c)] == s.board[cell]) {
        if (++run == 4)
          return true;
      } else
        run = 0;
    }
  }
  return false;
}
inline auto build(U) {
  return Game::builder({})
      .command<Drop>([](auto &c) {
        c.require([](const State &s, Drop d) {
           return !s.result && d.column < 7 && s.height[d.column] < 6;
         }).emit([](const State &s, Drop d) {
          return Placed{7 * s.height[d.column] + d.column, 1 + s.moves % 2};
        });
      })
      .event<Placed>([](auto &e) {
        e.reduce([](State &s, Placed p) {
           s.board[p.cell] = p.player;
           ++s.height[p.cell % 7];
           ++s.moves;
         })
            .when(
                [](const State &s, Placed p) { return s.moves == 42 || wins(s, p.cell); },
                [](const State &s, Placed p) { return Finished{wins(s, p.cell) ? p.player : 3u}; });
      })
      .event<Finished>([](auto &e) { e.reduce([](State &s, Finished f) { s.result = f.result; }); })
      .build();
}
inline auto act(Game::Session &s, U col, U) { return s.submit(Drop{col}); }
inline U read(const State &s, U field, U i) {
  if (field == 0)
    return s.result;
  if (field == 1)
    return 1 + s.moves % 2;
  return i < 42 ? s.board[i] : 0;
}
} // namespace four
#ifndef FAWKES_TEST_GAMES
namespace demo = four;
#endif
