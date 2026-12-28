#pragma once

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
enum class Error : std::uint8_t { ok, rejected, invariant, limit, overflow };

template <class... Ts> using Commands = std::variant<Ts...>;
template <class... Ts> using Events = std::variant<Ts...>;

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
  template <class T> struct EventRule {
    std::function<Error(State &, const T &)> reduce;
    std::vector<std::function<std::optional<Event>(const State &, const T &)>> reactions;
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

  // Invoke even type-erased callbacks through const captures.
  template <class F> static auto readonly(F fn) {
    return [fn = std::move(fn)](auto &...args) -> decltype(auto) { return fn(args...); };
  }

public:
  template <class T> class CommandBuilder {
    CommandRule<T> &rule;
    bool &invalid;

  public:
    CommandBuilder(CommandRule<T> &r, bool &bad) : rule(r), invalid(bad) {}
    template <class F> CommandBuilder &require(F guard) {
      rule.guards.emplace_back(readonly(std::move(guard)));
      return *this;
    }
    template <class F> CommandBuilder &emit(F fn) {
      if (rule.emit)
        invalid = true;
      rule.emit = readonly(std::move(fn));
      return *this;
    }
  };

  template <class T> class EventBuilder {
    EventRule<T> &rule;
    bool &invalid;

  public:
    EventBuilder(EventRule<T> &r, bool &bad) : rule(r), invalid(bad) {}
    template <class F> EventBuilder &reduce(F fn) {
      if (rule.reduce)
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
    template <class F> EventBuilder &react(F fn) {
      return when([](const State &, const T &) { return true; }, std::move(fn));
    }
    template <class Predicate, class F> EventBuilder &when(Predicate test, F fn) {
      rule.reactions.emplace_back([test = std::move(test), fn = std::move(fn)](
                                      const State &state, const T &event) -> std::optional<Event> {
        if (!test(state, event))
          return std::nullopt;
        return Event{fn(state, event)};
      });
      return *this;
    }
  };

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
    template <class F> Builder &invariant(F check) {
      definition.invariants.emplace_back(readonly(std::move(check)));
      return *this;
    }
    std::optional<Game> build() const {
      if (invalid || !(std::get<CommandRule<Cs>>(definition.commands).emit && ...) ||
          !definition.valid(definition.initial))
        return std::nullopt;
      return Game(definition);
    }
  };

  static Builder builder(State initial) { return Builder(std::move(initial)); }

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

    template <class T>
    Error apply(State &staged, const T &event, std::vector<Event> &pending,
                std::uint32_t budget) const {
      const auto &rule = std::get<EventRule<T>>(definition->events);
      if (rule.reduce) {
        auto result = rule.reduce(staged, event);
        if (result != Error::ok)
          return result;
      }
      if (!definition->valid(staged))
        return Error::invariant;
      for (const auto &react : rule.reactions) {
        if (auto next = react(staged, event)) {
          if (pending.size() >= budget)
            return Error::limit;
          pending.push_back(std::move(*next));
        }
      }
      return Error::ok;
    }

  public:
    const State &state() const { return current; }
    const auto &events() const { return log; }
    const auto &commands() const { return inputs; }

    Error submit(Command cmd, std::uint32_t budget = 64) {
      auto first = std::visit([this](const auto &c) { return this->start(c); }, cmd);
      if (!first)
        return Error::rejected;
      if (!budget)
        return Error::limit;
      State staged = current;
      std::vector<Event> pending;
      pending.push_back(std::move(*first));
      for (std::size_t i = 0; i < pending.size(); ++i) {
        // Reactions can grow the queue, so never visit a reference into it.
        const Event event = pending[i];
        auto result =
            std::visit([&](const auto &e) { return apply(staged, e, pending, budget); }, event);
        if (result != Error::ok)
          return result;
      }
      current = std::move(staged);
      inputs.push_back(std::move(cmd));
      log.insert(log.end(), pending.begin(), pending.end());
      return Error::ok;
    }
  };

  Session create() const { return Session(rules); }
};
} // namespace fawkes
