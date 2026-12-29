#include "ecs.hpp"
#include "check.hpp"
using namespace game_runtime;
struct Hp {
  U amount;
  bool operator==(const Hp &) const = default;
};
struct Hostile {};
int main() {
  World<Hp, Hostile> w;
  auto a = w.create().value, b = w.create().value;
  CHECK(a.value == 1 && b.value == 2 && !w.get<Hp>(a));
  CHECK(w.attach(b, Hp{2}) && w.attach(b, Hostile{}) && !w.attach(b, Hp{3}));
  auto copy = w;
  CHECK(copy == w && w.destroy(a) && !w.destroy(a) && w.create().value.value == 3);
  w.each<Hp, Hostile>([](EntityId, Hp &hp, auto &&...) { hp.amount = 5; });
  CHECK(copy.get<Hp>(b)->amount == 2 && w.get<Hp>(b)->amount == 5);
  Math m;
  CHECK(!w.read(m, a, &Hp::amount) && m.error == Error::invalid);
  // Exercise both possible evaluation orders of a missing read and an overflow.
  CHECK(!m.minus(0, 1) && m.error == Error::invalid);
  CHECK(!m.plus(UINT32_MAX, 1) && m.error == Error::invalid);
  Math reversed;
  CHECK(!reversed.minus(0, 1) && reversed.error == Error::overflow);
  CHECK(!w.read(reversed, a, &Hp::amount) && reversed.error == Error::invalid);
  CHECK(w.advance(UINT64_MAX) && w.create().error == Error::overflow);
}
