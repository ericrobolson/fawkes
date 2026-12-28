#pragma once
#include "core.hpp"
#include "entt_import.hpp"
#include <map>

namespace game_runtime {
struct EntityId {
  Seq value{};
  auto operator<=>(const EntityId &) const = default;
};
inline void put(Bytes &out, EntityId id) { put(out, id.value); }

// Only stable IDs cross the storage boundary. Map traversal defines wire order.
template <class... Components> class World {
  entt::registry registry;
  std::map<EntityId, entt::entity> handles;
  Seq next = 1;
  // Copy directly between known handles. No per-component tree lookup.
  template <class C> void clone(const World &src, entt::entity from, entt::entity to) {
    if constexpr (std::is_empty_v<C>) {
      if (src.registry.template all_of<C>(from))
        registry.emplace<C>(to);
    } else if (auto p = src.registry.template try_get<C>(from)) {
      registry.emplace<C>(to, *p);
    }
  }
  entt::entity insert(EntityId id) {
    auto h = registry.create();
    registry.emplace<EntityId>(h, id);
    handles.emplace_hint(handles.end(), id, h);
    return h;
  }
  template <class C> bool same(const World &other, EntityId id) const {
    if (has<C>(id) != other.has<C>(id))
      return false;
    if constexpr (!std::is_empty_v<C>)
      if (auto p = get<C>(id))
        return *p == *other.get<C>(id);
    return true;
  }

public:
  World() = default;
  World(World &&) = default;
  World &operator=(World &&) = default;
  World(const World &src) {
    for (auto [id, from] : src.handles) {
      auto to = insert(id);
      (clone<Components>(src, from, to), ...);
    }
    next = src.next;
  }
  World &operator=(const World &src) { return *this = World(src); }
  bool operator==(const World &other) const {
    if (next != other.next || size() != other.size())
      return false;
    for (const auto &item : handles) {
      auto id = item.first;
      if (!other.contains(id) || !(same<Components>(other, id) && ...))
        return false;
    }
    return true;
  }
  auto size() const { return handles.size(); }
  Seq cursor() const { return next; }
  bool advance(Seq n) {
    if (n < next)
      return false;
    next = n;
    return true;
  }
  Result<EntityId> create() {
    if (next == std::numeric_limits<Seq>::max() ||
        size() >= entt::entt_traits<entt::entity>::entity_mask)
      return {{}, Error::overflow};
    EntityId id{next++};
    insert(id);
    return {id};
  }
  bool destroy(EntityId id) {
    auto it = handles.find(id);
    if (it == handles.end())
      return false;
    registry.destroy(it->second);
    handles.erase(it);
    return true;
  }
  bool contains(EntityId id) const { return handles.contains(id); }
  template <class C> bool has(EntityId id) const {
    auto it = handles.find(id);
    return it != handles.end() && registry.all_of<C>(it->second);
  }
  template <class C> bool attach(EntityId id, C value) {
    static_assert((std::is_same_v<C, Components> || ...));
    auto it = handles.find(id);
    if (it == handles.end() || registry.all_of<C>(it->second))
      return false;
    registry.emplace<C>(it->second, value);
    return true;
  }
  template <class C> const C *get(EntityId id) const {
    auto it = handles.find(id);
    return it == handles.end() ? nullptr : registry.try_get<C>(it->second);
  }
  template <class C> C *get(EntityId id) {
    return const_cast<C *>(std::as_const(*this).template get<C>(id));
  }
  template <class C, class V> V read(Math &math, EntityId id, V C::*member) const {
    if (auto p = get<C>(id))
      return p->*member;
    math.error = Error::invalid;
    return {};
  }
  template <class F> void ordered(F fn) const {
    for (const auto &item : handles)
      fn(item.first);
  }
  template <class C, class F> bool every(F fn) const {
    auto view = registry.view<const C>();
    for (auto h : view)
      if (fn(registry.get<C>(h)) != Error::ok)
        return false;
    return true;
  }
  // Independent batched reducers only. No structural mutation during a view.
  template <class... C, class F> void each(F fn) {
    auto view = registry.view<const EntityId, C...>();
    view.each([&](const EntityId &id, auto &...data) { fn(id, data...); });
  }
};
} // namespace game_runtime
