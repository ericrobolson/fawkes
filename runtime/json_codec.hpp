#pragma once
// Opt-in interchange adapter. The simulation does not depend on a JSON library.
#include "core.hpp"
#include <nlohmann/json.hpp>
#include <set>
#include <string_view>

namespace game_runtime::json_detail {
using Json = nlohmann::json;

inline Json parse(std::string_view text) {
  // nlohmann treats a raw NUL as EOF and normally keeps the last duplicate key.
  if (text.empty() || text.find('\0') != std::string_view::npos)
    return Json::value_t::discarded;
  using Event = Json::parse_event_t;
  std::vector<std::set<std::string>> keys;
  bool valid = true;
  auto check = [&](int depth, Event event, Json &value) {
    if (depth > 12)
      valid = false;
    if (event == Event::object_start)
      keys.emplace_back();
    if (event == Event::object_end)
      keys.pop_back();
    if (event == Event::key && !keys.back().insert(value.get_ref<const std::string &>()).second)
      valid = false;
    return true;
  };
  auto doc = Json::parse(text.begin(), text.end(), check, false);
  if (!valid)
    return Json::value_t::discarded;
  return doc;
}

template <class T> struct Codec {
  static_assert(std::is_same_v<T, bool> || std::is_same_v<T, U> || std::is_same_v<T, Seq>);
  static Json write(T v) { return v; }
  static bool read(const Json &j, T &out) {
    if constexpr (std::is_same_v<T, bool>) {
      if (!j.is_boolean())
        return false;
      out = j.get<bool>();
    } else {
      // get<T> alone would silently truncate floats, signed numbers and wide integers.
      if (!j.is_number_unsigned() || j.get<Seq>() > std::numeric_limits<T>::max())
        return false;
      out = j.get<T>();
    }
    return true;
  }
};

template <> struct Codec<std::optional<Seq>> {
  static Json write(std::optional<Seq> v) { return v ? Json(*v) : Json(nullptr); }
  static bool read(const Json &j, std::optional<Seq> &out) {
    if (j.is_null()) {
      out.reset();
      return true;
    }
    return Codec<Seq>::read(j, out.emplace());
  }
};

template <class T> Json pack(const T &v) { return Codec<T>::write(v); }
template <class T> bool field(const Json &j, const char *name, T &out) {
  const auto it = j.find(name);
  return it != j.end() && Codec<T>::read(*it, out);
}

template <class T> struct List {
  static Json write(const std::vector<T> &values) {
    Json j = Json::array();
    for (const auto &v : values)
      j.push_back(pack(v));
    return j;
  }
  static bool read(const Json &j, std::vector<T> &out) {
    if (!j.is_array())
      return false;
    for (const auto &item : j) {
      if (!Codec<T>::read(item, out.emplace_back()))
        return false;
    }
    return true;
  }
};

template <class T> std::string encode(const char *game, U version, const T &v) {
  return Json{{"game", game}, {"version", version}, {"type", Codec<T>::name}, {"data", pack(v)}}
      .dump();
}

template <class T> Result<T> decode(const char *game, U version, std::string_view text) {
  auto j = parse(text);
  U schema{};
  if (!j.is_object() || j.size() != 4 || !j.contains("game") || !j["game"].is_string() ||
      !field(j, "version", schema) || !j.contains("type") || !j.contains("data"))
    return {{}, Error::invalid};
  if (j["game"] != game || schema != version)
    return {{}, Error::incompatible};
  T value{};
  if (j["type"] != Codec<T>::name || !Codec<T>::read(j["data"], value))
    return {{}, Error::invalid};
  return {std::move(value)};
}
} // namespace game_runtime::json_detail
