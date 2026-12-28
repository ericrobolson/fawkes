"""Inspect owned declarations and expressions with libclang, plus inclusion directives."""
import re
import sys
from clang import cindex as ci

banned_type = re.compile(r"\b(float|double|unordered_(multi)?(map|set)|"
                         r"__int128|random_device|mersenne_twister_engine|"
                         r"linear_congruential_engine|uniform_(int|real)_distribution)\b")
banned_calls = {"now", "clock", "time", "rand", "srand", "random", "gettimeofday",
                "clock_gettime", "system_clock", "steady_clock", "random_device"}
bad_headers = {"windows.h", "unistd.h", "sys/time.h", "time.h", "CoreMinimal.h",
               "Engine.h", "random", "chrono", "ctime", "cstdlib", "pthread.h"}
file = sys.argv[1]
tu = ci.Index.create().parse(file, args=sys.argv[2:],
                              options=ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
for d in tu.diagnostics:
    if d.severity >= ci.Diagnostic.Error:
        sys.exit(str(d))
failures = set()


def inspect(node):
    loc = node.location
    if not loc.file or loc.is_in_system_header:
        return
    name = node.spelling
    ty = node.type.get_canonical().spelling
    if banned_type.search(ty):
        failures.add((loc.file.name, loc.line, ty))
    # libclang 18 exposes C++20 nodes missing from its Python enum.
    # Compare raw kind IDs and still inspect every owned child.
    if node._kind_id == ci.CursorKind.CALL_EXPR.value and name in banned_calls:
        failures.add((loc.file.name, loc.line, name))
    if node._kind_id == ci.CursorKind.INCLUSION_DIRECTIVE.value:
        if name in bad_headers or name.startswith(("godot_cpp/", "Engine/", "UObject/", "sys/")):
            failures.add((loc.file.name, loc.line, name))
    for child in node.get_children():
        inspect(child)


for child in tu.cursor.get_children():
    inspect(child)
for path, line, violation in sorted(failures):
    print(f"{path}:{line}: forbidden simulation dependency or type {violation}")
sys.exit(2 if failures else 0)
