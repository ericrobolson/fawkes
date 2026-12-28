#pragma once
#include "fawkes.hpp"
#include <algorithm>
#include <array>

namespace siege {
using U = std::uint32_t;
enum class Suit : U { flame, tide, leaf, bolt };
enum class Ending : U { playing, victory, extinguished, exhausted };
struct Card {
  Suit suit;
  U power;
};
struct Play {
  U slot;
};
struct Swap {
  U slot;
};
struct Exchanged {
  U slot;
};
struct Played {
  U slot;
  Card card;
};
struct Volley {
  U damage, ward, heal;
};
struct Breached {};
struct Retaliated {
  U loss;
};
struct Ended {
  Ending outcome;
};
constexpr std::array<U, 3> walls{16, 21, 25};
struct State {
  std::array<Card, 24> deck{};
  U next = 7, turn = 0, gate = 0, wall = walls[0], light = 14;
  Card first{};
  Volley last{};
  U loss = 0;
  bool exchanged = false;
  Ending outcome = Ending::playing;
};
using Game = fawkes::Game<State, fawkes::Commands<Play, Swap>,
                          fawkes::Events<Exchanged, Played, Volley, Breached, Retaliated, Ended>>;

// Slots 0..5 hold the two hands. Slot 6 is the shared reserve. Power zero marks an empty slot.
inline State deal(U seed) {
  State s;
  for (U i = 0; i < 24; ++i)
    s.deck[i] = {Suit(i % 4), 1 + i / 8};
  std::uint64_t n = 1 + seed % 2147483646u;
  for (U i = 24; i > 1; --i) {
    n = n * 48271 % 2147483647;
    std::swap(s.deck[i - 1], s.deck[n % i]);
  }
  return s;
}
inline bool available(const State &s, U slot) {
  return s.outcome == Ending::playing && slot / 3 == s.turn % 2 && s.deck[slot].power;
}
inline Volley combine(Card a, Card b) {
  Volley v{a.suit == b.suit ? 0u : 2u, a.suit == b.suit ? 4u : 0u, 0};
  for (auto card : {a, b}) {
    v.damage += card.power;
    switch (card.suit) {
    case Suit::flame:
      v.damage += 2;
      break;
    case Suit::tide:
      v.ward += 3;
      break;
    case Suit::leaf:
      v.heal += 2;
      break;
    case Suit::bolt:
      if (a.suit != b.suit)
        v.damage += 3;
      break;
    }
  }
  return v;
}
inline auto build(U seed) {
  return Game::builder(deal(seed))
      .command<Swap>([](auto &c) {
        c.require([](const State &s, Swap a) {
           return !s.exchanged && available(s, a.slot);
         }).emit([](const State &, Swap a) { return Exchanged{a.slot}; });
      })
      .event<Exchanged>([](auto &e) {
        e.reduce([](State &s, Exchanged a) {
          std::swap(s.deck[a.slot], s.deck[6]);
          s.exchanged = true;
        });
      })
      .command<Play>([](auto &c) {
        c.require([](const State &s, Play a) {
           return available(s, a.slot);
         }).emit([](const State &s, Play a) { return Played{a.slot, s.deck[a.slot]}; });
      })
      .event<Played>([](auto &e) {
        e.reduce([](State &s, Played p) {
           if (s.turn % 2 == 0)
             s.first = p.card;
           s.deck[p.slot] = s.next < 24 ? s.deck[s.next++] : Card{};
           ++s.turn;
         })
            .when([](const State &s, Played) { return s.turn % 2 == 0; },
                  [](const State &s, Played p) { return combine(s.first, p.card); });
      })
      .event<Volley>([](auto &e) {
        e.reduce([](State &s, Volley v) {
           s.last = v;
           s.loss = 0;
           s.wall -= std::min(s.wall, v.damage);
           s.light = std::min(14u, s.light + v.heal);
           s.exchanged = false;
         })
            .when([](const State &s, Volley) { return !s.wall; },
                  [](const State &, Volley) { return Breached{}; })
            .when([](const State &s, Volley) { return s.wall != 0; },
                  [](const State &s, Volley v) {
                    const U attack = 4 + s.gate;
                    return Retaliated{attack - std::min(attack, v.ward)};
                  });
      })
      .event<Breached>([](auto &e) {
        e.reduce([](State &s, Breached) {
           if (++s.gate < walls.size())
             s.wall = walls[s.gate];
         })
            .when([](const State &s, Breached) { return s.gate == 3 || s.turn == 22; },
                  [](const State &s, Breached) {
                    return Ended{s.gate == 3 ? Ending::victory : Ending::exhausted};
                  });
      })
      .event<Retaliated>([](auto &e) {
        e.reduce([](State &s, Retaliated r) {
           s.loss = std::min(s.light, r.loss);
           s.light -= s.loss;
         })
            .when([](const State &s, Retaliated) { return !s.light || s.turn == 22; },
                  [](const State &s, Retaliated) {
                    return Ended{s.light ? Ending::exhausted : Ending::extinguished};
                  });
      })
      .event<Ended>([](auto &e) { e.reduce([](State &s, Ended end) { s.outcome = end.outcome; }); })
      .invariant([](const State &s) {
        return s.light <= 14 && s.next <= 24 && s.turn <= 22 &&
               (s.gate < 3 ? s.wall <= walls[s.gate] : s.gate == 3 && !s.wall);
      })
      .build();
}
inline auto act(Game::Session &s, U slot, U swap) {
  return swap ? s.submit(Swap{slot}) : s.submit(Play{slot});
}
inline U read(const State &s, U field, U i) {
  switch (field) {
  case 0:
    return U(s.outcome);
  case 1:
    return s.turn;
  case 2:
    return s.gate;
  case 3:
    return s.wall;
  case 4:
    return s.light;
  case 5:
    return s.exchanged;
  case 6:
    return i < 7 ? U(s.deck[i].suit) : U(s.first.suit);
  case 7:
    return i < 7 ? s.deck[i].power : s.first.power;
  case 8:
    return s.gate < 3 ? walls[s.gate] : 0;
  case 9:
    return s.last.damage;
  case 10:
    return s.last.ward;
  case 11:
    return s.last.heal;
  case 12:
    return s.loss;
  default:
    return 0;
  }
}
} // namespace siege
#ifndef FAWKES_TEST_GAMES
namespace demo = siege;
#endif
