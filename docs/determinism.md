# Determinism checklist

* Make the logical tick an input or state field. Keep clock calls in the
  measurement harness. The benchmark advances round once per tick and uses
  a fixed Park-Miller seed. No general scheduler or RNG was added to Session.
* Use checked U32 Plus and Minus. Minimum bounds the final hit. The signed
  runtime helpers use wider intermediates. Fixed has scale 1000 and division
  truncates toward zero. Movement here takes whole grid steps. With coordinates
  below 4096 the largest squared distance is twice 4095 squared, within U32.
  The harness bounds ticks to 1320 and live enemies to 100,000.
* Serialize in ID order. Traverse an EnTT view directly only for independent
  updates. Grid buckets can arrive in any order because target selection
  minimizes the pair of squared distance and stable ID. Apply requests in
  shot order. Queue deaths before mutating storage.
* Run reactions in declaration order. Record each event's pre-reduction
  phase and round, command number and causal parent. Never invoke host
  presentation during resolution.
* Run `make check` for cross-build replay, fixtures and sanitizers. The EnTT
  import marks the upstream header as a system dependency. Owned ECS code,
  generated models and benchmark systems still receive AST policy checks.
  Timing code lives separately in swarm.cpp. Lint is a regression guard,
  not a formal proof.
