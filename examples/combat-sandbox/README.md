# Combat Sandbox

Run `make run GAME=combat-sandbox` from the project root. Enter 1 for Hero,
then 2 for TrainingDummy. Repeat twice. The three attacks deal 10, 10 and 5
damage. The encounter ends at zero health. Enter `restart` or `quit`.

For a scripted session use `make run GAME=combat-sandbox < tests/attack.txt`.
The declarations in game.lisp implement the guards, bounded damage and death
rule. tests.lisp names entities in scripted scenarios. The terminal only knows
about generated choices, public slots and public facts.
