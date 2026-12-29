#pragma once
#include "fawkes.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <string>

namespace mooncall {
using I = std::int32_t;
using U = std::uint32_t;
using Index = std::size_t;

enum Type : I {
  Normal,
  Fire,
  Water,
  Electric,
  Grass,
  Ice,
  Fighting,
  Poison,
  Ground,
  Flying,
  Psychic,
  Bug,
  Rock,
  Ghost,
  Dragon,
  Dark,
  Steel
};
enum Skill : I { Volley, Tremor, Rain, Sun, Burn, Paralyze, Quick };
enum Ability : I { SwiftSwim = 1, Chlorophyll, Levitate };
enum Item : I { Leftovers = 1, Berry, ShellBell };

struct Build {
  I type = Normal, secondary = -1, coverage = Normal, skill = Volley, ability = 0, item = 0;
  // Final level-50 HP, physical attack/defense, special attack/defense, speed.
  std::array<I, 6> stats{150, 100, 100, 100, 100, 100};
};
using Roster = std::array<Build, 12>;
using Picks = std::array<I, 8>;
struct Action {
  I move = -2;  // CPU, switch (-1), Strike, Pulse, skill, Protect, Struggle
  I target = 0; // opposing slot for attacks, own reserve for switches
};
using Turn = std::array<Action, 4>;
struct Unit {
  Index id;
  I hp, item, status = 0;
  std::array<I, 4> pp{15, 15, 10, 10};
  bool guard = false;
  U chain = 0;
  bool operator==(const Unit &) const = default;
};
// Presentation can replay mid-turn replacements and item effects without
// parsing the human-readable log or predicting the final board.
enum class Kind { Used, Damage, Heal, Entered, Withdrew, Fainted, Status, Notice };
struct Report {
  Kind kind;
  Index slot;
  Unit unit;
  std::string text;
  bool operator==(const Report &) const = default;
};
struct Order {
  Index side, slot, actor;
  Action action;
};
struct State {
  Roster builds;
  std::array<std::array<Unit, 4>, 2> sides{};
  I turn = 1, weather = 0, duration = 0, result = 0;
  fawkes::Rng rng, ai;
  fawkes::Schedule<Order> queue{};
  std::optional<Order> next{};
  std::vector<Report> log{};
};

namespace detail {
constexpr U bit(I type) { return U{1} << type; }
constexpr U mask(std::initializer_list<I> types) {
  U m = 0;
  for (I type : types)
    m |= bit(type);
  return m;
}
// Per attacking type: weak targets, resisting targets, immune targets.
struct Matchup {
  U weak, resist, immune = 0;
};
constexpr Matchup chart[] = {
    {0, mask({Rock, Steel}), bit(Ghost)},
    {mask({Grass, Ice, Bug, Steel}), mask({Fire, Water, Rock, Dragon})},
    {mask({Fire, Ground, Rock}), mask({Water, Grass, Dragon})},
    {mask({Water, Flying}), mask({Electric, Grass, Dragon}), bit(Ground)},
    {mask({Water, Ground, Rock}), mask({Fire, Grass, Poison, Flying, Bug, Dragon, Steel})},
    {mask({Grass, Ground, Flying, Dragon}), mask({Fire, Water, Ice, Steel})},
    {mask({Normal, Ice, Rock, Dark, Steel}), mask({Poison, Flying, Psychic, Bug}), bit(Ghost)},
    {bit(Grass), mask({Poison, Ground, Rock, Ghost}), bit(Steel)},
    {mask({Fire, Electric, Poison, Rock, Steel}), mask({Grass, Bug}), bit(Flying)},
    {mask({Grass, Fighting, Bug}), mask({Electric, Rock, Steel})},
    {mask({Fighting, Poison}), mask({Psychic, Steel}), bit(Dark)},
    {mask({Grass, Psychic, Dark}), mask({Fire, Fighting, Poison, Flying, Ghost, Steel})},
    {mask({Fire, Ice, Flying, Bug}), mask({Fighting, Ground, Steel})},
    {mask({Psychic, Ghost}), mask({Dark, Steel}), bit(Normal)},
    {bit(Dragon), bit(Steel)},
    {mask({Psychic, Ghost}), mask({Fighting, Dark, Steel})},
    {mask({Ice, Rock}), mask({Fire, Water, Electric, Steel})}};

inline bool has(const Build &b, I type) { return type == b.type || type == b.secondary; }
// Quarter units represent both double weaknesses and double resistances exactly.
inline I quarters(I type, const Build &target) {
  if (type == Ground && target.ability == Levitate)
    return 0;
  auto row = chart[type];
  I n = 4;
  for (I defending : {target.type, target.secondary}) {
    if (defending < 0)
      continue;
    U flag = bit(defending);
    if (row.immune & flag)
      return 0;
    if (row.weak & flag)
      n *= 2;
    if (row.resist & flag)
      n /= 2;
  }
  return n;
}
inline I speed(const State &s, const Unit &u) {
  const Build &b = s.builds[u.id];
  I n = b.stats[5];
  if ((s.weather == 1 && b.ability == SwiftSwim) || (s.weather == 2 && b.ability == Chlorophyll))
    n *= 2;
  return u.status == 2 ? std::max(1, n / 4) : n;
}
constexpr U physical = mask({Normal, Fighting, Flying, Poison, Ground, Rock, Bug, Ghost, Steel});
struct Move {
  const char *name;
  I type, power;
};
inline Move move(const Build &b, I index) {
  if (index == 0)
    return {"Strike", b.type, 80};
  if (index == 1)
    return {"Pulse", b.coverage, 70};
  if (index == 3)
    return {"Protect", Normal, 0};
  if (index == 4)
    return {"Struggle", Normal, 50};
  const Move skills[] = {{"Volley", b.type, 85},   {"Tremor", Ground, 100}, {"Rain", Normal, 0},
                         {"Sun", Normal, 0},       {"Burn", Normal, 0},     {"Paralyze", Normal, 0},
                         {"Quick hit", Normal, 40}};
  return skills[b.skill];
}
// Struggle bypasses type checks. Keep previews and damage in quarter units.
inline I effectiveness(I index, I type, const Build &target) {
  return index == 4 ? 4 : quarters(type, target);
}
inline Index reserve(const State &s, Index side) {
  for (Index i = 2; i < 4; ++i)
    if (s.sides[side][i].hp)
      return i;
  return 4;
}
inline bool single_target(const Build &b, I index) {
  if (index == 3)
    return false;
  return index != 2 ||
         (b.skill != Volley && b.skill != Tremor && b.skill != Rain && b.skill != Sun);
}
inline bool legal(const State &s, const Turn &t) {
  if (s.result)
    return false;
  for (Index side = 0; side < 2; ++side) {
    I claimed = -1;
    for (Index slot = 0; slot < 2; ++slot) {
      const auto &u = s.sides[side][slot];
      const auto a = t[side * 2 + slot];
      if (!u.hp || a.move == -2)
        continue;
      if (a.move == -1) {
        if (a.target < 2 || a.target > 3 || claimed == a.target ||
            !s.sides[side][Index(a.target)].hp)
          return false;
        claimed = a.target;
      } else {
        if (a.move < 0 || a.move > 4 || a.target < 0 || a.target > 1)
          return false;
        if (a.target != 0 && !single_target(s.builds[u.id], a.move))
          return false;
        if (a.move == 4 ? *std::max_element(u.pp.begin(), u.pp.end()) > 0 : !u.pp[Index(a.move)])
          return false;
      }
    }
  }
  return true;
}
inline Action choose(State &s, const Unit &u, Index foe) {
  const auto &b = s.builds[u.id];
  Action best{4, 0};
  I score = -1;
  for (Index i = 0; i < 4; ++i) {
    if (!u.pp[i])
      continue;
    Move m = move(b, I(i));
    for (Index j = 0; j < 2; ++j) {
      const auto &v = s.sides[foe][j];
      if (!v.hp)
        continue;
      I value = quarters(m.type, s.builds[v.id]) * m.power * (has(b, m.type) ? 3 : 2) *
                I(s.ai.range(80, 120));
      if (value > score) {
        best = {I(i), single_target(b, I(i)) ? I(j) : 0};
        score = value;
      }
    }
  }
  return best;
}
struct TurnStarted {
  Turn choices;
};
struct Acted {
  Order order;
};
struct Replaced {
  Index side, slot, bench;
};
struct BerryUsed {
  Index side, slot;
};
struct Residuals {};
struct TurnEnded {};
using Game =
    fawkes::Game<State, fawkes::Commands<Turn>,
                 fawkes::Events<TurnStarted, Acted, Replaced, BerryUsed, Residuals, TurnEnded>>;

inline void schedule(State &s, const TurnStarted &start) {
  s.log.clear();
  for (Index i = 0; i < 4; ++i) {
    Index side = i / 2, slot = i % 2;
    auto &u = s.sides[side][slot];
    if (!u.hp)
      continue;
    Action a = start.choices[i];
    if (a.move == -2)
      a = choose(s, u, 1 - side);
    I priority = a.move == 3 ? 3 : (a.move == 2 && s.builds[u.id].skill == Quick ? 1 : 0);
    s.queue.add(Order{side, slot, u.id, a}, {.phase = a.move == -1 ? 0u : 1u,
                                             .priority = priority,
                                             .initiative = U(speed(s, u)),
                                             .tie_breaker = s.rng.next()});
  }
  s.next = s.queue.pop();
}
inline std::string tag(const Unit &u) {
  return std::string(u.id < 6 ? "A" : "B") + std::to_string(u.id % 6 + 1);
}
inline void report(State &s, Kind kind, const Unit &u, const std::string &message) {
  auto slot = &s.sides[u.id / 6][0] == &u ? 0u : 1u;
  s.log.push_back({kind, slot, u, tag(u) + message});
}
inline void replace(State &s, Replaced r) {
  auto &team = s.sides[r.side];
  auto &u = team[r.slot];
  u.guard = false;
  u.chain = 0;
  std::swap(u, team[r.bench]);
  report(s, Kind::Entered, u, " entered");
}
inline void heal(State &s, Unit &u, I amount, const char *source) {
  I n = std::min(amount, s.builds[u.id].stats[0] - u.hp);
  if (n > 0 && u.hp) {
    u.hp += n;
    report(s, Kind::Heal, u, " +" + std::to_string(n) + " HP (" + source + ")");
  }
}
inline I hurt(State &s, Unit &u, I amount, const std::string &suffix) {
  I n = std::min(amount, u.hp);
  u.hp -= n;
  report(s, Kind::Damage, u, " -" + std::to_string(n) + " HP" + suffix);
  if (!u.hp)
    report(s, Kind::Fainted, u, " fainted");
  return n;
}
inline I hit(State &s, const Unit &u, Unit &v, Move m, I index, bool split) {
  if (!v.hp)
    return 0;
  if (v.guard) {
    report(s, Kind::Notice, v, " blocked the hit");
    return 0;
  }
  const auto &a = s.builds[u.id];
  const auto &b = s.builds[v.id];
  if (!m.power) {
    if (!v.status && !(a.skill == Burn && has(b, Fire))) {
      v.status = a.skill == Burn ? 1 : 2;
      report(s, Kind::Status, v, (v.status == 1 ? " burned" : " paralyzed"));
    } else
      report(s, Kind::Notice, v, " unaffected");
    return 0;
  }
  I multiplier = effectiveness(index, m.type, b);
  if (!multiplier) {
    report(s, Kind::Notice, v, " immune");
    return 0;
  }
  Index stat = (physical & bit(m.type)) ? 1 : 3;
  // Stats 1..999, power <= 100. Floor after each modifier.
  I base = 22 * m.power * a.stats[stat] / b.stats[stat + 1] / 50;
  if (stat == 1 && u.status == 1)
    base /= 2;
  if (split)
    base /= 2;
  if (s.weather && (m.type == Water || m.type == Fire))
    base = base * ((s.weather == 1) == (m.type == Water) ? 3 : 1) / 2;
  bool crit = s.rng.chance(1, 16);
  I n = (base + 2) * (crit ? 2 : 1) * I(s.rng.range(85, 100)) / 100;
  if (index != 4 && has(a, m.type))
    n = n * 3 / 2;
  std::string suffix = crit ? " critical" : "";
  if (multiplier != 4)
    suffix += multiplier > 4 ? " effective" : " resisted";
  return hurt(s, v, std::max(1, n * multiplier / 4), suffix);
}
inline void act(State &s, const Acted &e) {
  const auto [side, slot, actor, a] = e.order;
  s.next = s.queue.pop();
  auto &u = s.sides[side][slot];
  if (!u.hp || u.id != actor)
    return; // A replacement cannot inherit a pending move.
  if (a.move == -1) {
    report(s, Kind::Withdrew, u, " withdrew");
    replace(s, {side, slot, Index(a.target)});
    return;
  }
  if (a.move != 3)
    u.chain = 0;
  if (u.status == 2 && s.rng.chance(1, 4)) {
    report(s, Kind::Notice, u, " could not move");
    u.chain = 0;
    return;
  }
  if (a.move != 4)
    --u.pp[Index(a.move)];
  const Build &b = s.builds[u.id];
  Move m = move(b, a.move);
  report(s, Kind::Used, u, std::string(" used ") + m.name);
  if (a.move == 3) {
    u.guard = !u.chain || s.rng.chance(1, 1u << u.chain);
    u.chain = u.guard ? u.chain + 1 : 0;
    if (!u.guard)
      report(s, Kind::Notice, u, " failed to protect");
    return;
  }
  if (a.move == 2 && (b.skill == Rain || b.skill == Sun)) {
    s.weather = b.skill == Rain ? 1 : 2;
    s.duration = 5;
    return;
  }
  auto &foes = s.sides[1 - side];
  I dealt = 0;
  if (a.move == 2 && (b.skill == Volley || b.skill == Tremor)) {
    bool split = b.skill == Volley && foes[0].hp && foes[1].hp;
    for (Index j = 0; j < 2; ++j)
      dealt += hit(s, u, foes[j], m, a.move, split);
    if (b.skill == Tremor)
      dealt += hit(s, u, s.sides[side][1 - slot], m, a.move, false);
  } else {
    auto target = Index(a.target);
    dealt = hit(s, u, foes[foes[target].hp ? target : 1 - target], m, a.move, false);
  }
  if (u.item == ShellBell && dealt)
    heal(s, u, std::max(1, dealt / 8), "Shell Bell");
  if (a.move == 4 && dealt)
    hurt(s, u, std::max(1, dealt / 4), " recoil");
}
inline void residuals(State &s, Residuals) {
  for (auto &team : s.sides) {
    for (Index i = 0; i < 2; ++i) {
      auto &u = team[i];
      if (!u.hp)
        continue;
      u.guard = false;
      I hp = s.builds[u.id].stats[0];
      if (u.item == Leftovers)
        heal(s, u, std::max(1, hp / 16), "Leftovers");
      if (u.status == 1)
        hurt(s, u, std::max(1, hp / 8), " burn");
    }
  }
  if (s.duration && --s.duration == 0)
    s.weather = 0;
}
inline I outcome(const State &s) {
  I result = 0;
  for (Index side = 0; side < 2; ++side) {
    auto &team = s.sides[side];
    if (std::none_of(team.begin(), team.end(), [](const Unit &u) { return u.hp > 0; }))
      result += side == 0 ? 2 : 1;
  }
  return result;
}

template <class E> inline void reactions(E &event) {
  for (Index i = 0; i < 4; ++i) {
    Index side = i / 2, slot = i % 2;
    event.immediate(
        20,
        [=](const State &s, const auto &) {
          return !s.sides[side][slot].hp && reserve(s, side) < 4;
        },
        [=](const State &s, const auto &) { return Replaced{side, slot, reserve(s, side)}; });
    event.immediate(
        10,
        [=](const State &s, const auto &) {
          const auto &u = s.sides[side][slot];
          return u.hp && u.item == Berry && u.hp * 2 <= s.builds[u.id].stats[0];
        },
        [=](const State &, const auto &) { return BerryUsed{side, slot}; });
  }
}
inline bool invariant(const State &s) {
  for (auto &team : s.sides)
    for (auto &u : team) {
      if (u.hp < 0 || u.hp > s.builds[u.id].stats[0] || u.chain > 10)
        return false;
      for (auto pp : u.pp)
        if (pp < 0)
          return false;
    }
  return true;
}
inline std::optional<Game> build(std::uint64_t seed, const Roster &builds, const Picks &picks) {
  State initial{
      .builds = builds, .rng = fawkes::Rng(seed), .ai = fawkes::Rng(seed ^ 0xfdea744f19492c9bull)};
  for (auto &b : builds) {
    if (b.type < Normal || b.type > Steel || b.secondary < -1 || b.secondary > Steel ||
        b.secondary == b.type || b.coverage < Normal || b.coverage > Steel || b.skill < 0 ||
        b.skill > Quick || b.item < 0 || b.item > ShellBell || b.ability < 0 ||
        b.ability > Levitate)
      return {};
    for (I n : b.stats)
      if (n < 1 || n > 999)
        return {};
  }
  std::array<bool, 12> used{};
  for (Index i = 0; i < 8; ++i) {
    if (picks[i] < 0 || picks[i] >= 12)
      return {};
    auto id = Index(picks[i]);
    if (id / 6 != i / 4 || used[id])
      return {};
    used[id] = true;
    initial.sides[i / 4][i % 4] = {id, builds[id].stats[0], builds[id].item};
  }
  return Game::builder(initial)
      .command<Turn>([](auto &c) {
        c.require(legal).emit([](const State &, const Turn &t) { return TurnStarted{t}; });
      })
      .event<TurnStarted>([](auto &e) {
        e.reduce(schedule).react([](const State &s, const auto &) { return Acted{*s.next}; });
      })
      .event<Acted>([](auto &e) {
        e.reduce(act);
        reactions(e);
        e.deferred(0, [](const State &s, const auto &) -> Game::Event {
          if (outcome(s))
            return TurnEnded{};
          if (s.next)
            return Acted{*s.next};
          return Residuals{};
        });
      })
      .event<Replaced>([](auto &e) { e.reduce(replace); })
      .event<BerryUsed>([](auto &e) {
        e.reduce([](State &s, BerryUsed event) {
          auto &u = s.sides[event.side][event.slot];
          u.item = 0;
          heal(s, u, 30, "Berry");
        });
      })
      .event<Residuals>([](auto &e) {
        e.reduce(residuals);
        reactions(e);
        e.deferred(0, [](const State &, Residuals) { return TurnEnded{}; });
      })
      .event<TurnEnded>([](auto &e) {
        e.reduce([](State &s, TurnEnded) {
          s.result = outcome(s);
          s.queue = {};
          s.next.reset();
          if (s.turn == std::numeric_limits<I>::max())
            return fawkes::Error::overflow;
          ++s.turn;
          return fawkes::Error::ok;
        });
      })
      .invariant(invariant)
      .build();
}
} // namespace detail

struct MoveInfo {
  const char *name;
  I type, power;
  const char *target;
  bool physical;
  I slot = -1;

  // For a validated roster entry. Four is neutral, zero is immune.
  I quarters_against(const Build &target) const {
    return power ? detail::effectiveness(slot, type, target) : -1;
  }
};
inline MoveInfo move_info(const Build &b, I index) {
  if (index < 0 || index > 4 || b.skill < 0 || b.skill > Quick || b.type < 0 || b.type > Steel ||
      b.coverage < 0 || b.coverage > Steel)
    return {"", -1, 0, "", false};
  auto m = detail::move(b, index);
  const char *target = "single";
  if (!detail::single_target(b, index)) {
    if (index == 3)
      target = "self";
    else if (b.skill == Volley)
      target = "foes";
    else if (b.skill == Tremor)
      target = "others";
    else
      target = "field";
  }
  return {m.name,
          m.power ? m.type : -1,
          m.power,
          target,
          m.power && (detail::physical & detail::bit(m.type)),
          index};
}

class Battle {
  std::optional<detail::Game::Session> session;

public:
  Battle(std::uint64_t seed, const Roster &builds, const Picks &picks) {
    if (auto rules = detail::build(seed, builds, picks))
      session = rules->create();
  }
  bool valid() const { return session.has_value(); }
  bool resolve(const Turn &actions, U budget = 64) {
    return session && session->submit(actions, budget) == fawkes::Error::ok;
  }
  // Read only after valid(). A rejected turn leaves all four views unchanged.
  const State &state() const { return session->state(); }
  const auto &log() const { return state().log; }
  const auto &commands() const { return session->commands(); }
  const auto &events() const { return session->events(); }
  I speed(I side, I slot) const {
    if (!session || side < 0 || side > 1 || slot < 0 || slot > 3)
      return 0;
    return detail::speed(state(), state().sides[Index(side)][Index(slot)]);
  }
};
} // namespace mooncall
