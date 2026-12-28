(require :asdf)
(asdf:load-system :gamec)
(let ((base (format nil "examples/~a/" (uiop:getenv "GAME"))))
  (handler-case
      (progn
        (load (concatenate 'string base "game.lisp"))
        (load (concatenate 'string base "tests.lisp"))
        (let ((ir (gamec::validate (eval '(coalton:coalton gamec.dsl::spec)))))
          (gamec::emit ir (uiop:ensure-directory-pathname (uiop:getenv "STAGE")))))
    (error (e) (format *error-output* "~agame.lisp / tests.lisp: ~a~%" base e) (uiop:quit 1))))
