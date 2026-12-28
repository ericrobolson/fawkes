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
  auto builder = Loop::builder({});
  CHECK(!builder.build());
  builder.command<Close>(command).event<Closed>(event);
  auto game = builder.build();
  CHECK(game);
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

int main() {
  sessions();
  rollback();
  definitions();
}
