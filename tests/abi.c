#include "game_abi.h"
#include <stddef.h>

int c_consumer(void) {
  gc_session *h = gc_create();
  uint8_t tiny = 77;
  uint32_t size = gc_snapshot(h, NULL, 0);
  int ok = size > 1 && gc_snapshot(h, &tiny, 1) == size && tiny == 77 && gc_submit(h, 2, 2) == 0 &&
           gc_submit(h, 2, 1) == 1;
  gc_destroy(h);
  return ok;
}
