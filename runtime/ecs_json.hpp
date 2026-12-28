#pragma once
#include "ecs.hpp"
#include "json_codec.hpp"

namespace game_runtime::json_detail {
template <> struct Codec<EntityId> {
  static constexpr auto name = "EntityId";
  static Json write(EntityId v) { return v.value; }
  static bool read(const Json &j, EntityId &v) {
    return Codec<Seq>::read(j, v.value) && v.value && v.value != std::numeric_limits<Seq>::max();
  }
};
template <class... C> struct Codec<World<C...>> {
  using Storage = World<C...>;
  static constexpr auto name = "Entities";
  template <class T> static void save(Json &parts, const Storage &w, EntityId id) {
    if constexpr (std::is_empty_v<T>) {
      if (w.template has<T>(id))
        parts[Codec<T>::name] = pack(T{});
    } else if (auto p = w.template get<T>(id))
      parts[Codec<T>::name] = pack(*p);
  }
  static Json write(const Storage &w) {
    Json rows = Json::array();
    w.ordered([&](EntityId id) {
      Json parts = Json::object();
      (save<C>(parts, w, id), ...);
      rows.push_back({{"id", pack(id)}, {"components", std::move(parts)}});
    });
    return rows;
  }
  template <class T>
  static bool load(const Json &parts, Storage &w, EntityId id, std::size_t &count) {
    auto it = parts.find(Codec<T>::name);
    if (it == parts.end())
      return true;
    ++count;
    T value{};
    return Codec<T>::read(*it, value) && w.attach(id, value);
  }
  static bool read(const Json &rows, Storage &w) {
    if (!rows.is_array())
      return false;
    for (const auto &row : rows) {
      EntityId id;
      if (!row.is_object() || row.size() != 2 || !field(row, "id", id) ||
          !row.contains("components") || !w.advance(id.value) || !w.create())
        return false;
      const auto &parts = row["components"];
      std::size_t count = 0;
      if (!parts.is_object() || !(load<C>(parts, w, id, count) && ...) || count != parts.size())
        return false;
    }
    return true;
  }
};
} // namespace game_runtime::json_detail
