(in-package :gamec)

(defun json-type (cpp name)
  (line "template<> struct Codec<selected::~a>{" cpp)
  (line "using Value=selected::~a;static constexpr auto name=\"~a\";" cpp name))

(defun json-record (cpp name fields &key (prefix "f") check world)
  (json-type cpp name)
  (line "static Json write([[maybe_unused]] const Value& v){auto j=Json::object();")
  (loop for (k) in fields do
    (line "j[\"~a\"]=pack(v.~a~a);" k prefix k))
  (when world
    (line "j[\"entities\"]=pack(v.world);j[\"nextId\"]=v.world.cursor();"))
  (line "return j;} static bool read(const Json& j,[[maybe_unused]] Value& v){")
  (when world (line "Seq cursor{};"))
  (line "return j.is_object() && j.size()==~d" (+ (length fields) (if world 2 0)))
  (when world
    (line "&& field(j,\"entities\",v.world) && field(j,\"nextId\",cursor) && v.world.advance(cursor)"))
  (loop for (k) in fields do
    (line "&& field(j,\"~a\",v.~a~a)" k prefix k))
  (when check (line "&& (~a)" check))
  (line ";}};"))

(defun json-header (ir)
  (check-type ir validated-game)
  (line "#pragma once~%#include \"game.hpp\"~%#include \"json_codec.hpp\"")
  (when (validated-game-components ir) (line "#include \"ecs_json.hpp\""))
  (line "namespace game_runtime::json_detail {")
  (loop for (ty values) in (validated-game-enums ir) do
    (json-type (fmt "T~a" ty) ty)
    (line "static Json write(Value v){return selected::valid(v)?Json(selected::show(v)):Json(nullptr);}")
    (line "static bool read(const Json& j,Value& v){if(!j.is_string())return false;")
    (loop for tag in values do
      (line "if(j==\"~a\"){v=Value::V~a;return true;}" tag tag))
    (line "return false;}};"))
  (loop for (part fields) in (validated-game-components ir) do
    (json-record (fmt "K~a" part) part fields))
  (json-record "GameState" "GameState" (validated-game-slots ir)
               :world (validated-game-components ir)
               :check "selected::Model::invariant(v)==Error::ok")
  (let ((action (validated-game-action ir)) (facts (validated-game-facts ir)))
    (json-record "Model::Command" (first action) (second action))
    (loop for (n fields) in facts do (json-record (fmt "E~a" n) n fields))
    (json-type "EventData" "Event")
    (line "static Json write(const Value& event){return std::visit([](const auto& v){")
    (line "using Payload=std::decay_t<decltype(v)>;")
    (line "return Json{{\"type\",Codec<Payload>::name},{\"data\",pack(v)}};},event);}")
    (line "static bool read(const Json& j,Value& event){")
    (line "if(!j.is_object()||j.size()!=2||!j.contains(\"type\"))return false;")
    (loop for (n) in facts do
      (line "if(j[\"type\"]==\"~a\")return field(j,\"data\",event.emplace<selected::E~a>());" n n))
    (line "return false;}};"))
  (json-record "Session::Entry" "Entry"
               '(("sequence") ("round") ("phase") ("parent") ("command") ("event"))
               :prefix ""
               :check "v.sequence>0 && v.command>0 && (!v.parent || (*v.parent>0 && *v.parent<v.sequence))")
  (loop for (ty name) in '(("Model::Command" "Commands") ("Session::Entry" "Timeline")) do
    (line "template<> struct Codec<std::vector<selected::~a>>:List<selected::~a>{" ty ty)
    (line "static constexpr auto name=\"~a\";};" name))
  (line "} namespace game_~a::json_codec {" (validated-game-name ir))
  (line "template<class T> std::string encode(const T& v){return game_runtime::json_detail::encode(title,Model::version,v);}")
  (line "template<class T> Result<T> decode(std::string_view text){return game_runtime::json_detail::decode<T>(title,Model::version,text);}")
  (line "}"))
