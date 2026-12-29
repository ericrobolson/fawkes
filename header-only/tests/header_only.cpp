#include "check.hpp"
#include "fawkes.hpp"
#include <limits>

using fawkes::Error;
using U = std::uint32_t;
enum class Phase { open, closed };
struct State {
  U count = 0;
  Phase phase = Phase::open;
};
struct Add {
  U amount;
};
struct Close {};
struct Added {
  U amount;
};
struct Closed {};
struct Notice {};
struct Receipt {};
using Counter = fawkes::Game<State, fawkes::Commands<Add, Close>,
                             fawkes::Events<Added, Closed, Notice, Receipt>>;

auto counter(U goal) {
  return Counter::builder({})
      .command<Add>([](auto &cmd) {
        cmd.require([](const State &s, Add) { return s.phase == Phase::open; })
            .require([](const State &, Add a) { return a.amount != 0; })
            .emit([](const State &, Add a) { return Added{a.amount}; });
      })
      .command<Close>([](auto &cmd) { cmd.emit([](const State &, Close) { return Closed{}; }); })
      .event<Added>([goal](auto &event) {
        event
            .reduce([](State &s, Added a) {
              if (a.amount > std::numeric_limits<U>::max() - s.count)
                return Error::overflow;
              s.count += a.amount;
              return Error::ok;
            })
            .react([](const State &, Added) { return Notice{}; })
            .when([goal](const State &s, Added) { return s.count == goal; },
                  [](const State &, Added) { return Closed{}; });
      })
      .event<Notice>(
          [](auto &event) { event.react([](const State &, Notice) { return Receipt{}; }); })
      .event<Closed>(
          [](auto &event) { event.reduce([](State &s, Closed) { s.phase = Phase::closed; }); })
      .invariant([goal](const State &s) { return s.count <= goal; })
      .build();
}

void sessions() {
  const auto game = counter(5);
  CHECK(game);
  auto a = game->create();
  auto b = game->create();
  CHECK(a.submit(Add{2}) == Error::ok);
  CHECK(a.submit(Add{3}, 4) == Error::ok);
  CHECK(a.state().phase == Phase::closed && a.state().count == 5);
  CHECK(a.commands().size() == 2 && a.events().size() == 7);
  CHECK(std::get<Added>(a.events()[3]).amount == 3);
  CHECK(std::holds_alternative<Notice>(a.events()[4]));
  CHECK(std::holds_alternative<Closed>(a.events()[5]));
  CHECK(std::holds_alternative<Receipt>(a.events()[6]));
  CHECK(a.submit(Add{1}) == Error::rejected);
  CHECK(b.state().count == 0 && b.events().empty());
  for (const auto &cmd : a.commands())
    CHECK(b.submit(cmd) == Error::ok);
  CHECK(a.state().count == b.state().count && a.state().phase == b.state().phase);
  CHECK(a.events().size() == b.events().size());
  for (std::size_t i = 0; i < a.events().size(); ++i)
    CHECK(a.events()[i].index() == b.events()[i].index());
  auto c = counter(1)->create();
  CHECK(c.submit(Close{}) == Error::ok && c.state().phase == Phase::closed);
}

void rollback() {
  auto s = counter(5)->create();
  CHECK(s.submit(Add{1}) == Error::ok);
  CHECK(s.submit(Add{0}) == Error::rejected);
  CHECK(s.submit(Add{1}, 0) == Error::limit);
  CHECK(s.submit(Add{4}, 3) == Error::limit);
  CHECK(s.submit(Add{5}) == Error::invariant);
  CHECK(s.submit(Add{std::numeric_limits<U>::max()}) == Error::overflow);
  CHECK(s.state().count == 1 && s.state().phase == Phase::open);
  CHECK(s.commands().size() == 1 && s.events().size() == 3);
}

void definitions() {
  using Loop = fawkes::Game<State, fawkes::Commands<Close>, fawkes::Events<Closed>>;
  auto command = [](auto &cmd) { cmd.emit([](const State &, Close) { return Closed{}; }); };
  auto event = [](auto &e) {
    e.reduce([](State &s, Closed) { s.phase = Phase::closed; }).react([](const State &, Closed) {
      return Closed{};
    });
  };
  std::function<Closed(const State &, Close)> empty;
  CHECK(!Loop::builder({}).command<Close>([&](auto &cmd) { cmd.emit(empty); }).build());
  Closed (*null_emit)(const State &, Close) = nullptr;
  CHECK(!Loop::builder({}).command<Close>([&](auto &cmd) { cmd.emit(null_emit); }).build());
  auto configured = Loop::builder({});
  configured.command<Close>(command);
  auto guard = configured, reducer = configured, reaction = configured;
  guard.command<Close>([](auto &c) { c.require(std::function<bool(const State &, Close)>{}); });
  reducer.event<Closed>([](auto &e) { e.reduce(std::function<void(State &, Closed)>{}); });
  reaction.event<Closed>([](auto &e) { e.react(std::function<Closed(const State &, Closed)>{}); });
  CHECK(!guard.build() && !reducer.build() && !reaction.build());
  auto builder = Loop::builder({});
  CHECK(!builder.build());
  builder.command<Close>(command).event<Closed>(event);
  auto game = builder.build();
  CHECK(game);
  auto invalid = builder;
  CHECK(!invalid.invariant(std::function<bool(const State &)>{}).build());
  auto duplicate = builder;
  CHECK(!duplicate.command<Close>(command).build());
  CHECK(!builder.event<Closed>(event).build());
  CHECK(!Loop::builder({})
             .command<Close>(command)
             .invariant([](const State &) { return false; })
             .build());
  auto session = game->create();
  CHECK(session.submit(Close{}, 5) == Error::limit);
  CHECK(session.state().phase == Phase::open && session.events().empty() &&
        session.commands().empty());
}

void random_streams() {
  fawkes::Rng rng{0};
  // First draws of Forge autobattler's xoshiro256** seeded by SplitMix64.
  CHECK(rng.next() == 0x99ec5f36cb75f2b4ULL);
  CHECK(rng.next() == 0xbf6e1f784956452aULL);
  CHECK(rng.next() == 0x1a5f849d4933e6e0ULL);
  auto clone = rng;
  CHECK(!rng.uniform(0) && !rng.roll(0));
  CHECK(!rng.chance(0, 10) && !rng.chance(1, 0) && rng.chance(10, 10));
  CHECK(rng.range(42, 10) == 42 && rng.range(10, 10) == 10);
  CHECK(rng == clone);
  CHECK(rng.range(0, std::numeric_limits<U>::max()) == static_cast<U>(clone.next()));
  for (int i = 0; i < 1000; ++i) {
    CHECK(rng.range(85, 100) == 85 + clone.uniform(16));
    CHECK(rng.roll(20) == 1 + clone.uniform(20));
    CHECK(rng.chance(1, 16) == (clone.uniform(16) == 0));
  }
  std::array<U, 6> a{0, 1, 2, 3, 4, 5}, b = a, initial = a;
  rng.shuffle(a);
  clone.shuffle(b);
  CHECK(a == b && rng == clone && a != initial);
  std::sort(a.begin(), a.end());
  CHECK(a == initial);
}

void schedule() {
  fawkes::Schedule<U> q;
  CHECK(!q.pop());
  q.add(7, {.phase = 1, .priority = 100});
  q.add(6, {.priority = -1});
  q.add(5, {.initiative = 10});
  q.add(2, {.initiative = 30, .tie_breaker = 4});
  q.add(3, {.initiative = 30, .tie_breaker = 4});
  q.add(4, {.initiative = 30, .tie_breaker = 5});
  q.add(1, {.priority = 1});
  CHECK(q.size() == 7);
  const auto snapshot = q;
  for (U i = 1; i <= 7; ++i)
    CHECK(q.pop() == i);
  CHECK(q.empty() && snapshot.size() == 7);
}

void ordered_reactions() {
  struct Step {
    U id;
  };
  using Steps = fawkes::Game<U, fawkes::Commands<Close>, fawkes::Events<Step>>;
  auto from = [](U id) { return [id](U, Step step) { return step.id == id; }; };
  auto to = [](U id) { return [id](U, Step) { return Step{id}; }; };
  auto game =
      Steps::builder(0)
          .command<Close>([](auto &cmd) { cmd.emit([](U, Close) { return Step{1}; }); })
          .event<Step>([&](auto &e) {
            e.reduce([](U &last, Step step) { last = step.id; })
                .when(from(1), to(9))
                .deferred(
                    10, [](U last, Step step) { return step.id == 1 && last == 5; }, to(6))
                .immediate(
                    -10, [](U last, Step step) { return step.id == 1 && last == 1; }, to(99))
                .immediate(
                    -10, [](U last, Step step) { return step.id == 1 && last == 3; }, to(4))
                .immediate(-10, from(1), to(5))
                .immediate(10, from(1), to(2))
                .immediate(0, from(2), to(3))
                .deferred(0, from(2), to(8))
                .deferred(1, from(6), to(7));
          })
          .build();
  CHECK(game);
  auto s = game->create();
  CHECK(s.submit(Close{}, 8) == Error::limit);
  CHECK(s.events().empty() && s.state() == 0);
  CHECK(s.submit(Close{}, 9) == Error::ok);
  CHECK(s.events().size() == 9);
  for (U i = 0; i < 9; ++i)
    CHECK(std::get<Step>(s.events()[i]).id == i + 1);
}

void staged_draws() {
  struct Turn {
    fawkes::Rng rng{177};
    fawkes::Schedule<U> order;
    bool operator==(const Turn &) const = default;
  };
  using Turns = fawkes::Game<Turn, fawkes::Commands<Add>, fawkes::Events<Added>>;
  auto game = Turns::builder({})
                  .command<Add>(
                      [](auto &c) { c.emit([](const Turn &, Add a) { return Added{a.amount}; }); })
                  .event<Added>([](auto &e) {
                    e.reduce([](Turn &s, Added a) {
                       const auto draw = s.rng.roll(20);
                       s.order.add(draw, {.priority = 1, .tie_breaker = s.rng.next()});
                       return a.amount ? Error::ok : Error::rejected;
                     })
                        .immediate(
                            0, [](const Turn &, Added a) { return a.amount > 1; },
                            [](const Turn &, Added a) { return Added{a.amount - 1}; });
                  })
                  .build();
  CHECK(game);
  auto s = game->create();
  CHECK(s.submit(Add{0}) == Error::rejected);
  CHECK(s.submit(Add{5}, 4) == Error::limit);
  CHECK(s.state() == Turn{});
  CHECK(s.submit(Add{2}) == Error::ok);
  const auto snapshot = s.state();
  CHECK(s.submit(Add{5}, 4) == Error::limit);
  CHECK(s.state() == snapshot && s.events().size() == 2 && s.commands().size() == 1);
  CHECK(s.submit(Add{3}) == Error::ok);
  auto replay = game->create();
  for (const auto &cmd : s.commands())
    CHECK(replay.submit(cmd) == Error::ok);
  CHECK(s.state().order.size() == 5 && replay.state() == s.state());
}

int main() {
  random_streams();
  schedule();
  ordered_reactions();
  staged_draws();
  sessions();
  rollback();
  definitions();
}
