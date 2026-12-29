#include "game.hpp"
#include "tests/check.hpp"
#include <string_view>

using namespace mooncall;
namespace {
constexpr Picks picks{0, 1, 2, 3, 6, 7, 8, 9};
Index line(const Battle &b, std::string_view prefix) {
  auto &log = b.log();
  auto it = std::find_if(log.begin(), log.end(),
                         [=](const auto &text) { return text.text.starts_with(prefix); });
  CHECK(it != log.end());
  return Index(it - log.begin());
}

void rollback() {
  Roster roster{};
  CHECK(!Battle(1, roster, {0, 0, 1, 2, 6, 7, 8, 9}).valid());
  CHECK(!Battle(1, roster, {0, 1, 2, 6, 7, 8, 9, 10}).valid());
  roster[0].stats[2] = 0;
  CHECK(!Battle(1, roster, picks).valid());
  roster[0].stats[2] = 100;
  Battle b(1, roster, picks);
  CHECK(b.valid());
  auto before = b.state();
  CHECK(!b.resolve({{{-1, 2}, {-1, 2}, {0, 0}, {0, 1}}}));
  CHECK(!b.resolve({{{0, 4}, {0, 0}, {0, 0}, {0, 1}}}));
  CHECK(!b.resolve({{{4, 0}, {0, 0}, {0, 0}, {0, 1}}}));
  CHECK(!b.resolve({{{3, 1}, {}, {}, {}}}));
  for (auto skill : {Volley, Tremor, Rain, Sun}) {
    auto builds = roster;
    builds[0].skill = skill;
    Battle spread(1, builds, picks);
    CHECK(!spread.resolve({{{2, 1}, {}, {}, {}}}));
    CHECK(spread.commands().empty() && spread.events().empty());
    CHECK(spread.resolve({{{2, 0}, {}, {}, {}}}));
  }
  CHECK(!b.resolve({}, 3)); // Fail mid-turn, after AI, tie-breakers and damage rolls.
  CHECK(b.commands().empty() && b.events().empty());
  CHECK(before.sides == b.state().sides && b.log().empty() && b.state().turn == 1);
  CHECK(before.ai == b.state().ai && before.rng == b.state().rng);
  CHECK(b.state().queue.empty() && !b.state().next);
  CHECK(b.resolve({}));
  Battle clean(1, roster, picks);
  CHECK(clean.resolve({}));
  CHECK(b.state().sides == clean.state().sides && b.log() == clean.log());
}
void scheduling() {
  Roster roster{};
  roster[0].stats[5] = 1;
  roster[1].skill = Quick;
  roster[1].stats[5] = 2;
  roster[6].stats[5] = 300;
  Battle b(42, roster, picks);
  CHECK(b.resolve({{{-1, 3}, {2, 1}, {0, 0}, {3, 0}}}));
  const auto &arrival = b.log()[line(b, "A4 entered")];
  CHECK(arrival.kind == Kind::Entered && arrival.slot == 0 && arrival.unit.id == 3 &&
        arrival.unit.hp == 150);
  CHECK(line(b, "A4 entered") < line(b, "B2 used Protect"));
  CHECK(line(b, "B2 used Protect") < line(b, "A2 used Quick hit"));
  CHECK(line(b, "B2 blocked") < line(b, "B1 used Strike"));
  CHECK(b.state().sides[0][0].hp < 150 && b.state().sides[0][3].hp == 150);
  CHECK(b.state().sides[1][1].hp == 150);
}
void reactions() {
  Roster roster{};
  roster[0].stats[5] = 160;
  roster[1].stats[5] = 150;
  roster[6].item = Berry;
  roster[6].stats[0] = 80;
  roster[6].skill = Rain;
  constexpr Turn focus{{{0, 0}, {0, 0}, {2, 0}, {3, 0}}};
  Battle berry(42, roster, picks);
  CHECK(berry.resolve(focus));
  CHECK(line(berry, "A1 used Strike") < line(berry, "B1 +30 HP (Berry)"));
  CHECK(line(berry, "B1 +30 HP (Berry)") < line(berry, "A2 used Strike"));
  CHECK(berry.state().sides[1][0].item == 0);
  roster[6].stats[0] = 1;
  Battle replace(42, roster, picks);
  CHECK(replace.resolve(focus));
  CHECK(line(replace, "B1 fainted") < line(replace, "B3 entered"));
  CHECK(line(replace, "B3 entered") < line(replace, "A2 used Strike"));
  CHECK(replace.state().sides[1][0].id == 8 && replace.state().sides[1][0].hp < 150);
  CHECK(replace.state().weather == 0 && replace.state().sides[1][2].item == Berry);
  // A spread KO needs both replacement predicates to see up-to-date reserves.
  roster[7].stats[0] = 1;
  Battle two(42, roster, picks);
  CHECK(two.resolve({{{2, 0}, {3, 0}, {0, 0}, {0, 1}}}));
  CHECK(two.state().sides[1][0].id == 8 && two.state().sides[1][1].id == 9);
  CHECK(two.state().sides[0][0].hp == 150);
}
void mechanics() {
  CHECK(detail::quarters(Water, {Ground, Fire}) == 16);
  CHECK(detail::quarters(Fire, {Rock, Dragon}) == 1);
  CHECK(detail::quarters(Ground, {Fire, Flying}) == 0);
  CHECK(detail::quarters(Ghost, {Steel}) == 2);
  CHECK(detail::quarters(Ground, {Fire, -1, Water, Rain, Levitate}) == 0);
  CHECK(move_info({Normal}, 0).quarters_against({Ghost}) == 0);
  CHECK(move_info({Normal}, 4).quarters_against({Ghost}) == 4);
  CHECK(move_info({Normal}, 3).quarters_against({Ghost}) == -1);
  CHECK(move_info({Ghost}, 0).physical);
  CHECK(!move_info({Dark}, 0).physical);
  Roster roster{};
  roster[0].skill = Rain;
  roster[0].ability = SwiftSwim;
  roster[1].skill = Tremor;
  roster[6].ability = Levitate;
  roster[6].skill = Burn;
  roster[7].skill = Paralyze;
  roster[7].item = Leftovers;
  Battle b(1, roster, picks);
  CHECK(b.resolve({{{2, 0}, {2, 0}, {2, 0}, {2, 1}}}));
  CHECK(b.state().weather == 1 && b.state().duration == 4);
  CHECK(b.speed(0, 0) == 200 && b.speed(0, 1) == 25);
  CHECK(b.state().sides[0][0].status == 1 && b.state().sides[0][1].status == 2);
  CHECK(b.state().sides[1][0].hp == 150);
  CHECK(line(b, "B1 immune") < line(b, "B2 +9 HP (Leftovers)"));
  CHECK(line(b, "A1 -") < line(b, "B2 +9 HP (Leftovers)"));
}

void replay_all_pairs() {
  U matches = 0, turns = 0;
  for (I a = Normal; a <= Steel; ++a)
    for (I b = a; b <= Steel; ++b) {
      Roster roster{};
      for (Index i = 0; i < 12; ++i) {
        I primary = (a + I(i)) % 17;
        roster[i] = {
            primary,       a == b ? -1 : (b + I(i)) % 17, (primary + 4) % 17, I(i % 7), I(i % 4),
            I((i + 1) % 4)};
      }
      Battle live(matches, roster, picks);
      CHECK(live.valid());
      while (!live.state().result && live.state().turn <= 250) {
        CHECK(live.resolve({}));
        ++turns;
      }
      CHECK(live.state().result && !live.resolve({}));
      Battle replay(matches, roster, picks);
      for (auto &command : live.commands())
        CHECK(replay.resolve(std::get<Turn>(command)));
      CHECK(live.state().sides == replay.state().sides &&
            live.state().result == replay.state().result);
      CHECK(live.state().rng == replay.state().rng && live.state().ai == replay.state().ai);
      CHECK(live.log() == replay.log() && live.events().size() == replay.events().size());
      ++matches;
    }
  CHECK(matches == 153);
  std::cout << "Mooncall passed: " << matches << " type combinations, " << turns << " turns, "
            << matches << " journal replays\n";
}
} // namespace
int main() {
  rollback();
  scheduling();
  reactions();
  mechanics();
  replay_all_pairs();
}
