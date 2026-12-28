set -euo pipefail
flags=(-std=c++20 -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Werror -pedantic-errors -Iruntime "-I$OUTPUT/include")
unit="$OUTPUT/src/game.cpp"
clang-tidy --quiet "$unit" -- "${flags[@]}"
resource=$(dirname "$(command -v clang-tidy)")/../lib/clang
if command -v clang >/dev/null; then
  flags+=("-resource-dir=$(clang -print-resource-dir)")
else
  for dir in "$resource"/*; do
    if [[ -f "$dir/include/stddef.h" ]]; then flags+=("-resource-dir=$dir"); break; fi
  done
fi
python3 scripts/policy.py "$unit" "${flags[@]}"
if [[ $GAME == combat-sandbox ]]; then
  python3 scripts/policy.py benchmarks/systems.hpp -x c++-header "${flags[@]}"
fi
python3 scripts/policy.py tests/fixtures/good.cpp "${flags[@]}"
for bad in float time unordered platform random; do
  rc=0
  python3 scripts/policy.py "tests/fixtures/$bad.cpp" "${flags[@]}" || rc=$?
  [[ $rc == 2 ]] || { echo "policy fixture failed: $bad"; exit 1; }
done
