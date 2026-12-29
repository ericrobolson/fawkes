/// @file fawkes.hpp
/// @brief Deterministic command and event processing for C++20 games.
///
/// Start with Game<State, Commands<...>, Events<...>>::builder(initial).
/// Register guards, emitters, reducers and reactions, then call build().
/// Call create() once per match and submit() once per player intent.
///
/// Rng and Schedule are optional value types. Put them in State when
/// pending actions or future draws must survive snapshots and rollback.
/// See examples/mooncall/game.hpp for a complete turn-based implementation.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace fawkes {
/// Result of one submission. Only ok commits state and journal entries.
/// rejected means a guard failed. invariant means a state check failed.
/// limit means the event budget ran out. Reducers may also return a
/// specific error, such as overflow after a checked arithmetic operation.
enum class Error : std::uint8_t { ok, rejected, invariant, limit, overflow };

/// Reproducible simulation draws using xoshiro256** and SplitMix64.
/// Construction defaults to seed zero. Copying preserves the exact next
/// draw. Keep AI and combat draws in separate streams if they must vary
/// independently. Unsigned wraparound is intentional in both algorithms.
class Rng {
  std::array<std::uint64_t, 4> words{};

  std::uint64_t below(std::uint64_t bound) {
    if (!bound)
      return 0;
    // Discard the short remainder so every residue has the same count.
    const auto threshold = (std::uint64_t{0} - bound) % bound;
    auto value = next();
    while (value < threshold)
      value = next();
    return value % bound;
  }

public:
  Rng() : Rng(0) {}
  explicit Rng(std::uint64_t seed) {
    for (auto &word : words) {
      seed += 0x9e3779b97f4a7c15ULL;
      auto v = seed;
      v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ULL;
      v = (v ^ (v >> 27)) * 0x94d049bb133111ebULL;
      word = v ^ (v >> 31);
    }
  }
  bool operator==(const Rng &) const = default;

  /// Advance the generator once and return all 64 output bits.
  std::uint64_t next() {
    const auto result = std::rotl(words[1] * 5, 7) * 9;
    const auto t = words[1] << 17;
    words[2] ^= words[0];
    words[3] ^= words[1];
    words[1] ^= words[2];
    words[0] ^= words[3];
    words[2] ^= t;
    words[3] = std::rotl(words[3], 45);
    return result;
  }

  /// Draw in [0, bound). A zero bound returns zero without a draw.
  std::uint32_t uniform(std::uint32_t bound) { return static_cast<std::uint32_t>(below(bound)); }
  /// Draw in [lo, hi], including both ends. If hi <= lo, return lo without a draw.
  std::uint32_t range(std::uint32_t lo, std::uint32_t hi) {
    return hi <= lo ? lo : lo + static_cast<std::uint32_t>(below(std::uint64_t{hi} - lo + 1));
  }
  /// Return true with probability successes / total. Zero total returns false.
  /// Impossible and certain outcomes consume no draws.
  bool chance(std::uint32_t successes, std::uint32_t total) {
    return total && successes && (successes >= total || uniform(total) < successes);
  }
  /// Roll a die numbered 1 through sides. Zero sides returns zero.
  std::uint32_t roll(std::uint32_t sides) { return sides ? 1 + uniform(sides) : 0; }
  /// Shuffle a mutable indexed container in place with Fisher-Yates.
  template <class Container> void shuffle(Container &values) {
    for (auto i = values.size(); i > 1; --i)
      std::swap(values[i - 1], values[static_cast<std::size_t>(below(i))]);
  }
};

/// Schedule compares fields in declaration order. Lower phase runs first,
/// then higher priority, higher initiative and lower tie_breaker. Exact
/// ties preserve insertion order. Draw a random tie_breaker once at add().
struct OrderKey {
  std::uint32_t phase = 0;
  std::int32_t priority = 0;
  std::uint32_t initiative = 0;
  std::uint64_t tie_breaker = 0;
  bool operator==(const OrderKey &) const = default;
};

/// A copyable queue for small batches of actions. The game decides when to
/// pop and whether an action is still legal. For example, a replacement
/// should not inherit an action scheduled for a defeated actor.
template <class Action> class Schedule {
  struct Entry {
    OrderKey key;
    Action action;
    bool operator==(const Entry &) const = default;
  };
  std::vector<Entry> entries;

public:
  bool empty() const { return entries.empty(); }
  std::size_t size() const { return entries.size(); }
  bool operator==(const Schedule &) const = default;

  // Store the next action at the back. Insert before equal keys to keep FIFO ties.
  void add(Action action, OrderKey key = {}) {
    auto at =
        std::lower_bound(entries.begin(), entries.end(), key, [](const Entry &entry, OrderKey b) {
          const auto &a = entry.key;
          if (a.phase != b.phase)
            return a.phase > b.phase;
          if (a.priority != b.priority)
            return a.priority < b.priority;
          if (a.initiative != b.initiative)
            return a.initiative < b.initiative;
          return a.tie_breaker > b.tie_breaker;
        });
    entries.insert(at, Entry{key, std::move(action)});
  }
  /// Take the next action in O(1), or return std::nullopt if empty.
  std::optional<Action> pop() {
    if (empty())
      return std::nullopt;
    auto action = std::move(entries.back().action);
    entries.pop_back();
    return action;
  }
};

/// Player or system requests. Use a distinct value type for each intent.
template <class... Ts> using Commands = std::variant<Ts...>;
/// Facts emitted during resolution. Reducers apply these to the staged state.
template <class... Ts> using Events = std::variant<Ts...>;

/// Immutable rules shared by independent sessions. State must support
/// independent copies. Only reducers receive mutable state. Keep callbacks
/// deterministic and free of external writes, which cannot be rolled back.
template <class State, class Command, class Event> class Game;

template <class State, class... Cs, class... Es>
class Game<State, std::variant<Cs...>, std::variant<Es...>> {
public:
  using Command = std::variant<Cs...>;
  using Event = std::variant<Es...>;

private:
  template <class T> using Guard = std::function<bool(const State &, const T &)>;
  template <class T> using Emit = std::function<Event(const State &, const T &)>;
  template <class T> struct CommandRule {
    std::vector<Guard<T>> guards;
    Emit<T> emit;
  };
  template <class T> struct Reaction {
    std::int32_t priority;
    std::function<std::optional<Event>(const State &, const T &)> emit;
  };
  template <class T> struct EventRule {
    std::function<Error(State &, const T &)> reduce;
    std::vector<Reaction<T>> immediate;
    std::vector<Reaction<T>> deferred;
  };
  struct Definition {
    State initial;
    std::tuple<CommandRule<Cs>...> commands{};
    std::tuple<EventRule<Es>...> events{};
    std::vector<std::function<bool(const State &)>> invariants{};

    bool valid(const State &state) const {
      for (const auto &check : invariants)
        if (!check(state))
          return false;
      return true;
    }
  };
  std::shared_ptr<const Definition> rules;
  explicit Game(const Definition &definition)
      : rules(std::make_shared<const Definition>(definition)) {}

  // Wrapping a null callback in a lambda would hide it from build().
  template <class F> static bool missing(const F &) { return false; }
  template <class F> static bool missing(F *fn) { return fn == nullptr; }
  template <class F> static bool missing(const std::function<F> &fn) { return !fn; }

  // Invoke even type-erased callbacks through const captures.
  template <class F> static auto readonly(F fn) {
    return [fn = std::move(fn)](auto &...args) -> decltype(auto) { return fn(args...); };
  }

public:
  /// Register zero or more guards and exactly one emitter for command T.
  /// Both receive (const State&, const T&) before any reducer runs.
  template <class T> class CommandBuilder {
    CommandRule<T> &rule;
    bool &invalid;

  public:
    CommandBuilder(CommandRule<T> &r, bool &bad) : rule(r), invalid(bad) {}
    /// Check guards in registration order. The first false result rejects the command.
    template <class F> CommandBuilder &require(F guard) {
      if (missing(guard))
        invalid = true;
      rule.guards.emplace_back(readonly(std::move(guard)));
      return *this;
    }
    /// Produce the first event for a command that passed all guards.
    template <class F> CommandBuilder &emit(F fn) {
      if (rule.emit || missing(fn))
        invalid = true;
      rule.emit = readonly(std::move(fn));
      return *this;
    }
  };

  /// Configure one event type. Execution order is reducer, invariants,
  /// immediate children, then enqueue deferred follow-ups. Each reaction
  /// takes (const State&, const T&) and produces one event when eligible.
  template <class T> class EventBuilder {
    EventRule<T> &rule;
    bool &invalid;

  public:
    EventBuilder(EventRule<T> &r, bool &bad) : rule(r), invalid(bad) {}
    /// Register at most one reducer taking (State&, const T&).
    /// Return void for success or Error to signal a failure and roll back.
    template <class F> EventBuilder &reduce(F fn) {
      if (rule.reduce || missing(fn))
        invalid = true;
      rule.reduce = [fn = std::move(fn)](State &state, const T &event) -> Error {
        using Result = std::invoke_result_t<const F &, State &, const T &>;
        if constexpr (std::is_void_v<Result>) {
          fn(state, event);
          return Error::ok;
        } else {
          return fn(state, event);
        }
      };
      return *this;
    }
    /// Queue an unconditional deferred event at priority zero.
    template <class F> EventBuilder &react(F fn) { return deferred(0, std::move(fn)); }
    /// Queue a deferred event at priority zero if the predicate passes.
    template <class Predicate, class F> EventBuilder &when(Predicate test, F fn) {
      return deferred(0, std::move(test), std::move(fn));
    }
    /// Run the child and its immediate descendants before the next sibling.
    /// Higher sibling priority runs first. Equal priorities keep registration order.
    template <class F> EventBuilder &immediate(std::int32_t priority, F fn) {
      return immediate(priority, [](const State &, const T &) { return true; }, std::move(fn));
    }
    /// Check the current state at this sibling's turn, after earlier children finish.
    template <class Predicate, class F>
    EventBuilder &immediate(std::int32_t priority, Predicate test, F fn) {
      const auto at = std::find_if(rule.immediate.begin(), rule.immediate.end(),
                                   [priority](const auto &r) { return r.priority < priority; });
      rule.immediate.insert(at, reaction(priority, std::move(test), std::move(fn)));
      return *this;
    }
    /// Queue a follow-up for when the immediate stack is empty. All queued
    /// events compete by descending priority, with FIFO ties.
    template <class F> EventBuilder &deferred(std::int32_t priority, F fn) {
      return deferred(priority, [](const State &, const T &) { return true; }, std::move(fn));
    }
    /// Evaluate the predicate and construct the payload at enqueue time.
    /// Later state changes do not trigger a second check before reduction.
    template <class Predicate, class F>
    EventBuilder &deferred(std::int32_t priority, Predicate test, F fn) {
      rule.deferred.push_back(reaction(priority, std::move(test), std::move(fn)));
      return *this;
    }

  private:
    template <class Predicate, class F>
    Reaction<T> reaction(std::int32_t priority, Predicate test, F fn) {
      if (missing(test) || missing(fn))
        invalid = true;
      return {priority,
              [test = std::move(test), fn = std::move(fn)](const State &state,
                                                           const T &event) -> std::optional<Event> {
                if (!test(state, event))
                  return std::nullopt;
                return Event{fn(state, event)};
              }};
    }
  };

  /// Collect rules by type. The configure callbacks passed to command<T>()
  /// and event<T>() run immediately. Their builder references expire on return.
  class Builder {
    Definition definition;
    bool invalid = false;

  public:
    explicit Builder(State initial) : definition{std::move(initial)} {}
    template <class T, class F> Builder &command(F configure) {
      CommandBuilder<T> builder(std::get<CommandRule<T>>(definition.commands), invalid);
      configure(builder);
      return *this;
    }
    template <class T, class F> Builder &event(F configure) {
      EventBuilder<T> builder(std::get<EventRule<T>>(definition.events), invalid);
      configure(builder);
      return *this;
    }
    /// Check initial state at build time and staged state after each event.
    template <class F> Builder &invariant(F check) {
      if (missing(check))
        invalid = true;
      definition.invariants.emplace_back(readonly(std::move(check)));
      return *this;
    }
    /// Freeze the rules. Returns std::nullopt for empty callbacks, missing or duplicate command
    /// emitters, duplicate reducers, or an invalid initial state.
    std::optional<Game> build() const {
      if (invalid || !(std::get<CommandRule<Cs>>(definition.commands).emit && ...) ||
          !definition.valid(definition.initial))
        return std::nullopt;
      return Game(definition);
    }
  };

  /// Supply the starting state, including any generator seeds, for new sessions.
  static Builder builder(State initial) { return Builder(std::move(initial)); }

  /// One match with its own state, accepted commands and executed events.
  /// Replay by submitting commands() in order to a fresh session with the
  /// same rules, initial state and sufficient event budget.
  class Session {
    friend class Game;
    std::shared_ptr<const Definition> definition;
    State current;
    std::vector<Command> inputs;
    std::vector<Event> log;

    explicit Session(std::shared_ptr<const Definition> d)
        : definition(std::move(d)), current(definition->initial) {}

    template <class T> std::optional<Event> start(const T &cmd) const {
      const auto &rule = std::get<CommandRule<T>>(definition->commands);
      for (const auto &guard : rule.guards)
        if (!guard(current, cmd))
          return std::nullopt;
      return rule.emit(current, cmd);
    }

    // An immediate child suspends its parent. Use indices so growing the
    // journal never invalidates a suspended frame or consumes the C++ call stack.
    struct Frame {
      std::size_t event;
      std::size_t cursor = 0;
    };
    // One submission owns all of this scratch data. Events are stored in
    // emission order. The order vector records actual execution order,
    // which may differ when an immediate child or priority jumps the queue.
    struct Work {
      std::vector<Event> events;
      std::vector<Frame> stack;
      Schedule<std::size_t> deferred;
      std::vector<std::size_t> order;
    };

    template <class T>
    Error apply(State &staged, const T &event, Work &work, std::uint32_t budget) const {
      const auto &rule = std::get<EventRule<T>>(definition->events);
      auto &frame = work.stack.back();
      // A resumed parent has already reduced and advanced its cursor.
      if (frame.cursor == 0) {
        work.order.push_back(frame.event);
        if (rule.reduce) {
          auto result = rule.reduce(staged, event);
          if (result != Error::ok)
            return result;
        }
        if (!definition->valid(staged))
          return Error::invariant;
      }
      while (frame.cursor < rule.immediate.size()) {
        if (auto next = rule.immediate[frame.cursor++].emit(staged, event)) {
          if (work.events.size() >= budget)
            return Error::limit;
          work.stack.push_back({work.events.size()});
          work.events.push_back(std::move(*next));
          return Error::ok;
        }
      }
      for (const auto &reaction : rule.deferred) {
        if (auto next = reaction.emit(staged, event)) {
          if (work.events.size() >= budget)
            return Error::limit;
          work.deferred.add(work.events.size(), {.priority = reaction.priority});
          work.events.push_back(std::move(*next));
        }
      }
      work.stack.pop_back();
      return Error::ok;
    }

  public:
    /// Live view of the last committed state. Copy the value to retain a snapshot.
    const State &state() const { return current; }
    /// Executed events in resolution order across all committed submissions.
    const auto &events() const { return log; }
    /// Accepted inputs in submission order. Rejected attempts leave no entry.
    const auto &commands() const { return inputs; }

    /// Resolve one command atomically. The budget counts the initial event
    /// and every emitted child, including pending deferred work. Failed
    /// predicates cost no event. On any error the staged copy and both
    /// pending journals are discarded. Deliver external effects only after ok.
    Error submit(Command cmd, std::uint32_t budget = 64) {
      auto first = std::visit([this](const auto &c) { return this->start(c); }, cmd);
      if (!first)
        return Error::rejected;
      if (!budget)
        return Error::limit;
      State staged = current;
      Work work;
      work.events.push_back(std::move(*first));
      work.stack.push_back({0});
      while (!work.stack.empty()) {
        // Emitting a reaction may reallocate the event buffer.
        const Event event = work.events[work.stack.back().event];
        auto result =
            std::visit([&](const auto &e) { return apply(staged, e, work, budget); }, event);
        if (result != Error::ok)
          return result;
        if (work.stack.empty()) {
          if (auto index = work.deferred.pop())
            work.stack.push_back({*index});
        }
      }
      current = std::move(staged);
      inputs.push_back(std::move(cmd));
      for (auto index : work.order)
        log.push_back(std::move(work.events[index]));
      return Error::ok;
    }
  };

  /// Start an independent match from the initial state with empty journals.
  Session create() const { return Session(rules); }
};
} // namespace fawkes
