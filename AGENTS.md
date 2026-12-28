Use Make and Zig for standalone C++ builds and tests. Keep bootstrap local,
simple and idempotent. Never install system tools without permission.
Author rules in Coalton. Never patch generated output. Only reducers write
state. Commands express intent, events record facts. Preserve deterministic
ordering and atomic rejection. Use portable C++20, checked fixed-width math,
ordered containers and explicit data interfaces. Avoid floating point,
engine dependencies, hidden state, exceptions, RTTI and speculative frameworks.
Preserve user changes and ignored files. Never erase arbitrary output roots.
Add regression coverage for compiler, gameplay and emission changes. Run
make check. Run required engine builds when available and report actual
results and gaps honestly.
