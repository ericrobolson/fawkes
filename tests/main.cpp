#include "check.hpp"
#include "game_abi.h"
#include "tests.hpp"
namespace g = selected;
using namespace game_runtime;
using C = g::TChoice;
using P = g::TPlayer;
using O = g::TOutcome;
constexpr auto one = P::VOne, two = P::VTwo;
constexpr auto rock = C::VRock, paper = C::VPaper, scissors = C::VScissors;
void arithmetic() {
  CHECK(add(INT32_MAX, 1).error == Error::overflow);
  CHECK(!sub(INT32_MIN, 1));
  CHECK(!mul(INT32_MAX, 2));
  CHECK(!divide(INT32_MIN, -1));
  CHECK(divide(5, 0).error == Error::zero);
  CHECK(divide(-7, 3).value == -2);
  CHECK(Fixed{1501}.times({500}).value.raw == 750);
  CHECK(Fixed{-1501}.times({500}).value.raw == -750);
  CHECK(Fixed{-1}.over({3}).value.raw == -333);
  CHECK(!Fixed{1}.over({0}));
  CHECK(!Fixed{INT32_MAX}.times({INT32_MAX}));
  Math m;
  CHECK(m.plus(UINT32_MAX, 1) == 0 && m.error == Error::overflow);
  Bytes b;
  put(b, U{0x12345678});
  CHECK(b == Bytes({0x78, 0x56, 0x34, 0x12}));
}
void cases() {
  constexpr O expected[][3] = {{O::VTie, O::VTwoWins, O::VOneWins},
                               {O::VOneWins, O::VTie, O::VTwoWins},
                               {O::VTwoWins, O::VOneWins, O::VTie}};
  for (U a = 1; a <= 3; a++)
    for (U b = 1; b <= 3; b++)
      for (bool reverse : {true, false}) {
        g::Session s;
        auto x = *g::parse(1, a), y = *g::parse(2, b);
        if (reverse)
          std::swap(x, y);
        CHECK(s.submit(x) == Error::ok);
        CHECK(s.events().size() == 1 && g::visible(s.events()[0].event) == "Recorded");
        CHECK(s.state().fround == 1 && s.state().freadyOne != reverse &&
              s.state().freadyTwo == reverse);
        CHECK(g::visible(s.state()).find(g::show(x.fchoice)) == std::string::npos);
        auto before = s.journal();
        CHECK(s.submit(x) == Error::rejected);
        CHECK(s.submit(y, 2) == Error::limit);
        CHECK(s.journal() == before);
        CHECK(s.submit(y) == Error::ok);
        auto result = expected[a - 1][b - 1];
        CHECK(std::get<g::ERoundResolved>(s.events()[2].event).fresult == result);
        CHECK(s.state().fscoreOne == (result == O::VOneWins ? 1U : 0U));
        CHECK(s.state().fscoreTwo == (result == O::VTwoWins ? 1U : 0U));
        CHECK(s.state().fround == 2 && !s.state().freadyOne && !s.state().freadyTwo);
      }
}
struct LongChain : g::Model {
  static Error react(const State &, const Event &event, auto emit) {
    const auto &choice = std::get<g::EChoiceSubmitted>(event);
    if (choice.fplayer == one)
      for (U i = 0; i < 64; ++i)
        emit(g::EChoiceSubmitted{two, rock});
    return Error::ok;
  }
};
void replay_budget() {
  using Match = Session<LongChain>;
  Match game;
  CHECK(game.submit({one, rock}, 65) == Error::ok && game.events().size() == 65);
  CHECK(Match::replay_commands(LongChain::version, game.commands()).error == Error::limit);
  auto replay = Match::replay_commands(LongChain::version, game.commands(), 65);
  CHECK(replay && replay.value.journal() == game.journal());
}
struct InvalidModel : g::Model {
  static State initial() {
    auto s = g::Model::initial();
    s.fround = 0;
    return s;
  }
};
void match() {
  Session<InvalidModel> broken;
  CHECK(broken.submit({one, rock}) == Error::invariant && broken.events().empty());
  g::Session game;
  auto initial = game.journal();
  CHECK(game.submit({P{}, rock}) == Error::rejected);
  CHECK(game.submit({one, static_cast<C>(4)}) == Error::rejected);
  CHECK(!g::parse(257, 1) && !g::parse(1, 0) && game.journal() == initial);
  for (int i = 0; i < 2; ++i) {
    CHECK(game.submit({one, scissors}) == Error::ok);
    CHECK(game.submit({two, rock}) == Error::ok);
  }
  CHECK(game.state().fphase == g::TPhase::VOver && game.state().fwinner == O::VTwoWins &&
        game.state().fround == 2);
  auto bytes = game.journal();
  CHECK(game.submit({one, paper}) == Error::rejected && bytes == game.journal());
  auto &log = game.events();
  CHECK(log.size() == 8);
  constexpr Seq parents[] = {0, 0, 2, 3, 0, 0, 6, 7};
  constexpr Seq ids[] = {1, 2, 2, 2, 3, 4, 4, 4};
  constexpr std::size_t tags[] = {0, 0, 1, 3, 0, 0, 1, 2};
  for (std::size_t i = 0; i < 8; ++i) {
    CHECK(log[i].sequence == i + 1 && log[i].parent.value_or(0) == parents[i]);
    CHECK(log[i].command == ids[i] && log[i].event.index() == tags[i]);
  }
  auto replay = g::Session::replay_commands(g::Model::version, game.commands());
  CHECK(replay && replay.value.journal() == bytes);
  auto reduced = g::Session::replay_events(g::Model::version, log);
  CHECK(reduced && reduced.value == game.state());
  CHECK(!g::Session::replay_commands(0, game.commands()));
  CHECK(!g::Session::replay_events(0, log));
  std::cout << digest(bytes) << '\n';
}
void abi() {
  auto *h = gc_create();
  CHECK(gc_submit(h, 1, 1) == 0 && gc_submit(h, 1, 2) == 1);
  auto n = gc_snapshot(h, nullptr, 0);
  Bytes bytes(n);
  CHECK(gc_snapshot(h, bytes.data(), n) == n);
  g::Session game;
  CHECK(game.submit({one, rock}) == Error::ok);
  CHECK(bytes == game.snapshot());
  gc_destroy(h);
}
extern "C" int c_consumer();
void json_tests();
int main() {
  json_tests();
  CHECK(c_consumer());
  CHECK(scenarios());
  arithmetic();
  replay_budget();
  cases();
  match();
  abi();
}
