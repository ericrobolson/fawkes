#include "game.hpp"
#include <charconv>
#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
  using namespace mooncall;
  std::uint64_t seed = 42;
  if (argc > 1) {
    std::string_view arg = argv[1];
    auto end = arg.data() + arg.size();
    auto parsed = std::from_chars(arg.data(), end, seed);
    if (argc != 2 || parsed.ec != std::errc{} || parsed.ptr != end) {
      std::cerr << "Usage: mooncall [unsigned seed]\n";
      return 1;
    }
  }

  Roster builds{{{Water, Ghost, Fighting, Rain, SwiftSwim, Leftovers},
                 {Fire, Dark, Bug, Volley, 0, ShellBell},
                 {Grass, -1, Ground, Paralyze, 0, Berry},
                 {Electric, -1, Flying, Quick, SwiftSwim, Berry},
                 {Rock, -1, Water, Tremor, 0, 0},
                 {Ground, -1, Bug, Tremor, 0, 0},
                 {Ice, Ground, Rock, Tremor, 0, Berry},
                 {Fighting, Rock, Fire, Quick, 0, Leftovers},
                 {Dragon, -1, Ice, Sun, Levitate, ShellBell},
                 {Ghost, -1, Psychic, Burn, 0, Berry},
                 {Normal, -1, Bug, Volley, 0, 0},
                 {Psychic, -1, Grass, Paralyze, 0, 0}}};
  Picks picks{0, 1, 2, 3, 6, 7, 8, 9};
  Battle demo(seed, builds, picks);
  if (!demo.valid())
    return 2;
  std::cout << "Mooncall / seed " << seed << "\n";
  while (!demo.state().result && demo.state().turn <= 200) {
    std::cout << "\nTurn " << demo.state().turn << "\n";
    Turn turn{}; // CPU control except for a scripted opener.
    if (demo.state().turn == 1)
      turn = {{{2, 0}, {-1, 3}, {2, 0}, {3, 0}}};
    if (!demo.resolve(turn))
      return 3;
    for (auto &line : demo.log())
      std::cout << "  " << line.text << "\n";
  }
  if (!demo.state().result)
    return 4;
  std::cout << "\n"
            << (demo.state().result == 3   ? "Draw"
                : demo.state().result == 1 ? "A wins"
                                           : "B wins")
            << " in " << demo.commands().size() << " turns, " << demo.events().size()
            << " events.\n";
}
