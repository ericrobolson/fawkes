#include "check.hpp"
#include "game_abi.h"
#include "game_json.hpp"
#include "tests.hpp"
namespace g = selected;
namespace json = g::json_codec;
using namespace game_runtime;
constexpr EntityId hero{1}, dummy{2};
constexpr g::CAttack attack{hero, dummy};

template <class T> void round_trip(const T &value) {
  auto text = json::encode(value);
  auto result = json::decode<T>(text);
  CHECK(result && json::encode(result.value) == text);
}
void serialization() {
  g::Session game;
  CHECK(game.submit(attack) == Error::ok);
  auto text = json::encode(game.state());
  auto result = json::decode<g::GameState>(text);
  CHECK(result && result.value == game.state());
  auto copy = g::Session::restore(std::move(result.value));
  CHECK(copy && copy.value.snapshot() == game.snapshot());
  for (int i = 0; i < 2; ++i) {
    CHECK(game.submit(attack) == Error::ok && copy.value.submit(attack) == Error::ok);
    CHECK(game.snapshot() == copy.value.snapshot());
  }
  round_trip(game.events());
  round_trip(game.commands());
  round_trip(attack);
  round_trip(dummy);
  round_trip(g::KHealth{5, 25});
  round_trip(g::KEnemy{});
  auto reject = [&](auto change) {
    auto doc = nlohmann::json::parse(text);
    change(doc["data"]);
    CHECK(!json::decode<g::GameState>(doc.dump()));
  };
  reject([](auto &d) { d["nextId"] = 2; });
  reject([](auto &d) { d["entities"][1]["id"] = 1; });
  reject([](auto &d) { d["entities"][0]["id"] = 0; });
  reject([](auto &d) {
    d["entities"][1]["id"] = 9;
    d["nextId"] = 10;
  });
  reject([](auto &d) { d["entities"][0]["components"].erase("Position"); });
  reject([](auto &d) { d["entities"][0]["components"]["Unknown"] = 1; });
  reject([](auto &d) { d["entities"][1]["components"]["Enemy"]["bad"] = 0; });
  reject([](auto &d) { d["entities"][0]["components"]["Health"]["current"] = 101; });
  reject([](auto &d) { d["entities"][0]["components"]["Health"]["maximum"] = 4294967296ULL; });
  reject([](auto &d) { d["phase"] = "Unknown"; });
  auto state = game.state();
  // Destroyed IDs leave gaps, even if the next allocation reuses an EnTT slot.
  auto removed = state.world.create().value;
  auto live = state.world.create().value;
  CHECK(state.world.destroy(removed));
  CHECK(state.world.attach(live, g::KHealth{3, 5}));
  CHECK(state.world.destroy(state.world.create().value));
  auto saved = json::decode<g::GameState>(json::encode(state));
  CHECK(saved && saved.value == state);
  CHECK(saved.value.world.create().value == state.world.create().value);
  CHECK(state.world.destroy(hero));
  CHECK(!g::Session::restore(state));
}
struct Broken : g::Model {
  static State initial() {
    auto s = g::Model::initial();
    s.fround = 0;
    return s;
  }
};
int main() {
  serialization();
  CHECK(scenarios());
  Session<Broken> broken;
  auto old = broken.journal();
  CHECK(broken.submit(attack) == Error::invariant && broken.journal() == old);
  g::Session game;
  auto hp = [&] { return game.state().world.get<g::KHealth>(dummy)->fcurrent; };
  CHECK(hp() == 25 && game.state().world.get<g::KHealth>(hero)->fcurrent == 100);
  CHECK(game.state().world.has<g::KEnemy>(dummy) &&
        !game.state().world.has<g::KAttackPower>(dummy));
  old = game.journal();
  for (auto cmd : {g::CAttack{{0}, dummy}, g::CAttack{hero, {3}}, g::CAttack{hero, hero},
                   g::CAttack{dummy, hero}}) {
    CHECK(game.submit(cmd) == Error::rejected && game.journal() == old);
  }
  for (U remaining : {15u, 5u, 0u}) {
    old = game.journal();
    CHECK(game.submit(attack, remaining ? 1 : 2) == Error::limit && game.journal() == old);
    CHECK(game.submit(attack) == Error::ok && hp() == remaining);
  }
  CHECK(game.state().fphase == g::TPhase::VOver && game.events().size() == 7);
  old = game.journal();
  CHECK(game.submit(attack) == Error::rejected && game.journal() == old);
  constexpr Seq causes[] = {0, 1, 0, 3, 0, 5, 6};
  constexpr Seq commands[] = {1, 1, 2, 2, 3, 3, 3};
  for (std::size_t i = 0; i < 7; ++i) {
    const auto &e = game.events()[i];
    CHECK(e.sequence == i + 1 && e.parent.value_or(0) == causes[i] && e.command == commands[i]);
    CHECK(e.event.index() == (i == 6 ? 2 : i % 2));
    if (i % 2)
      CHECK(std::get<g::EDamageDealt>(e.event).famount == (i == 5 ? 5u : 10u));
  }
  auto commandsReplay = g::Session::replay_commands(1, game.commands());
  auto eventsReplay = g::Session::replay_events(1, game.events());
  CHECK(commandsReplay && commandsReplay.value.journal() == old && eventsReplay &&
        eventsReplay.value == game.state());
  auto invalid = game.events();
  std::get<g::EDamageDealt>(invalid[1].event).famount = 26;
  CHECK(g::Session::replay_events(1, invalid).error == Error::overflow);
  auto handle = gc_create();
  CHECK(gc_submit(handle, 1, 2) == 0 && gc_snapshot(handle, nullptr, 0) > 0);
  gc_destroy(handle);
}
