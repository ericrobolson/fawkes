(cl:in-package :gamec.dsl)
(coalton-toplevel
 (define spec
   (Game "RockPaperScissors" 1
     (Cons (Scenario "TieRound" (make-list (Tuple "Two" "Rock") (Tuple "One" "Rock"))
                     (Same (Field "round") (Lit 2))) rules))))
