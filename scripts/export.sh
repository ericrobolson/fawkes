set -eu
dest=zig-out/unreal/Source/GameCore
mkdir -p "$dest"/{Public,Private}
cp adapters/unreal/GameCore.Build.cs "$dest/"
cp adapters/unreal/Module.cpp "$OUTPUT/src/game.cpp" runtime/abi.inc "$dest/Private/"
cp runtime/{core.hpp,game_abi.h} "$OUTPUT/include/game.hpp" "$dest/Public/"
mkdir -p "$dest/Public/nlohmann"
cp runtime/nlohmann/{json.hpp,LICENSE.MIT} "$dest/Public/nlohmann/"
cp runtime/json_codec.hpp "$OUTPUT/include/game_json.hpp" "$dest/Public/"
mkdir -p "$dest/Public/entt"
cp runtime/entt/{entt.hpp,LICENSE} "$dest/Public/entt/"
cp runtime/{ecs.hpp,ecs_json.hpp,entt_import.hpp} "$dest/Public/"
