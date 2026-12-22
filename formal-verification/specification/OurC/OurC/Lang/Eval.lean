import OurC.Lang.Value
import OurC.Lang.Pretty
import OurC.Lang.Parser
import OurC.Lang.Messages

/-!
# Projects 3–4 — statement and expression semantics (and the system-supported functions)

Sources: OurC-Proj234-Overview p.1–3, OurC-Proj3 p.1–2, OurC-Proj4 p.1–2, Grammar p.2–5.

## State
* a *store* of cells (`Option Value`, `none` = never assigned);
* global variables and user functions (the interpreter's "environment", Overview p.2:
  "This environment is composed of zero or more definitions");
* the local scopes of the running function / compound statements (block scoping as in C;
  e.g. Proj3 judge answer "undefined identifier 'm'" for a variable of an inner block that has
  ended);
* the text written by `cout` and the system-supported functions.

## Semantics decisions (each documented where it is implemented)
* evaluation order: left to right; operands of `&&`/`||` are both evaluated (judge behaviour,
  documents silent); `?:` evaluates only the chosen branch;
* a postfix `x++` / `x--` that *starts* a basic expression (`basic_expression : Identifier
  rest_of_Identifier_started_basic_exp`, Grammar p.3) yields the old value, but the variable is
  updated only after the rest of that basic expression has been evaluated (`j = i++ + ++i` with
  `i = 1` gives `j = 3, i = 3`).  The documents are silent and C leaves such expressions
  undefined; this is the judge's behaviour.  A postfix operator inside an operand
  (`unsigned_unary_exp`, e.g. `cout << i++ + ++i`) takes effect immediately;
* `cout << e1 << e2 ...` prints each operand in turn, the value of `cout << e` is the value of
  `e` (Proj3 p.2: `cout << (cout << 5)` prints `55`);
* assignment coerces to the declared type of the target (Proj3 p.1 "coercion (when needed)");
  a value parameter takes the *type of its argument value* and return values are passed on
  without coercion (judge behaviour; Proj4 p.1 (a) only says that parameter / return types are
  never checked);
* arrays are passed by reference even when declared like by-value parameters (Proj4 p.1 (b));
  `&` parameters alias the argument variable or array element (Proj4 p.2 topics 4, 6–9).

## Partiality
`eval`, `exec` and `callFunction` are `partial` (OurC while-loops and Project-4 recursion are
genuinely unbounded).  To keep the oracle usable a global step budget (`maxSteps`) and a call
depth limit (`maxDepth`) are enforced; exceeding them is reported as undefined behaviour
("possible non-termination"), never as an OurC output.
-/
namespace OurC.Lang
open OurC.Num

def maxSteps : Nat := 5000000
def maxDepth : Nat := 200

structure VarInfo where
  ty : BaseType
  /-- address of the scalar, or of element 0 of an array -/
  loc : Nat
  /-- array length -/
  size : Option Nat
  /-- array size token as written in the definition (for ListVariable) -/
  sizeTok : Option Token
  deriving Inhabited

structure EvalState where
  level : Nat
  store : Array (Option Value) := #[]
  /-- global variables, most recent definition first -/
  globals : List (String × VarInfo) := []
  funcs : List (String × FuncDef) := []
  /-- local scopes of the running code, innermost first -/
  scopes : List (List (String × VarInfo)) := []
  out : String := ""
  steps : Nat := 0
  depth : Nat := 0
  /-- deferred postfix increments of the innermost `deferScope` (type, address, name, op) -/
  pending : List (BaseType × Nat × String × String) := []

inductive Signal where
  | ub (msg : String)
  /-- `Done()` was executed -/
  | exit
  /-- `return [ expression ] ;` -/
  | ret (v : Value)

abbrev E := ExceptT Signal (StateM EvalState)

def throwUB (msg : String) : E α := throw (.ub msg)

def liftRes (r : Res) : E Value :=
  match r with
  | .ok v => pure v
  | .error m => throwUB m

def emit (s : String) : E Unit := modify fun st => { st with out := st.out ++ s }

def tick : E Unit := do
  let st ← get
  if st.steps ≥ maxSteps then throwUB "step budget exhausted (possible non-termination)"
  set { st with steps := st.steps + 1 }

def alloc (n : Nat) : E Nat := do
  let st ← get
  let base := st.store.size
  set { st with store := st.store ++ (Array.replicate n none) }
  pure base

def lookupVar (x : String) : E VarInfo := do
  let st ← get
  let rec inScopes : List (List (String × VarInfo)) → Option VarInfo
    | [] => none
    | s :: rest => match s.find? (·.1 == x) with
      | some (_, i) => some i
      | none => inScopes rest
  match inScopes st.scopes with
  | some i => pure i
  | none => match st.globals.find? (·.1 == x) with
    | some (_, i) => pure i
    | none => throwUB s!"unknown variable {x}"

def readCell (loc : Nat) (what : String) : E Value := do
  match (← get).store[loc]? with
  | some (some v) => pure v
  | _ => throwUB s!"use of uninitialized variable {what}"

def writeCell (loc : Nat) (v : Value) : E Unit :=
  modify fun st => { st with store := st.store.set! loc (some v) }

def declareIn (x : String) (info : VarInfo) : E Unit :=
  modify fun st => match st.scopes with
    | s :: rest => { st with scopes := ((x, info) :: s) :: rest }
    | [] => { st with scopes := [[(x, info)]] }

/-- Array size of a declarator: the `Constant` must be a positive integer. -/
def arraySize (t : Token) : E Nat := do
  if t.kind == .intConst then
    let n := natOfLiteral t.text
    if n > 0 then pure n else throwUB "array size must be positive"
  else throwUB "array size must be an integer constant"

/-- Allocate storage for a declarator (uninitialized). -/
def allocDeclarator (ty : BaseType) (d : Declarator) : E VarInfo := do
  match d.size with
  | none => pure { ty, loc := ← alloc 1, size := none, sizeTok := none }
  | some t =>
    let n ← arraySize t
    pure { ty, loc := ← alloc n, size := some n, sizeTok := some t }

def isCoutChain : Expr → Bool
  | .var id => id.text == "cout"
  | .binary "<<" l _ => isCoutChain l
  | _ => false

def isCinChain : Expr → Bool
  | .var id => id.text == "cin"
  | .binary ">>" l _ => isCinChain l
  | _ => false

def sortedGlobalNames (st : EvalState) : List String :=
  Str.sortStrings (st.globals.map (·.1))

def sortedFuncNames (st : EvalState) : List String :=
  Str.sortStrings (st.funcs.map (·.1))

/-- `ListVariable(char name[])`: "the definition of a particular variable" (Proj2 p.1). -/
def listVariable (name : String) : E Unit := do
  match (← get).globals.find? (·.1 == name) with
  | some (_, i) => emit (varText i.ty name i.sizeTok)
  | none => throwUB s!"ListVariable of an unknown variable {name}"

/-- `ListFunction(char name[])`: "the definition of a particular function" (Proj2 p.1). -/
def listFunction (name : String) : E Unit := do
  match (← get).funcs.find? (·.1 == name) with
  | some (_, f) => emit (funcText f)
  | none => throwUB s!"ListFunction of an unknown function {name}"

mutual
  /-- Location (declared type, address) denoted by an assignable expression
      (`Identifier [ '[' expression ']' ]`). -/
  partial def lvalue (e : Expr) : E (BaseType × Nat × String) := do
    match e with
    | .var id =>
      let i ← lookupVar id.text
      if i.size.isSome then throwUB s!"array {id.text} used without an index"
      pure (i.ty, i.loc, id.text)
    | .index id idx =>
      let i ← lookupVar id.text
      match i.size with
      | none => throwUB s!"{id.text} is not an array"
      | some n =>
        match ← eval idx with
        | .int k =>
          if k < 0 || k ≥ n then throwUB s!"array {id.text} index {k} out of range"
          pure (i.ty, i.loc + k.toNat, s!"{id.text}[{k}]")
        | _ => throwUB "array index is not an integer"
    | _ => throwUB "not an lvalue"

  partial def evalBool (e : Expr) : E Bool := do
    match ← eval e with
    | .bool b => pure b
    | v => throwUB s!"condition of type {v.typeName}"

  /-- Expression evaluation. -/
  partial def eval (e : Expr) : E Value := do
    tick
    match e with
    | .const t => liftRes (constValue t)
    | .var id =>
      if id.text == "cout" || id.text == "cin" then throwUB s!"the value of {id.text} is not accessible"
      let (_, loc, w) ← lvalue e
      readCell loc w
    | .index _ _ =>
      let (_, loc, w) ← lvalue e
      readCell loc w
    | .call id args => callFunction id.text args
    | .paren inner => eval inner
    | .sign op inner => liftRes (unop op (← eval inner))
    | .preIncDec op t =>
      let (ty, loc, w) ← lvalue t
      let v ← readCell loc w
      if !isNumeric v then throwUB s!"{op} on {v.typeName}"
      let nv ← liftRes (binop (if op == "++" then "+" else "-") v (.int 1))
      let nv ← liftRes (coerceTo ty nv)
      writeCell loc nv
      pure nv
    | .postIncDec op t deferred =>
      let (ty, loc, w) ← lvalue t
      let v ← readCell loc w
      if !isNumeric v then throwUB s!"{op} on {v.typeName}"
      if deferred then
        modify fun st => { st with pending := st.pending ++ [(ty, loc, w, op)] }
      else
        let nv ← liftRes (binop (if op == "++" then "+" else "-") v (.int 1))
        let nv ← liftRes (coerceTo ty nv)
        writeCell loc nv
      pure v
    | .deferScope inner =>
      let saved := (← get).pending
      modify fun st => { st with pending := [] }
      let v ← eval inner
      for (ty, loc, w, op) in (← get).pending do
        let cur ← readCell loc w
        let nv ← liftRes (binop (if op == "++" then "+" else "-") cur (.int 1))
        writeCell loc (← liftRes (coerceTo ty nv))
      modify fun st => { st with pending := saved }
      pure v
    | .binary op l r =>
      if op == "<<" && isCoutChain l then
        -- cout << r : print r; the value is that of r (Proj3 p.2)
        match l with
        | .var _ => pure ()
        | _ => discard (eval l)
        let v ← eval r
        match v.coutText with
        | .ok s => emit s
        | .error m => throwUB m
        pure v
      else if op == ">>" && isCinChain l then
        throwUB "cin is not part of the specified behaviour (Proj3 p.2: no cin in the test data)"
      else
        let a ← eval l
        let b ← eval r
        liftRes (binop op a b)
    | .assign op t rhs =>
      let (ty, loc, w) ← lvalue t
      let v ← eval rhs
      let nv ← if op == "=" then liftRes (coerceTo ty v)
        else do
          let old ← readCell loc w
          let c ← liftRes (binop (Str.take op (op.length - 1)) old v)
          liftRes (coerceTo ty c)
      writeCell loc nv
      pure nv
    | .cond c a b => if ← evalBool c then eval a else eval b
    | .comma es =>
      let mut v := Value.void
      for x in es do
        v ← eval x
      pure v

  /-- Function call: system-supported functions (Proj2 p.1) or user functions (Proj4). -/
  partial def callFunction (name : String) (args : List Expr) : E Value := do
    match name, args with
    | "Done", [] => throw .exit
    | "ListAllVariables", [] =>
      emit (String.join ((sortedGlobalNames (← get)).map (· ++ "\n"))); pure .void
    | "ListAllFunctions", [] =>
      emit (String.join ((sortedFuncNames (← get)).map (· ++ "()\n"))); pure .void
    | "ListVariable", [a] =>
      match ← eval a with
      | .str s => listVariable s; pure .void
      | _ => throwUB "ListVariable needs a string"
    | "ListFunction", [a] =>
      match ← eval a with
      | .str s => listFunction s; pure .void
      | _ => throwUB "ListFunction needs a string"
    | _, _ =>
      if systemFunctions.contains name then throwUB s!"bad call of system function {name}"
      let st ← get
      match st.funcs.find? (·.1 == name) with
      | none => throwUB s!"unknown function {name}"
      | some (_, f) =>
        if f.params.length != args.length then throwUB s!"wrong number of arguments for {name}"
        -- bind parameters (arguments evaluated left to right in the caller's scopes)
        let mut frame : List (String × VarInfo) := []
        for (p, a) in f.params.zip args do
          if p.size.isSome then
            match a with
            | .var id =>
              let i ← lookupVar id.text
              if i.size.isNone then throwUB s!"array parameter {p.name} needs an array"
              frame := (p.name, { i with ty := p.ty, sizeTok := p.size }) :: frame
            | _ => throwUB s!"array parameter {p.name} needs an array name"
          else if p.byRef then
            let (_, loc, _) ← lvalue a
            frame := (p.name, { ty := p.ty, loc, size := none, sizeTok := none }) :: frame
          else
            let v ← eval a
            match v with
            | .void => throwUB "void value passed as argument"
            | _ => pure ()
            let loc ← alloc 1
            writeCell loc v
            -- the parameter takes the type of the argument value (judge behaviour; Proj4 p.1 (a):
            -- argument types are never checked, the documents do not say whether they are converted)
            let vty : BaseType := match v with
              | .int _ => .int | .flt _ => .float | .chr _ => .char | .bool _ => .bool | _ => .string
            frame := (p.name, { ty := vty, loc, size := none, sizeTok := none }) :: frame
        let saved := (← get).scopes
        let d := (← get).depth
        if d ≥ maxDepth then throwUB "call depth limit exceeded (possible non-termination)"
        modify fun st => { st with scopes := [[], frame], depth := d + 1 }
        let r ← tryCatch (do for s in f.body do exec s
                             pure Value.void)
          (fun sig => match sig with
            | .ret v => pure v
            | other => throw other)
        modify fun st => { st with scopes := saved, depth := d }
        pure r

  /-- Statement execution. -/
  partial def exec (s : Stmt) : E Unit := do
    tick
    match s with
    | .null => pure ()
    | .expr e => discard (eval e)
    | .ret none => throw (.ret .void)
    | .ret (some e) => throw (.ret (← eval e))
    | .block items =>
      modify fun st => { st with scopes := [] :: st.scopes }
      for x in items do exec x
      modify fun st => { st with scopes := st.scopes.drop 1 }
    | .decl d =>
      for x in d.decls do
        let i ← allocDeclarator d.ty x
        declareIn x.name i
    | .ifS c t e =>
      if ← evalBool c then exec t
      else match e with
        | some s' => exec s'
        | none => pure ()
    | .whileS c b =>
      let rec loop : E Unit := do
        tick
        if ← evalBool c then
          exec b
          loop
      loop
    | .doS b c =>
      let rec loopDo : E Unit := do
        tick
        exec b
        if ← evalBool c then loopDo
      loopDo
end

/-- Enter a global variable definition; returns the response lines (Proj2 p.2, p.8). -/
def defineGlobals (d : Decl) : E (List String) := do
  let mut msgs : List String := []
  for x in d.decls do
    let isNew := (← get).globals.any (·.1 == x.name)
    let i ← allocDeclarator d.ty x
    modify fun st => { st with globals := (x.name, i) :: st.globals.filter (·.1 != x.name) }
    msgs := msgs ++ [msgVarDefined x.name isNew]
  pure msgs

def defineFunction (f : FuncDef) : E String := do
  let isNew := (← get).funcs.any (·.1 == f.name)
  modify fun st => { st with funcs := (f.name, f) :: st.funcs.filter (·.1 != f.name) }
  pure (msgFuncDefined f.name isNew)

end OurC.Lang
