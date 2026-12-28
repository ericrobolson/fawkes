#pragma once
#include "fawkes.hpp"

namespace hands {
using U = std::uint32_t;
enum class Move : U { rock, paper, scissors };
enum class Result : U { tie, player, rival };
struct Throw {
  Move player, rival;
};
struct Revealed {
  Move player, rival;
};
struct Scored {
  Result winner;
};
struct State {
  U player = 0, rival = 0;
  Revealed last{};
  Result winner{};
  bool played = false;
};
using Game = fawkes::Game<State, fawkes::Commands<Throw>, fawkes::Events<Revealed, Scored>>;
inline auto build(U) {
  return Game::builder({})
      .command<Throw>([](auto &c) {
        c.require([](const State &s, Throw t) {
           return s.player < 3 && s.rival < 3 && t.player <= Move::scissors &&
                  t.rival <= Move::scissors;
         }).emit([](const State &, Throw t) { return Revealed{t.player, t.rival}; });
      })
      .event<Revealed>([](auto &e) {
        e.reduce([](State &s, Revealed r) {
           s.last = r;
           s.played = true;
         }).react([](const State &, Revealed r) {
          return Scored{static_cast<Result>((U(r.player) + 3 - U(r.rival)) % 3)};
        });
      })
      .event<Scored>([](auto &e) {
        e.reduce([](State &s, Scored r) {
          s.winner = r.winner;
          if (r.winner == Result::player)
            ++s.player;
          if (r.winner == Result::rival)
            ++s.rival;
        });
      })
      .build();
}
inline auto act(Game::Session &s, U a, U b) { return s.submit(Throw{Move(a), Move(b)}); }
inline U read(const State &s, U field, U) {
  switch (field) {
  case 0:
    return s.player;
  case 1:
    return s.rival;
  case 2:
    return U(s.last.player);
  case 3:
    return U(s.last.rival);
  case 4:
    return U(s.winner);
  default:
    return s.played;
  }
}
} // namespace hands
#ifndef FAWKES_TEST_GAMES
namespace demo = hands;
#endif
