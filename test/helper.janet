# Helper code for running tests

# Turn on strict linting by default in test suite.
(put root-env *lint-warn* :strict)

(var num-tests-passed 0)
(var num-tests-run 0)
(var suite-name 0)
(var start-time 0)
(var skip-count 0)
(var skip-n 0)

(var is-verbose (os/getenv "VERBOSE"))

(defn- assert-no-tail
  "Override's the default assert with some nice error handling."
  [x &opt e]
  (++ num-tests-run)
  (when (pos? skip-n)
    (-- skip-n)
    (++ skip-count)
    (break x))
  (default e "assert error")
  (when x (++ num-tests-passed))
  (def stack (debug/stack (fiber/current)))
  (def frame (last stack))
  (def line-info (string/format "%s:%d"
                              (frame :source) (frame :source-line)))
  (if x
    (when is-verbose
      (eprintf "\e[32m✔\e[0m %s: %s: %v" line-info (describe e) x)
      (eflush) (flush))
    (do
      (eprintf "\e[31m✘\e[0m %s: %s: %v" line-info (describe e) x) (eflush) (flush)))
  x)

(defn skip-asserts
  "Skip some asserts"
  [n]
  (+= skip-n n)
  nil)

(defmacro assert :shadow
  [x &opt e]
  (def xx (gensym))
  (default e (string/format "%j" x))
  ~(do
     (def ,xx ,x)
     (,assert-no-tail ,xx ,e)
     ,xx))

(defmacro assert-error
  [msg & args]
  # msg stays a label. Existing callers pass only forms after it.
  # Optional :expected checks the thrown value:
  #   (assert-error "too large" :expected "bad slot ..." form)
  (def check-expected
    (and (not (empty? args)) (= :expected (in args 0))))
  (when check-expected
    (unless (>= (length args) 3)
      (error "assert-error: :expected requires a value and at least one form")))
  (def forms (if check-expected (tuple/slice args 2) args))
  (if check-expected
    (let [expected (in args 1)
          e (gensym)]
      ~(as-macro ,assert
         (= [true ,expected]
            (try [false (do ,;forms)]
              ([,e] [true ,e])))
         ,msg))
    (let [errsym (keyword (gensym))]
      ~(as-macro ,assert (= ,errsym (try (do ,;forms) ([_] ,errsym))) ,msg))))

(defmacro assert-error-value
  [msg errval & forms]
  (def e (gensym))
  ~(as-macro ,assert
     (= [true ,errval] (try [false (do ,;forms)] ([,e] [true ,e])))
     ,msg))

(defn check-compile-error
  [form]
  (def result (compile form))
  (assert (table? result) (string/format "expected compilation error for %j, but compiled without error" form)))

(defmacro assert-no-error
  [msg & forms]
  (def e (gensym))
  (def f (gensym))
  (if is-verbose
  ~(try (do ,;forms (as-macro ,assert true ,msg)) ([,e ,f] (as-macro ,assert false ,msg) (,debug/stacktrace ,f ,e "\e[31m✘\e[0m ")))
  ~(try (do ,;forms (as-macro ,assert true ,msg)) ([_] (as-macro ,assert false ,msg)))))

(defn start-suite [&opt x]
  (default x (dyn :current-file))
  (set suite-name
       (cond
         (number? x) (string x)
         (string x)))
  (set start-time (os/clock))
  (eprint "Starting suite " suite-name "..."))

(defn end-suite []
  (def delta (- (os/clock) start-time))
  (eprinf "Finished suite %s in %.3f seconds - " suite-name delta)
  (eprint num-tests-passed " of " num-tests-run " tests passed (" skip-count " skipped).")
  (if (not= (+ skip-count num-tests-passed) num-tests-run) (os/exit 1)))

(defn rmrf
  "rm -rf in janet"
  [x]
  (case (os/lstat x :mode)
    nil nil
    :directory (do
                 (each y (os/dir x)
                   (rmrf (string x "/" y)))
                 (os/rmdir x))
    (os/rm x))
  nil)

(defn randdir
  "Get a random directory name"
  []
  (string "tmp_dir_" (slice (string (math/random) ".tmp") 2)))
