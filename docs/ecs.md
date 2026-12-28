# Components and identity

EnTT 3.15.0 is vendored under runtime/entt with its MIT license. Only games
declaring components include it. The compiler prefixes component records
with K and fields with f to separate authored names from C++ keywords.

To give the hero armor, add this declaration to the ordered list in
[game.lisp](../examples/combat-sandbox/game.lisp).

```lisp
(Component "Armor" (make-list (Tuple "points" "U32")))
```

Add `(Tuple "Armor" (make-list (Lit 8)))` to Hero's component list.
A new entity with armor and an empty Enemy tag would look like this.

```lisp
(Entity "Guard" (make-list (Tuple "Armor" (make-list (Lit 8)))
                          (Tuple "Enemy" Nil)))
```

Constructor arguments are constant expressions in declaration order.
Fields support U32, Bool, declared enums and Entity references. References
use `(RefEntity "Hero")`. Named IDs start at one in entity declaration order.
`(HasComponent (Param "target") "Armor")` is a membership query. Put it
first in a Both guard before reading a dynamic target's armor.
`(Attr (RefEntity "Hero") "Armor" "points")` lowers to a typed pointer-to-member
read. Missing fields or a missing part on a named entity fail compilation.
An unguarded missing dynamic read or write fails resolution.

An Assign is a separate declaration attached to a Fact by name. For example,
this would replace the target's armor with zero when damage is applied.

```lisp
(Assign "DamageDealt" "target" "Armor" "points" (Lit 0))
```

Give every potential target Armor or restrict the attack guard first.
All RHS expressions use pre-event values. Repeating a destination is a
compile error. Two parameters resolving to the same destination at runtime
fail the transaction.

## Storage

World owns the registry and an ordered ID index. Creation allocates an
increasing U64 and attaches it internally. Zero is invalid and UINT64_MAX
marks exhaustion. Running out of EnTT slots also returns overflow. Destroy
removes the handle and all components. A reused handle receives a fresh ID.
Unknown IDs yield false for membership and null for lookup. Use has for
empty tags. Avoid retaining pointers across structural changes.
Named entities and their layouts must survive reconstruction. Combat death
changes HP and phase while preserving the entity for inspection. Additional
native entities may have any subset of declared components.

Session exposes const state. The generated command path copies current state
once into a private stage, reconstructing pools in ID order. It buffers new
entries and commits them after successful resolution. Journals grow with
amortized vector allocation. A failed budget, invalid reference, arithmetic
error, illegal edge or invariant discards the stage. The native benchmark
uses a separate batch reducer with deferred structural edits. It has no
general rollback. For larger generated worlds, measure a sparse undo log
against these copy costs before introducing it. Spawn and destroy are native
World operations today. The DSL covers initial composition and field edits.
