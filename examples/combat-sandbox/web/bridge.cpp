#include "game.hpp"

#include "abi.inc"

namespace g = selected;
extern "C" {
uint32_t health(const gc_session *game, uint32_t id) {
  auto hp = game->session.state().world.get<g::KHealth>(g::TEntity{id});
  return hp ? hp->fcurrent : 0;
}
uint32_t maximum(const gc_session *game, uint32_t id) {
  auto hp = game->session.state().world.get<g::KHealth>(g::TEntity{id});
  return hp ? hp->fmaximum : 0;
}
bool over(const gc_session *game) { return game->session.state().fphase == g::TPhase::VOver; }
// Return a caller-owned UTF-8 string, or null at the end of the journal.
char *event_text(const gc_session *game, uint32_t index) {
  const auto &events = game->session.events();
  if (index >= events.size())
    return nullptr;
  auto text = g::visible(events[index].event);
  auto out = new char[text.size() + 1];
  std::copy_n(text.c_str(), text.size() + 1, out);
  return out;
}
void release_text(char *text) { delete[] text; }
}
