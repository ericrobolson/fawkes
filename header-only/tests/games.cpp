#include "check.hpp"
#define FAWKES_TEST_GAMES
#include "examples/beacon-siege/game.hpp"
#include "examples/connect-4/game.hpp"
#include "examples/rock-paper-scissors/game.hpp"
#include "examples/rts/game.hpp"
#include <string_view>

using fawkes::Error;
using U = std::uint32_t;
void throws_test() {
  const auto game = hands::build(0);
  constexpr U winners[3][3] = {{0, 2, 1}, {1, 0, 2}, {2, 1, 0}};
  for (U a = 0; a < 3; ++a)
    for (U b = 0; b < 3; ++b) {
      auto s = game->create();
      CHECK(hands::act(s, a, b) == Error::ok);
      CHECK(U(s.state().winner) == winners[a][b]);
    }
  auto s = game->create();
  CHECK(hands::act(s, 3, 1) == Error::rejected);
  for (U i = 0; i < 3; ++i)
    CHECK(hands::act(s, 0, 2) == Error::ok);
  CHECK(hands::act(s, 1, 2) == Error::rejected);
  CHECK(s.state().player == 3 && s.events().size() == 6);
}

void board_test() {
  const auto game = four::build(0);
  auto finish = [&](std::string_view moves, U result) {
    auto s = game->create();
    for (char n : moves)
      CHECK(four::act(s, U(n - '0'), 0) == Error::ok);
    CHECK(s.state().result == result);
    CHECK(four::act(s, 0, 0) == Error::rejected);
    CHECK(s.events().size() == moves.size() + 1);
  };
  finish("0616263", 1);
  finish("01012121", 2);
  finish("01123223533", 1);
  finish("65543443133", 1);
  finish("465266640012216612324434030254333100551155", 3);
  auto s = game->create();
  for (U i = 0; i < 6; ++i)
    CHECK(four::act(s, 0, 0) == Error::ok);
  CHECK(four::act(s, 0, 0) == Error::rejected);
  CHECK(four::act(s, 7, 0) == Error::rejected && s.state().moves == 6);
}

void siege_test() {
  using namespace siege;
  auto game = build(0);
  auto s = game->create();
  CHECK(s.submit(Play{3}) == Error::rejected);
  CHECK(s.submit(Swap{6}) == Error::rejected);
  const auto reserve = s.state().deck[6];
  CHECK(s.submit(Swap{1}) == Error::ok);
  CHECK(s.state().deck[1].suit == reserve.suit && s.state().deck[1].power == reserve.power);
  CHECK(s.submit(Play{1}) == Error::ok);
  CHECK(s.submit(Swap{3}) == Error::rejected);
  CHECK(s.submit(Play{3}, 2) == Error::limit);
  CHECK(s.state().turn == 1 && s.state().wall == walls[0] && s.events().size() == 2);
  CHECK(s.submit(Play{3}) == Error::ok && !s.state().exchanged);
  auto mixed = combine({Suit::bolt, 2}, {Suit::leaf, 3});
  CHECK(mixed.damage == 10 && mixed.heal == 2 && !mixed.ward);
  auto matched = combine({Suit::tide, 2}, {Suit::tide, 1});
  CHECK(matched.damage == 3 && matched.ward == 10);
  for (U seed = 0; seed < 3; ++seed) {
    auto run = build(seed)->create();
    for (U i = 0; i < 22 && run.state().outcome == Ending::playing; ++i) {
      U slot = 3 * (i % 2);
      while (slot < 6 && !run.state().deck[slot].power)
        ++slot;
      CHECK(run.submit(Play{slot}) == Error::ok);
    }
    constexpr Ending expected[] = {Ending::victory, Ending::exhausted, Ending::extinguished};
    CHECK(run.state().outcome == expected[seed]);
    CHECK(run.submit(Play{0}) == Error::rejected);
    CHECK(std::holds_alternative<Ended>(run.events().back()));
  }
}
void rts_test() {
  using namespace rts;
  CHECK(!build(0) && !build(3) && !build(max_units + 2));
  auto large = build(max_units)->create();
  CHECK(large.submit(Tick{}) == Error::ok);
  auto definition = build(500);
  auto s = definition->create();
  CHECK(act(s, 1, width * height) == Error::rejected);
  CHECK(s.events().empty());
  CHECK(act(s, 1, 0) == Error::ok);
  CHECK((s.state().rally == Point{64, 72}));
  for (U i = 0; i < 149; ++i)
    CHECK(s.submit(Tick{}) == Error::ok);
  auto before = s.state();
  auto count = s.events().size();
  CHECK(s.submit(Tick{}, 1) == Error::limit);
  CHECK(s.state() == before && s.events().size() == count);
  CHECK(s.submit(Tick{}) == Error::ok && s.state().score[1] > 0);
  CHECK(act(s, 1, middle * width + center) == Error::ok);
  for (U i = 0; i < 300; ++i)
    CHECK(s.submit(Tick{}) == Error::ok);
  CHECK(s.state().kills[0] > 0 && s.state().kills[1] > 0);
  for (const auto &u : s.state().units)
    CHECK(u.pos.x < width && u.pos.y < height && u.hp > 0 && u.hp <= 4);
  auto copy = definition->create();
  for (const auto &cmd : s.commands())
    CHECK(copy.submit(cmd) == Error::ok);
  CHECK(copy.state() == s.state());
}
int main() {
  rts_test();
  throws_test();
  board_test();
  siege_test();
}
