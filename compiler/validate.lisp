(defpackage :gamec (:use :cl) (:local-nicknames (:d :gamec.dsl)))
(in-package :gamec)
(defun fmt (pattern &rest args) (apply #'format nil pattern args))
(defstruct validated-game name version enums slots facts action rules edges checks tests components entities assignments)
(defun identifier (name)
  (unless (and (plusp (length name)) (alpha-char-p (char name 0))
               (every (lambda (c) (and (< (char-code c) 128) (alphanumericp c))) name))
    (error "unsafe identifier ~s" name))
  name)
(defun unique (names)
  (loop for (n . rest) on names do
    (identifier n)
    (when (member n rest :test #'equal) (error "duplicate definition ~a" n))))
(defun check-field (name)
  ;; record-type prefixes fields with f. Reject C++20 keywords after prefixing.
  (when (member (fmt "f~a" name) '("false" "float" "for" "friend") :test #'equal)
    (error "reserved field ~a" name)))
(defun lookup (key rows)
  (or (assoc key rows :test #'equal) (error "unknown reference ~a" key)))
(defun reachable (start edges)
  (let ((seen nil) (todo (list start)))
    (loop while todo for n = (pop todo) do
      (unless (member n seen :test #'equal)
        (push n seen)
        (loop for (a b) in edges when (equal a n) do (push b todo))))
    seen))
(defun check-cycles (rules)
  (let ((all nil) (strict nil))
    (loop for (name src guard dest) in rules do
      (push (list src dest) all)
      (when (d::unconditional guard) (push (list src dest) strict)))
    (dolist (edges (list strict all))
      (loop for (a b) in edges when (member a (reachable b edges) :test #'equal) do
        (if (eq edges strict) (error "unconditional event cycle at ~a" a)
            (warn "conditional cycle at ~a, runtime budget applies" a))))))
(defun pairs (xs) (mapcar #'d::pair-row xs))
(defun binding (prefix name ty code) (d::bind (fmt "~a~a" prefix name) ty code))
(defun validate (spec)
  (destructuring-bind (name version rows) (d::unpack spec)
    (identifier name)
    (unless (typep version '(integer 1 4294967295)) (error "invalid schema"))
    (flet ((group (kind) (loop for (k . row) in rows when (eq k kind) collect row)))
      (let* ((enums (group :enum)) (slots (group :slot)) (facts (group :fact))
             (rules (group :react)) (edges (group :edge)) (actions (group :action))
             (components (group :component)) (entities (group :entity))
             (assignments (group :assign))
             (types (append (when components '("Entity")) '("U32" "Bool") (mapcar #'first enums)))
             (tags (loop for (ty values) in enums append
                     (loop for v in values collect
                       (binding (fmt "~a:" ty) v ty (fmt "T~a::V~a" ty v)))))
             (refs (loop for (n) in entities for i from 1 collect
                     (binding "@" n "Entity" (fmt "TEntity{~d}" i))))
             (constants (append refs tags))
             (env (append constants (loop for (key ty) in slots collect
                                 (binding "." key ty (fmt "s.f~a" key) ))))
             (errors nil))
        (when (assoc "Entity" enums :test #'equal) (error "reserved type Entity"))
        (unique (append types (mapcar #'first components)))
        (loop for (key) in slots do
          (check-field key)
          (when (and components (member key '("entities" "nextId") :test #'equal))
            (error "reserved slot ~a" key)))
        (labels ((members (prefix part fields)
                   (loop for (k ty) in fields do
                     (push (binding prefix (fmt "~a.~a" part k) ty (fmt "&K~a::f~a" part k)) env))))
          (loop for c in components for n = (first c) do
            (setf (second c) (pairs (second c)))
            (unique (mapcar #'first (second c)))
            (loop for (k ty) in (second c) do
              (check-field k)
              (unless (member ty types :test #'equal) (error "~a.~a unknown type ~a" n k ty)))
            (push (binding "%" n "Component" (fmt "K~a" n)) env)
            (members "" n (second c)))
          (loop for e in entities do
            (setf (second e) (pairs (second e)))
            (unique (mapcar #'first (second e)))
            (loop for (part) in (second e) do
              (members (fmt "@~a." (first e)) part (second (lookup part components))))))
        (when (and entities (null components)) (error "entities require components"))
        (unique (loop for (kind n) in rows unless (member kind '(:edge :assign)) collect n))
        (loop for (ty values) in enums do
          (unless (<= 1 (length values) 255) (error "invalid enum ~a" ty)) (unique values))
        (unless (and (= 1 (length actions)) (<= 1 (length facts) 255))
          (error "need one action and 1..255 facts with reducers"))
        (loop for (n ty) in slots unless (member ty types :test #'equal)
              do (error "~a: unknown type ~a" n ty))
        (unless (and (equal "Phase" (second (lookup "phase" slots)))
                     (equal "U32" (second (lookup "round" slots)))) (error "invalid phase/round"))
        (dolist (r (append actions facts))
          (setf (second r) (pairs (second r)))
          (unique (mapcar #'first (second r)))
          (loop for (k ty) in (second r) do
            (check-field k)
            (unless (member ty types :test #'equal) (error "~a.~a unknown type ~a" (first r) k ty))))
        (let ((ps (second (first actions))))
          (unless (= 2 (length ps)) (error "action needs two inputs"))
          (dolist (p ps)
            (if (equal (second p) "Entity")
                (unless entities (error "entity input needs initial entities"))
                (lookup (second p) enums))))
        (check-cycles rules)
        (labels ((expr (ctx ty x scope)
                   (handler-case (d::require-type ty (d::lower scope x))
                     (error (e) (push (fmt "~a: ~a" ctx e) errors) "")))
                 (scope (params)
                   (append env (loop for (k ty) in params collect
                                 (binding "$" k ty (fmt "p.f~a" k)))))
                 (trigger (r params)
                   (destructuring-bind (n source guard dest args) r
                     (let ((fields (second (lookup dest facts))) (local (scope params)))
                       (unless (= (length fields) (length args)) (error "~a: wrong payload for ~a" n dest))
                       (list n source (expr (fmt "~a.guard" n) "Bool" guard local) dest
                             (loop for (k ty) in fields for x in args collect
                               (expr (fmt "~a.~a" n k) ty x local)))))))
          (loop for (n parts) in entities do
            (loop for part in parts for fields = (second (lookup (first part) components)) do
              (unless (= (length fields) (length (second part)))
                (error "~a: wrong constructor arity for ~a" n (first part)))
              (setf (second part)
                    (loop for (k ty) in fields for x in (second part) collect
                      (progn (unless (d::initializer x) (error "nonconstant component initializer"))
                             (expr (fmt "~a.~a" n k) ty x constants))))))
          (setf assignments
                (loop with seen = nil
                      for (ev target part k x) in assignments
                      for params = (second (lookup ev facts))
                      for ty = (second (lookup k (second (lookup part components))))
                      for key = (list ev target part k)
                      do (unless (equal "Entity" (second (lookup target params)))
                           (error "expected Entity target"))
                         (when (member key seen :test #'equal)
                           (error "duplicate assignment ~a" key))
                         (push key seen)
                      collect (list ev target part k
                                    (expr (fmt "~a.~a" ev k) ty x (scope params)))))
          (loop for slot in slots do
            (unless (d::initializer (third slot)) (error "~a: initial value must be constant" (first slot)))
            (setf (third slot) (expr (first slot) (second slot) (third slot) constants)))
          (loop for fact in facts for writes = (pairs (fourth fact)) do
            (unique (mapcar #'first writes))
            (setf (fourth fact)
                  (loop for (k x) in writes collect
                    (list k (expr (fmt "~a.~a" (first fact) k) (second (lookup k slots))
                                  x (scope (second fact)))))))
          (setf rules (loop for r in rules collect (trigger r (second (lookup (second r) facts)))))
          (let* ((action (trigger (first actions) (second (first actions))))
                 (checks (loop for (n pred) in (group :ensure) collect (expr n "Bool" pred env)))
                 (tests (loop for (n steps pred) in (group :scenario) collect
                          (list n (loop for step in (pairs steps) collect
                                    (loop for v in step for (k ty) in (second action) collect
                                      (expr n ty (if (equal ty "Entity") (d::refentity v) (d::tag ty v)) constants)))
                                (expr n "Bool" pred env)))))
            (when errors (error "~{~a~%~}" (reverse errors)))
            (let* ((phases (second (lookup "Phase" enums)))
                   (initial (third (lookup "phase" slots)))
                   (start (find initial phases :test #'equal :key (lambda (v) (fmt "TPhase::V~a" v)))))
              (unless start (error "initial phase must be a tag"))
              (dolist (e edges) (dolist (v e) (unless (member v phases :test #'equal) (error "unknown phase ~a" v))))
              (let ((missing (set-difference phases (reachable start edges) :test #'equal)))
                (when missing (error "unreachable phase ~a" missing))))
            (make-validated-game :name name :version version :enums enums :slots slots
             :components components :entities entities :assignments assignments
             :facts facts :action action :rules rules :edges edges :checks checks :tests tests)))))))
