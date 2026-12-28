#include "check.hpp"
#include "game_json.hpp"

namespace {
namespace g = selected;
using g::json_codec::decode;
using g::json_codec::encode;
using game_runtime::Error;
using Command = g::Model::Command;
using Commands = std::vector<Command>;
using Timeline = std::vector<g::Session::Entry>;

template <class T> T round_trip(const T &value) {
  const auto text = encode(value);
  const auto parsed = decode<T>(text);
  CHECK(parsed && encode(parsed.value) == text);
  return parsed.value;
}

void journals() {
  g::Session game;
  CHECK(round_trip(game.commands()).empty());
  CHECK(round_trip(game.events()).empty());
  for (int i = 0; i < 2; ++i) {
    CHECK(game.submit(*g::parse(1, 2)) == Error::ok);
    CHECK(round_trip(game.state()) == game.state());
    CHECK(game.submit(*g::parse(2, 1)) == Error::ok);
  }
  CHECK(round_trip(game.state()) == game.state());
  for (const auto &entry : game.events()) {
    CHECK(round_trip(entry).parent == entry.parent);
    CHECK(round_trip(entry.event) == entry.event);
    std::visit([](const auto &fact) { CHECK(round_trip(fact) == fact); }, entry.event);
  }
  const Commands commands = round_trip(game.commands());
  CHECK(commands == game.commands());
  const Timeline timeline = round_trip(game.events());
  auto played = g::Session::replay_commands(g::Model::version, commands);
  auto reduced = g::Session::replay_events(g::Model::version, timeline);
  CHECK(played && played.value.journal() == game.journal());
  CHECK(reduced && reduced.value == game.state());
}

void reject_bad_inputs() {
  const std::string valid =
      R"({"game":"RockPaperScissors","version":1,"type":"SubmitChoice","data":{"player":"One","choice":"Paper"}})";
  auto parsed = decode<Command>(valid);
  CHECK(parsed && parsed.value == *g::parse(1, 2));
  CHECK(!decode<g::EChoiceSubmitted>(valid));
  CHECK(!decode<Command>(valid + std::string(1, '\0') + "more"));
  CHECK(!decode<Command>(std::string(1000, '[') + std::string(1000, ']')));
  for (auto input : {"", "{", "[]", "null", "true", "1e999", "{}"}) {
    CHECK(decode<Command>(input).error == Error::invalid);
  }
  auto edited = [&](const std::string &from, const std::string &to) {
    auto text = valid;
    text.replace(text.find(from), from.size(), to);
    return decode<Command>(text);
  };
  CHECK(edited("RockPaperScissors", "Other").error == Error::incompatible);
  CHECK(edited("1", "2").error == Error::incompatible);
  CHECK(!edited("Paper", "Lizard"));
  CHECK(!edited("\"Paper\"", "null"));
  CHECK(!edited("\"Paper\"", "2"));
  CHECK(!edited("choice", "missing"));
  CHECK(!edited("\"One\"", "\"One\",\"player\":\"Two\""));
  CHECK(!edited("\"One\"", "\"One\",\"extra\":1"));
  g::Session game;
  auto state = game.state();
  state.fround = UINT32_MAX;
  CHECK(round_trip(state) == state);
  for (auto bad : {"-1", "1.5", "4294967296", "\"1\"", "false", "0"}) {
    auto text = encode(state);
    text.replace(text.find("4294967295"), 10, bad);
    CHECK(!decode<g::GameState>(text));
  }
}
} // namespace

void json_tests() {
  const auto cmd = *g::parse(2, 3);
  CHECK(round_trip(cmd) == cmd);
  CHECK(round_trip(cmd.fplayer) == cmd.fplayer);
  CHECK(round_trip(cmd.fchoice) == cmd.fchoice);
  CHECK(round_trip(g::TPhase::VCollect) == g::TPhase::VCollect);
  CHECK(round_trip(g::TOutcome::VTie) == g::TOutcome::VTie);
  journals();
  reject_bad_inputs();
  std::cout << "JSON round trips, replay and invalid inputs passed\n";
}
