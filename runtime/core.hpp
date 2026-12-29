#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace game_runtime {
enum class Error : std::uint32_t {
  ok = 0,
  rejected = 1,
  overflow = 2,
  zero = 3,
  invariant = 4,
  limit = 5,
  incompatible = 6,
  invalid = 7
};
template <class T> struct Result {
  T value{};
  Error error{};
  explicit operator bool() const { return error == Error::ok; }
};
template <class Tag> struct Id {
  std::uint32_t value;
  bool operator==(const Id &) const = default;
};
using I = std::int32_t;
using Wide = std::int64_t;
using U = std::uint32_t;
using Seq = std::uint64_t;
inline Result<I> narrow(Wide v) {
  if (v < std::numeric_limits<I>::min() || v > std::numeric_limits<I>::max())
    return {0, Error::overflow};
  return {static_cast<I>(v)};
}
inline Result<I> add(I a, I b) { return narrow(Wide{a} + b); }
inline Result<I> sub(I a, I b) { return narrow(Wide{a} - b); }
inline Result<I> mul(I a, I b) { return narrow(Wide{a} * b); }
inline Result<I> divide(I a, I b) { return b ? narrow(Wide{a} / b) : Result<I>{0, Error::zero}; }
struct Fixed {
  I raw;
  static constexpr I scale = 1000;
  static Result<Fixed> convert(Result<I> r) { return {{r.value}, r.error}; }
  Result<Fixed> times(Fixed b) const { return convert(narrow(Wide{raw} * b.raw / scale)); }
  Result<Fixed> over(Fixed b) const {
    return b.raw ? convert(narrow(Wide{raw} * scale / b.raw)) : Result<Fixed>{{}, Error::zero};
  }
};
// Invalid component reads outrank overflow regardless of operand evaluation order.
struct Math {
  Error error{};
  U minus(U a, U b) {
    if (a < b) {
      if (error == Error::ok)
        error = Error::overflow;
      return 0;
    }
    return a - b;
  }
  U plus(U a, U b) {
    if (a > std::numeric_limits<U>::max() - b) {
      if (error == Error::ok)
        error = Error::overflow;
      return 0;
    }
    return a + b;
  }
};
using Bytes = std::vector<std::uint8_t>;
template <class T> void put(Bytes &out, T v) {
  static_assert(std::is_unsigned_v<T> || std::is_enum_v<T>);
  auto x = static_cast<Seq>(v);
  for (std::size_t i = 0; i < sizeof(T); ++i) {
    out.push_back(static_cast<std::uint8_t>(x & 255U));
    x >>= 8;
  }
}
inline void put(Bytes &out, bool v) { out.push_back(v ? 1 : 0); }
inline Seq digest(const Bytes &data) {
  Seq h = 14695981039346656037ULL;
  for (auto v : data)
    h = (h ^ v) * 1099511628211ULL;
  return h;
}
template <class M> class Session {
public:
  using State = typename M::State;
  using Event = typename M::Event;
  using Command = typename M::Command;
  struct Entry {
    Seq sequence;
    U round;
    typename M::Phase phase;
    std::optional<Seq> parent;
    Seq command;
    Event event;
  };
  const State &state() const { return current; }
  const auto &events() const { return log; }
  const auto &commands() const { return inputs; }
  Bytes snapshot() const {
    Bytes b;
    put(b, M::version);
    M::encode(b, current);
    return b;
  }
  Bytes journal() const {
    auto b = snapshot();
    for (const auto &c : inputs) {
      put(b, U{1});
      M::encode(b, c);
    }
    put(b, U{0});
    for (const auto &e : log) {
      put(b, e.sequence);
      put(b, e.round);
      put(b, e.phase);
      put(b, e.parent.value_or(0));
      put(b, e.command);
      M::encode(b, e.event);
    }
    return b;
  }
  Error submit(Command c, U budget = 64) { return apply(c, budget); }
  // A snapshot begins a fresh journal. Replay commands to retain history.
  static Result<Session> restore(State state) {
    if (auto err = M::invariant(state); err != Error::ok)
      return {{}, err};
    Session session;
    session.current = std::move(state);
    return {std::move(session)};
  }
  static Result<State> replay_events(U version, const std::vector<Entry> &entries) {
    if (version != M::version)
      return {{}, Error::incompatible};
    State s = M::initial();
    Seq seq = 0;
    for (const auto &e : entries) {
      if (e.sequence != ++seq || e.round != s.fround || e.phase != s.fphase)
        return {{}, Error::invalid};
      if (auto err = M::reduce(s, e.event); err != Error::ok)
        return {{}, err};
    }
    return {s};
  }
  static Result<Session> replay_commands(U version, const std::vector<Command> &cmds,
                                         U budget = 64) {
    if (version != M::version)
      return {{}, Error::incompatible};
    Session session;
    for (auto c : cmds)
      if (auto err = session.submit(c, budget); err != Error::ok)
        return {{}, err};
    return {std::move(session)};
  }

private:
  State current = M::initial();
  std::vector<Entry> log;
  std::vector<Command> inputs;
  Error apply(Command c, U budget) {
    std::vector<std::pair<Event, std::optional<Seq>>> queue;
    std::optional<Seq> parent;
    auto emit = [&](Event e) { queue.emplace_back(e, parent); };
    if (auto err = M::start(current, c, emit); err != Error::ok)
      return err;
    if (inputs.size() == std::numeric_limits<Seq>::max())
      return Error::overflow;
    State staged = current;
    std::vector<Entry> pending;
    for (std::size_t i = 0; i < queue.size(); ++i) {
      if (i >= budget)
        return Error::limit;
      const auto [event, cause] = queue[i];
      const auto round = staged.fround;
      const auto phase = staged.fphase;
      if (auto err = M::reduce(staged, event); err != Error::ok)
        return err;
      if (pending.size() == std::numeric_limits<Seq>::max() - log.size())
        return Error::overflow;
      parent = static_cast<Seq>(log.size() + pending.size()) + 1;
      pending.push_back({*parent, round, phase, cause, static_cast<Seq>(inputs.size()) + 1, event});
      if (auto err = M::react(staged, event, emit); err != Error::ok)
        return err;
    }
    current = std::move(staged);
    inputs.push_back(c);
    log.insert(log.end(), pending.begin(), pending.end());
    return Error::ok;
  }
};
} // namespace game_runtime
