import OurScheme.Primitives
import OurScheme.Reader

/-!
# Evaluation semantics (Projects 2-4)

Primary source: HowToWriteOurScheme.md p.3-5 ("三、The part of eval() concerning error
messages").  The algorithm, transcribed:

```
if what is being evaluated is an atom but not a symbol      → return that atom
else if it is a symbol                                       → its binding, or
                                                               ERROR (unbound symbol) : abc
else // (...) – the main S-expression
  if (...) is not a (pure) list                              → ERROR (non-list) : (...)
  else if first argument of (...) is an atom ☆, not a symbol → ERROR (attempt to apply non-function) : ☆
  else if first argument of (...) is a symbol SYM
    if SYM is the name of a known function
      if the current level is not the top level, and SYM is 'clean-environment' or 'define'
        or 'exit'                                            → ERROR (level of CLEAN-ENVIRONMENT) / ...
      else if SYM is 'define' or 'set!' or 'let' or 'cond' or 'lambda'
        check the format → ERROR (DEFINE format) : <the main S-exp> ...
        evaluate ( ... )
      else if SYM is 'if' or 'and' or 'or'
        check the number of arguments → ERROR (incorrect number of arguments) : if
        evaluate ( ... )
      else check the number of arguments → ERROR (incorrect number of arguments) : abc
    else                                                     → ERROR (unbound symbol) : abc
                                                               or ERROR (attempt to apply non-function) : ☆
  else // ( ( 。。。 ) ...... )
    evaluate ( 。。。 ); if it is an internal function → check the number of arguments
      (ERROR (incorrect number of arguments) : name-of-the-function / lambda)
    else → ERROR (attempt to apply non-function) : ☆
  eval the second argument S2 ...; if the type is not correct
                                         → ERROR (xxx with incorrect argument type) : value
  eval the third argument S3 ... (and so on, left to right)
  apply the binding of the first argument to the evaluated results
```

Decisions where the documents are silent, ambiguous or contradictory (each matches the
reference implementation; see README.md):

* *Top level* (for the level errors) is the S-expression entered at the prompt itself – and
  the S-expression evaluated by `eval` (Proj4 p.6: "'eval' just amounts to calling
  EvalSExpression()").  `eval` evaluates in the global environment.
* The level check and the functional-form dispatch use the symbol written in the code
  (HowTo: "SYM is 'define' ..."); a function bound to another name is applied as an ordinary
  function (its operands are evaluated).  Applying a functional form that way is not defined
  by the documents → `ERROR : <operator>` (HowTo p.5, "error message 之「其他」").
* Argument evaluation, type checking and the division-by-zero test happen argument by
  argument, left to right (HowTo p.5 "eval the second argument S2 ... if the type of the
  evaluated result is not correct ... if no error eval the third argument S3").
* Environments: a function application evaluates the body in a new frame holding the
  parameters on top of the *global* environment (Intro p.11-12 "17. Static scoping":
  `(g 30)` → 45).  `let` (Proj3 p.2-5) evaluates all initialisers in the current environment,
  then evaluates the body in a new frame on top of the current environment.  Functions do not
  capture `let`-bound or parameter variables of the place where `lambda` was evaluated.
* `set!` (Proj4 p.7-8) assigns the innermost visible binding, otherwise the global one
  (`(f 10)` → 150, `aaa` stays 5, `bbb` becomes 100).
* `define` (Proj2 p.8, Proj3 p.7) always binds in the global environment.

## Fuel
Evaluation is genuinely unbounded (user-defined recursion), so `eval` and its mutually
recursive helpers take an explicit `fuel : Nat` that decreases on every nested call (it
bounds the nesting depth).  When it runs out the error `outOfFuel` is reported; with the
default budget this only happens for programs the reference implementation itself cannot run
(Java stack overflow).
-/

namespace OurScheme

abbrev Frame := List (String × Value)

structure State where
  input : Input
  nextId : Nat := 0
  globals : List (String × Value) := []
  frames : Array Frame := #[]
  verbose : Bool := true
  out : String := ""
  deriving Inhabited

/-- Abrupt completion of an evaluation. -/
inductive Signal where
  | error (e : EvalError)
  | exit

abbrev EvalM := ExceptT Signal (StateM State)

/-- A local environment: indices of frames (innermost first); `[]` is the global
environment. -/
abbrev Env := List Nat

def fail (e : EvalError) : EvalM α := throw (.error e)

def emit (s : String) : EvalM Unit := modify fun st => { st with out := st.out ++ s }

def freshId : EvalM Nat := modifyGet fun st => (st.nextId, { st with nextId := st.nextId + 1 })

def assocFind? (l : List (String × Value)) (k : String) : Option Value :=
  (l.find? (·.1 == k)).map (·.2)

def assocSet (l : List (String × Value)) (k : String) (v : Value) : List (String × Value) :=
  if l.any (·.1 == k) then l.map (fun p => if p.1 == k then (k, v) else p) else l ++ [(k, v)]

/-- The binding of a symbol: local frames, then user definitions, then primitives. -/
def lookup (env : Env) (name : String) : EvalM (Option Value) := do
  let st ← get
  for fid in env do
    if let some fr := st.frames[fid]? then
      if let some v := assocFind? fr name then return some v
  match assocFind? st.globals name with
  | some v => return some v
  | none => return if isPrimitiveName name then some (.prim name) else none

def defineGlobal (name : String) (v : Value) : EvalM Unit :=
  modify fun st => { st with globals := assocSet st.globals name v }

/-- `set!`: innermost visible binding, otherwise global. -/
def assign (env : Env) (name : String) (v : Value) : EvalM Unit := do
  let st ← get
  let holds (fid : Nat) : Bool := match st.frames[fid]? with
    | some fr => fr.any (·.1 == name)
    | none => false
  match env.find? holds with
  | some fid => set { st with frames := st.frames.modify fid (fun fr => assocSet fr name v) }
  | none => set { st with globals := assocSet st.globals name v }

def newFrame (fr : Frame) : EvalM Nat :=
  modifyGet fun st => (st.frames.size, { st with frames := st.frames.push fr })

/-- Messages of `define` / `clean-environment`, printed only in verbose mode
(Proj3 p.14-16). -/
def announce (s : String) : EvalM Unit := do
  if (← get).verbose then emit s

/-- Run ReadSExp on the shared input stream (Proj4 p.16-18 "哪個 input 字元是誰讀的？"). -/
def readFromInput : EvalM (Except ReadError Value) := do
  let st ← get
  let (r, rs) := readSExp ⟨st.input, st.nextId⟩
  set { st with input := rs.inp, nextId := rs.nextId }
  return r

def mkList : List Value → EvalM Value
  | [] => return .nil
  | v :: vs => do
    let rest ← mkList vs
    return .cons (← freshId) v rest

/-! ## Format rules of the functional forms (HowTo p.3-4, Proj3 p.2-9)

```
(define symbol S-expression)
(define ( one-or-more-symbols ) one-or-more-S-expressions )
(set! symbol S-expression)
(lambda (zero-or-more-symbols) one-or-more-S-expressions)
(let (zero-or-more-PAIRs) one-or-more-S-expressions)      PAIR df= ( symbol S-expression )
(cond one-or-more-AT-LEAST-DOUBLETONs)  AT-LEAST-DOUBLETON df= a list of two or more S-exps
```
"symbol" must not be a primitive symbol ("attempting to redefine system primitive" is a
format error; HowTo p.8: "the word 'symbol' should be taken to mean : a symbol that is not a
primitive symbol" ... "'define' expects that either its first argument is a symbol or its
first argument is a list of one or more symbols").  This applies to the function name and the
parameters of `define`, to the parameters of `lambda` and to the variables of `let`.
(The reference implementation accepts primitive names as `define` parameters – a documented
deviation, see TEACHER_DEVIATIONS.md.) -/

def isSym : Value → Bool
  | .sym _ => true
  | _ => false

def isUserSymbol : Value → Bool
  | .sym s => !isPrimitiveName s
  | _ => false

def symName : Value → String
  | .sym s => s
  | _ => ""

def defineFormatOk : List Value → Bool
  | (.sym s) :: rest => !isPrimitiveName s && rest.length == 1
  | (.cons _ f params) :: body =>
    isUserSymbol f && !body.isEmpty &&
      match params.toList? with
      | some ps => ps.all isUserSymbol
      | none => false
  | _ => false

def setFormatOk : List Value → Bool
  | [x, _] => isUserSymbol x
  | _ => false

def lambdaFormatOk : List Value → Bool
  | ps :: body => !body.isEmpty &&
      match ps.toList? with
      | some l => l.all isUserSymbol
      | none => false
  | [] => false

def letFormatOk : List Value → Bool
  | bs :: body => !body.isEmpty &&
      match bs.toList? with
      | some l => l.all fun b => match b.toList? with
        | some [x, _] => isUserSymbol x
        | _ => false
      | none => false
  | [] => false

def condFormatOk (clauses : List Value) : Bool :=
  !clauses.isEmpty && clauses.all fun c => match c.toList? with
    | some l => l.length ≥ 2
    | none => false

def levelName (s : String) : String :=
  if s == "define" then "DEFINE" else if s == "exit" then "EXIT" else "CLEAN-ENVIRONMENT"

mutual

/-- EvalSExp.  `top` is true only for the S-expression entered at the prompt (or given to
`eval`).  Result `none` = "no return value" (Proj3 p.10-15). -/
def eval : Nat → Env → Bool → Value → EvalM (Option Value)
  | 0, _, _, _ => fail .outOfFuel
  | n + 1, env, top, e =>
    match e with
    | .sym name => do
      match ← lookup env name with
      | some v => return some v
      | none => fail (.unboundSymbol name)
    | .cons _ op rest => do
      let some args := rest.toList? | fail (.nonList e)
      match op with
      | .sym s =>
        match ← lookup env s with
        | none => fail (.unboundSymbol s)
        | some f =>
          if !f.isFunction then fail (.nonFunction f)
          else if !top && (s == "define" || s == "clean-environment" || s == "exit") then
            fail (.level (levelName s))
          else if specialForms.contains s then evalSpecial n env e s args
          else applyFunction n env e f args
      | .cons .. =>
        -- ( ( 。。。 ) ...... ): Proj3 p.14 (f) – no value → ERROR (no return value)
        let some f ← eval n env false op | fail (.noReturnValue op)
        if f.isFunction then applyFunction n env e f args else fail (.nonFunction f)
      | _ => fail (.nonFunction op)
    | v => return some v

/-- Evaluate a non-empty sequence (bodies of `begin`, `let`, `lambda`, `cond` clauses); the
value is that of the last expression ("no return value" of earlier ones is fine,
Proj3 p.10-11 item 3). -/
def evalSeq : Nat → Env → List Value → EvalM (Option Value)
  | 0, _, _ => fail .outOfFuel
  | n + 1, env, exprs => do
    let mut last : Option Value := none
    for x in exprs do
      last ← eval n env false x
    return last

/-- Functional forms (reserved words, Proj3 p.1-2).  `e` is the main S-expression. -/
def evalSpecial : Nat → Env → Value → String → List Value → EvalM (Option Value)
  | 0, _, _, _, _ => fail .outOfFuel
  | n + 1, env, e, s, args => do
    if s == "quote" then
      -- Proj2 p.4 "quote (1)"
      match args with
      | [x] => return some x
      | _ => fail (.arity "quote")
    else if s == "define" then
      if !defineFormatOk args then fail (.format "DEFINE" e)
      match args with
      | [.sym x, expr] =>
        -- Proj3 p.12-14 (d): the "to be assigned" must evaluate to a binding
        let some v ← eval n env false expr | fail (.noReturnValue expr)
        defineGlobal x v
        announce (x ++ " defined\n")
        return none
      | (.cons _ f params) :: body =>
        let ps := (params.toList?.getD []).map symName
        let id ← freshId
        defineGlobal (symName f) (.lambda id (symName f) ps body)
        announce (symName f ++ " defined\n")
        return none
      | _ => fail (.format "DEFINE" e)
    else if s == "set!" then
      if !setFormatOk args then fail (.format "SET!" e)
      match args with
      | [x, expr] =>
        let some v ← eval n env false expr | fail (.noReturnValue expr)
        assign env (symName x) v
        return some v   -- Proj4 p.7: set! returns the value that was set
      | _ => fail (.format "SET!" e)
    else if s == "lambda" then
      if !lambdaFormatOk args then fail (.format "LAMBDA" e)
      match args with
      | ps :: body =>
        let id ← freshId
        return some (.lambda id "lambda" ((ps.toList?.getD []).map symName) body)
      | [] => fail (.format "LAMBDA" e)
    else if s == "let" then
      if !letFormatOk args then fail (.format "LET" e)
      match args with
      | bs :: body =>
        let mut fr : Frame := []
        for b in bs.toList?.getD [] do
          match b.toList? with
          | some [x, expr] =>
            let some v ← eval n env false expr | fail (.noReturnValue expr)
            fr := assocSet fr (symName x) v
          | _ => pure ()
        let fid ← newFrame fr
        evalSeq n (fid :: env) body
      | [] => fail (.format "LET" e)
    else if s == "cond" then
      if !condFormatOk args then fail (.format "COND" e)
      let clauses := args.filterMap Value.toList?
      let count := clauses.length
      let mut idx := 0
      for cl in clauses do
        idx := idx + 1
        match cl with
        | test :: body =>
          -- Proj2 p.23: 'else' is a keyword only as the first element of the last clause
          if idx == count && test.isSymbol "else" then
            return (← evalSeq n env body)
          let some tv ← eval n env false test | fail (.unboundTestCondition test)
          if tv.isTrue then
            return (← evalSeq n env body)
        | [] => pure ()
      return none
    else if s == "if" then
      match args with
      | [test, thenE] | [test, thenE, _] =>
        let some tv ← eval n env false test | fail (.unboundTestCondition test)
        if tv.isTrue then eval n env false thenE
        else match args with
          | [_, _, elseE] => eval n env false elseE
          | _ => return none   -- Proj2 p.22 "(if #f 20)" has no return value
      | _ => fail (.arity "if")
    else if s == "and" || s == "or" then
      if args.length < 2 then fail (.arity s)
      let mut last : Value := .nil
      for a in args do
        let some v ← eval n env false a | fail (.unboundCondition a)
        -- Proj2 p.21: and → first nil or the last value; or → first non-nil or the last
        if s == "and" && v.isNil then return some v
        if s == "or" && v.isTrue then return some v
        last := v
      return some last
    else -- begin
      if args.isEmpty then fail (.arity "begin")
      evalSeq n env args

/-- Apply a function value `f` to the (unevaluated) operand expressions. -/
def applyFunction : Nat → Env → Value → Value → List Value → EvalM (Option Value)
  | 0, _, _, _, _ => fail .outOfFuel
  | n + 1, env, e, f, argExprs => do
    match f with
    | .prim p =>
      if specialForms.contains p then
        -- a functional form reached through another name: operands are evaluated like
        -- parameters, the application itself is not defined by the documents
        for a in argExprs do
          let some _ ← eval n env false a | fail (.unboundParameter a)
        match e with
        | .cons _ op _ => fail (.other op)
        | _ => fail (.other f)
      let some info := primInfo? p | fail (.other f)
      if !arityOk info argExprs.length then fail (.arity p)
      let mut vals : Array Value := #[]
      for a in argExprs do
        -- Proj3 p.13 (a): every actual parameter must evaluate to a binding
        let some v ← eval n env false a | fail (.unboundParameter a)
        if !info.argType.accepts v then fail (.argType p v)
        if p == "/" && vals.size > 0 && isZero v then fail .divByZero
        vals := vals.push v
      callPrimitive n p vals.toList
    | .lambda _ name params body =>
      -- nameless functions report "lambda": HowTo p.4 / Proj3 p.7 write "lambda expression",
      -- Proj3 p.8 writes "lambda"; the judge answers (corpus p3_q8, the Proj3 p.7 example
      -- itself) and the reference implementation use "lambda"
      if params.length != argExprs.length then fail (.arity name)
      let mut fr : Frame := []
      for (x, a) in params.zip argExprs do
        let some v ← eval n env false a | fail (.unboundParameter a)
        fr := assocSet fr x v
      let fid ← newFrame fr
      evalSeq n [fid] body
    | _ => fail (.nonFunction f)

/-- Semantics of the primitive functions on evaluated arguments (arity and argument types
have already been checked). -/
def callPrimitive : Nat → String → List Value → EvalM (Option Value)
  | 0, _, _ => fail .outOfFuel
  | n + 1, p, vals => do
    match p, vals with
    -- Constructors / accessors (Proj2 p.3-4)
    | "cons", [a, b] => return some (.cons (← freshId) a b)
    | "list", vs => return some (← mkList vs)
    | "car", [.cons _ a _] => return some a
    | "cdr", [.cons _ _ d] => return some d
    -- Primitive predicates (Proj2 p.4, examples p.13-16)
    | "atom?", [v] => return some (.ofBool !v.isCons)
    | "pair?", [v] => return some (.ofBool v.isCons)
    | "list?", [v] => return some (.ofBool v.isProperList)
    | "null?", [v] => return some (.ofBool v.isNil)
    | "integer?", [v] => return some (.ofBool (match v with | .int _ => true | _ => false))
    | "real?", [v] | "number?", [v] => return some (.ofBool v.isNumber)
    | "string?", [v] => return some (.ofBool v.stringContent?.isSome)
    | "boolean?", [v] => return some (.ofBool (match v with | .nil | .t => true | _ => false))
    | "symbol?", [v] => return some (.ofBool (match v with | .sym _ => true | _ => false))
    -- Arithmetic, logical and string operations (Proj2 p.4-5, p.16-20)
    | "+", vs | "-", vs | "*", vs | "/", vs => return some (arith p vs)
    | "not", [v] => return some (.ofBool v.isNil)
    | ">", vs | ">=", vs | "<", vs | "<=", vs | "=", vs =>
      return some (.ofBool (chain (numCompare p) vs))
    | "string-append", vs =>
      return some (.str (← freshId) (String.join (vs.map fun v => v.stringContent?.getD "")))
    | "string>?", vs | "string<?", vs | "string=?", vs =>
      return some (.ofBool (chain (fun a b =>
        strCompare p (a.stringContent?.getD "") (b.stringContent?.getD "")) vs))
    -- Equivalence testers (Proj2 p.5, p.20-21)
    | "eqv?", [a, b] => return some (.ofBool (eqv a b))
    | "equal?", [a, b] => return some (.ofBool (equal a b))
    -- Environment (Proj2 p.5-6, Proj3 p.14-16)
    | "clean-environment", [] =>
      modify fun st => { st with globals := [] }
      announce "environment cleaned\n"
      return none
    | "exit", [] => throw .exit
    | "verbose", [v] =>
      modify fun st => { st with verbose := v.isTrue }
      return some (.ofBool v.isTrue)
    | "verbose?", [] => return some (.ofBool (← get).verbose)
    -- Error objects (Proj4 p.1)
    | "create-error-object", [v] => return some (.errObj (← freshId) (v.stringContent?.getD ""))
    | "error-object?", [v] => return some (.ofBool (match v with | .errObj .. => true | _ => false))
    -- Input (Proj4 p.1-3, p.15-18)
    | "read", [] =>
      match ← readFromInput with
      | .ok v => return some v
      | .error err => return some (.errObj (← freshId) err.message)
    -- Output (Proj4 p.3-6)
    | "write", [v] =>
      emit (writeText v)
      return some v
    | "display-string", [v] =>
      emit (v.stringContent?.getD "")
      return some v
    | "newline", [] =>
      emit "\n"
      return some .nil
    | "symbol->string", [.sym s] => return some (.str (← freshId) s)
    -- Proj4 p.4: an INT in decimal, a FLOAT with printf("%.3f") (the reference
    -- implementation first narrows FLOATs to 32-bit floats: deviation D3)
    | "number->string", [v] => return some (.str (← freshId) (atomText v))
    -- eval (Proj4 p.6): EvalSExpression at the top level, in the global environment
    | "eval", [v] => eval n [] true v
    | _, _ => fail (.other (.prim p))

end

end OurScheme
