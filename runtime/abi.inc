#include "game_abi.h"
struct gc_session {
  selected::Session session;
};
gc_session *gc_create() { return new gc_session{}; }
void gc_destroy(gc_session *h) { delete h; }
uint32_t gc_submit(gc_session *h, uint32_t a, uint32_t b) {
  if (!h)
    return 7;
  auto cmd = selected::parse(a, b);
  if (!cmd)
    return 1;
  return static_cast<uint32_t>(h->session.submit(*cmd));
}
uint32_t gc_snapshot(const gc_session *h, uint8_t *out, uint32_t capacity) {
  if (!h)
    return 0;
  auto bytes = h->session.snapshot();
  if (bytes.size() > UINT32_MAX)
    return 0;
  auto n = static_cast<uint32_t>(bytes.size());
  if (out && capacity >= n)
    for (uint32_t i = 0; i < n; ++i)
      out[i] = bytes[i];
  return n;
}
