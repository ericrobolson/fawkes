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
  CHECK(state.world.destroy(hero));
  CHECK(!g::Session::restore(state));
}
int main() { serialization(); }
