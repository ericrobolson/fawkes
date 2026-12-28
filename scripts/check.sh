set -euo pipefail
mkdir -p .build
temp=$(mktemp -d .build/check.XXXXXX)
for name in a b; do OUTPUT="$temp/$name" python3 scripts/generate.py; done
diff -ru "$temp/a" "$temp/b"
zig build -j3 "-Dgame=$OUTPUT" -Doptimize=ReleaseFast --prefix .build/release
match=tests/match.txt
if [[ $GAME == combat-sandbox ]]; then match=tests/attack.txt; fi
play() {
  "$1" --digest < "$match" > "$temp/$2"
  grep 'digest ' "$temp/$2"
}
play zig-out/bin/play debug
play .build/release/bin/play release
diff "$temp/debug" "$temp/release"
dest=zig-out/unreal/Source/GameCore
test -s "$dest/GameCore.Build.cs" && test -s "$dest/Private/Module.cpp" || exit 1
if grep -rF "$PWD" "$dest"; then exit 1; fi
flags=(-std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic-errors -fno-exceptions -fno-rtti "-I$dest/Public")
zig c++ "${flags[@]}" -c "$dest/Private/game.cpp" -o "$temp/export.o"
if command -v c++ >/dev/null; then
  sources=("$dest/Private/game.cpp" "-I$OUTPUT")
  c++ "${flags[@]}" "${sources[@]}" runner/main.cpp -o "$temp/other"
  play "$temp/other" other.log
  diff "$temp/debug" "$temp/other.log"
  san=(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  if [[ $(uname) == Linux ]]; then san+=(-no-pie); fi
  if echo 'int main(){}' | c++ "${san[@]}" -x c++ - -o "$temp/probe"; then
    if [[ $GAME == combat-sandbox ]]; then
      suite=(tests/combat.cpp)
    else
      suite=(tests/main.cpp tests/json.cpp "$temp/abi.o")
      zig cc -std=c11 -Iruntime -c tests/abi.c -o "$temp/abi.o"
    fi
    c++ "${flags[@]}" "${san[@]}" "${sources[@]}" "${suite[@]}" -o "$temp/sanitized"
    ASAN_OPTIONS=detect_leaks=0 "$temp/sanitized"
  else echo "Sanitizer runtime unavailable"; fi
else echo "Second compiler and sanitizers unavailable"; fi
# Exercise a real source edit in an isolated copy with the same compiler.
if [[ $GAME == rock-paper-scissors ]]; then
  mkdir -p "$temp/examples"
  cp -R "examples/$GAME" "$temp/examples/"
  sed 's/(define goal (Lit 2))/(define goal (Lit 1))/' "examples/$GAME/game.lisp" > "$temp/examples/$GAME/game.lisp"
  cp .clang-format "$temp"
  ln -s "$PWD/compiler" "$temp/compiler"
  generator=$PWD/scripts/generate.py
  (cd "$temp"; OUTPUT=short python3 "$generator")
  zig build -j3 "-Dgame=$temp/short" --prefix "$temp/one"
  "$temp/one/bin/play" < tests/match.txt > "$temp/one.log"
  grep 'MatchEnded winner=OneWins' "$temp/one.log"
  grep -m1 'phase=Over round=1 target=1 scoreOne=1' "$temp/one.log"
fi
