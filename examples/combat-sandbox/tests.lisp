(cl:in-package :gamec.dsl)
(coalton-toplevel
 (define strike-step (Tuple "Hero" "TrainingDummy"))
 (define spec
   (Game "CombatSandbox" 1
     (Cons (Scenario "FirstHit" (make-list strike-step) (Same (hp dummy) (Lit 15)))
       (Cons (Scenario "Finish" (make-list strike-step strike-step strike-step)
                       (Both (Same (hp dummy) (Lit 0)) (Same (Field "phase") (Tag "Phase" "Over"))))
             encounter)))))
