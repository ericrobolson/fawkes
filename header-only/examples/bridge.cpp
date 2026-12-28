#include "game.hpp"

using Session = demo::Game::Session;
using U = std::uint32_t;
extern "C" {
Session *create(U seed) {
  auto definition = demo::build(seed);
  return definition ? new Session(definition->create()) : nullptr;
}
void destroy(Session *s) { delete s; }
U submit(Session *s, U action, U argument) {
  return static_cast<U>(demo::act(*s, action, argument));
}
U read_value(const Session *s, U field, U index) { return demo::read(s->state(), field, index); }
U event_count(const Session *s) { return static_cast<U>(s->events().size()); }
}
