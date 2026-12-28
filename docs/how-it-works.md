# From a Coalton form to a playable simulation

Run `make install` once and `make run` for Rock Paper Scissors. Use
`make run GAME=combat-sandbox` for the encounter. Both programs read one
number per line. To exercise both games and the compiler use `make check`.

1. Make selects the example folder. SBCL loads game.lisp and tests.lisp.
   Coalton checks that constructors take the right kinds of arguments. A
   string naming a field can still be misspelled at this stage.
2. In [ast.lisp](../compiler/ast.lisp), GameSpec contains a list of Decl
   values. The Expr type is a tree, so `(Minus a b)` describes an operation
   to perform in the game. Coalton's `lower` resolves names against bindings
   and checks gameplay types. A Lit holds a U32, even though the compiler
   can represent much larger integers.
3. [Validation](../compiler/validate.lisp) gathers declarations before
   checking uses. It checks signatures, constructors, scopes, writes, phase
   reachability and rule cycles. The validated-game keeps component layouts,
   initial entities and writes as separate rows. Expression leaves in these
   rows still contain checked C++ expressions. This IR is target-specific.
4. [Emission](../compiler/emit.lisp) produces records, the model functions,
   scenarios, and terminal prompts. [JSON generation](../compiler/json.lisp)
   uses the same field lists. The publication script formats the products,
   checks existing hashes and writes the manifest last.
5. The runner parses two choices. The generated start function checks
   inputs and guards, then emits the first fact. Session drains a FIFO.
   A reducer sees the previous state and reactions see the updated state.
   A failed command discards the entire stage.

## Authoring a command

The current runner supports a single Action with two enum or Entity inputs.
To make a new game, copy an example, change its Game name and replace its
Action. Give the initial Fact the corresponding parameter list. For example,
Combat Sandbox defines the following pair.

```lisp
(Action "Attack" participants allowed "AttackPerformed" (make-list attacker victim))
(Fact "AttackPerformed" participants True Nil)
```

Here `participants` pairs names with type strings. `allowed` is a Bool
expression. True makes the event public and Nil gives it no slot writes.
A React declaration takes a unique name, source fact, guard, destination
fact and arguments in destination order. For example, this fires after damage
has already changed health.

```lisp
(React "CheckDeath" "DamageDealt" (Same (hp victim) (Lit 0))
       "EntityKilled" (make-list victim))
```

Add the destination Fact, declare any phase Edge and test with Scenario.
Use a new schema version when changing wire layout or replay behavior.
See [ECS](ecs.md), [serialization](serialization.md) and
[determinism](determinism.md) for the boundaries between these stages.
