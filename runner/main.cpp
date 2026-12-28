#include "game.hpp"
#include <charconv>
#include <iostream>
#include <string>
#if defined(__unix__) || defined(__APPLE__)
#include <termios.h>
#include <unistd.h>
#endif

namespace {
bool read_line(std::string &line, bool secret) {
#if defined(__unix__) || defined(__APPLE__)
  termios old{};
  bool hide = secret && tcgetattr(STDIN_FILENO, &old) == 0;
  if (hide) {
    auto settings = old;
    settings.c_lflag &= ~static_cast<tcflag_t>(ECHO);
    hide = tcsetattr(STDIN_FILENO, TCSANOW, &settings) == 0;
  }
#else
  (void)secret;
#endif
  bool ok = static_cast<bool>(std::getline(std::cin, line));
#if defined(__unix__) || defined(__APPLE__)
  if (hide) {
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
    std::cout << '\n';
  }
#endif
  return ok;
}
} // namespace
int main(int argc, char **argv) {
  namespace g = selected;
  g::Session game;
  std::cout << g::title << " (restart / quit)\n";
  bool done = false;
  while (!done) {
    std::cout << g::visible(game.state()) << "\n";
    auto available = g::available(game.state());
    if (available.empty()) {
      std::cout << "No actions available. restart / quit > " << std::flush;
      std::string line;
      if (!read_line(line, false) || line == "quit")
        break;
      if (line == "restart")
        game = g::Session{};
      continue;
    }
    std::cout << g::action << " available for" << available << "\n";
    std::uint32_t args[2]{};
    bool submit = true;
    for (int i = 0; i < 2; ++i) {
      std::cout << (i == 0 ? g::prompt1 : g::prompt2) << "> " << std::flush;
      std::string line;
      if (!read_line(line, i == 1) || line == "quit") {
        done = true;
        submit = false;
        break;
      }
      if (line == "restart") {
        game = g::Session{};
        submit = false;
        break;
      }
      const auto *end = line.data() + line.size();
      auto r = std::from_chars(line.data(), end, args[i]);
      if (r.ec != std::errc{} || r.ptr != end) {
        std::cout << "Invalid input\n";
        submit = false;
        break;
      }
    }
    if (!submit)
      continue;
    auto start = game.events().size();
    auto cmd = g::parse(args[0], args[1]);
    if (!cmd || game.submit(*cmd) != game_runtime::Error::ok) {
      std::cout << "Rejected\n";
      continue;
    }
    for (auto i = start; i < game.events().size(); ++i)
      std::cout << g::visible(game.events()[i].event) << '\n';
  }
  if (argc == 2 && std::string(argv[1]) == "--digest")
    std::cout << "digest " << game_runtime::digest(game.journal()) << '\n';
}
