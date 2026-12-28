#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct gc_session gc_session;
gc_session *gc_create(void);
void gc_destroy(gc_session *);
uint32_t gc_submit(gc_session *, uint32_t first, uint32_t second);
uint32_t gc_snapshot(const gc_session *, uint8_t *out, uint32_t capacity);
#ifdef __cplusplus
}
#endif
