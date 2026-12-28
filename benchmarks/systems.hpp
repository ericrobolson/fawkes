#pragma once
#include "game.hpp"
#include <array>
namespace swarm {
using namespace game_runtime;
namespace g = selected;
using Pos = g::KPosition;
using Health = g::KHealth;
constexpr U side = 4096, cell = 64, width = side / cell, radius = 32, shots = 512;
struct Counters {
  Seq candidates{}, hits{}, deaths{}, events{};
};
struct Candidate {
  EntityId id;
  Pos pos;
  Health *hp;
};
struct Simulation {
  g::GameState state = g::Model::initial();
  U seed = 12491;
  Counters totals;
  std::vector<std::vector<Candidate>> grid;
  std::vector<Candidate> all;
  std::vector<Candidate> pending;
  std::vector<EntityId> dead;
  bool naive;

  // Park-Miller with a widened product. World coordinates are in [0,4095].
  U sample_coord() {
    seed = static_cast<U>((Seq{seed} * 48271) % 2147483647);
    return seed % side;
  }
  void spawn() {
    auto id = state.world.create().value;
    state.world.attach(id, Pos{sample_coord(), sample_coord()});
    state.world.attach(id, Health{3, 3});
    state.world.attach(id, g::KEnemy{});
  }
  Simulation(U count, bool scan) : grid(width * width), naive(scan) {
    for (U i = 0; i < count; ++i)
      spawn();
    all.reserve(count);
    pending.reserve(shots);
    dead.reserve(shots);
  }
  static U approach(U p, U target) { return p < target ? p + 1 : p > target ? p - 1 : p; }
  static U wave(U tick, U rate) {
    U n = (tick * rate) % (2 * side);
    return n < side ? n : 2 * side - 1 - n;
  }
  void move_and_index() {
    all.clear();
    if (!naive)
      for (auto &bucket : grid)
        bucket.clear();
    Pos player{wave(state.fround, 7), wave(state.fround, 11)};
    *state.world.get<Pos>({1}) = player;
    // The two authored entities also serve as a separate transaction probe.
    state.world.each<Pos, Health, g::KEnemy>([&](EntityId id, Pos &p, Health &hp) {
      if (id.value == 2)
        return;
      p.fx = approach(p.fx, player.fx);
      p.fy = approach(p.fy, player.fy);
      auto &bucket = naive ? all : grid[p.fy / cell * width + p.fx / cell];
      bucket.push_back({id, p, &hp});
    });
  }
  static U distance(U a, U b) { return a > b ? a - b : b - a; }
  void acquire() {
    pending.clear();
    for (U shot = 0; shot < shots; ++shot) {
      U x = sample_coord(), y = sample_coord();
      U best = radius * radius;
      Candidate chosen{};
      auto visit = [&](const auto &bucket) {
        totals.candidates += bucket.size();
        for (const auto &item : bucket) {
          U dx = distance(x, item.pos.fx), dy = distance(y, item.pos.fy);
          U d = dx * dx + dy * dy;
          if (d < best || (d == best && (!chosen.hp || item.id < chosen.id))) {
            chosen = item;
            best = d;
          }
        }
      };
      if (naive)
        visit(all);
      else {
        for (U j = (std::max(y, radius) - radius) / cell;
             j <= std::min(width - 1, (y + radius) / cell); ++j)
          for (U i = (std::max(x, radius) - radius) / cell;
               i <= std::min(width - 1, (x + radius) / cell); ++i)
            visit(grid[j * width + i]);
      }
      if (chosen.hp)
        pending.push_back(chosen);
    }
  }
  // FIFO hit requests share a pre-damage view. Defer structural changes
  // until all borrowed component pointers have been consumed.
  void reduce() {
    dead.clear();
    totals.events += pending.size();
    for (auto &hit : pending) {
      if (!hit.hp->fcurrent)
        continue;
      ++totals.hits;
      if (--hit.hp->fcurrent == 0)
        dead.push_back(hit.id);
    }
    for (auto id : dead) {
      state.world.destroy(id);
      spawn();
    }
    totals.deaths += dead.size();
    totals.events += 2 * dead.size();
    ++state.fround;
  }
};
} // namespace swarm
