(asdf:defsystem "gamec" :depends-on ("coalton") :serial t
 :components ((:file "compiler/ast") (:file "compiler/validate") (:file "compiler/emit") (:file "compiler/json")))
