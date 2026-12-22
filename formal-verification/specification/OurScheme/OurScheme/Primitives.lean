import OurScheme.Errors

/-!
# Primitives: names, arities, argument types and pure semantics

Source: OurSchemeProj2.md p.3-6 (list of primitives with their number of arguments),
OurSchemeProj3.md p.1-2 (reserved words / functional forms), p.15-16 (`verbose`, `verbose?`),
OurSchemeProj4.md p.1-7 (`create-error-object`, `error-object?`, `read`, `write`,
`display-string`, `newline`, `symbol->string`, `number->string`, `eval`, `set!`),
HowToWriteOurScheme.md p.8 ("4. Expected argument type").

Functions that appear only in the old OurSchemeIntro.md (e.g. `set-car!`, `write-line`,
`read-line`, `load`) are not part of Projects 1-4 and are therefore unbound symbols.
-/

namespace OurScheme

/-- The ten reserved words / functional forms (Proj3 p.1-2).  Their operands are not
evaluated in the usual way. -/
def specialForms : List String :=
  ["quote", "and", "or", "begin", "if", "cond", "define", "lambda", "set!", "let"]

/-- Argument types (HowTo p.8 "Expected argument type"). -/
inductive ArgType where
  | any
  | pair         -- car, cdr: a cons-cell
  | number       -- + - * / > >= < <= =
  | string       -- string-append string>? string<? string=? create-error-object
                 -- display-string (a STRING or an ERROR object, Proj4 p.4)
  | symbol       -- symbol->string
  deriving BEq

structure PrimInfo where
  name : String
  minArgs : Nat
  maxArgs : Option Nat   -- `none` = unbounded
  argType : ArgType := .any

/-- Every system primitive (built-in binding).  For the forms whose syntax is checked by a
format rule (`define`, `set!`, `lambda`, `let`, `cond`) the arity fields are unused. -/
def primitiveTable : List PrimInfo := [
  -- Proj2 p.3-6
  ⟨"cons", 2, some 2, .any⟩, ⟨"list", 0, none, .any⟩,
  ⟨"quote", 1, some 1, .any⟩, ⟨"define", 2, some 2, .any⟩,
  ⟨"car", 1, some 1, .pair⟩, ⟨"cdr", 1, some 1, .pair⟩,
  ⟨"atom?", 1, some 1, .any⟩, ⟨"pair?", 1, some 1, .any⟩, ⟨"list?", 1, some 1, .any⟩,
  ⟨"null?", 1, some 1, .any⟩, ⟨"integer?", 1, some 1, .any⟩, ⟨"real?", 1, some 1, .any⟩,
  ⟨"number?", 1, some 1, .any⟩, ⟨"string?", 1, some 1, .any⟩,
  ⟨"boolean?", 1, some 1, .any⟩, ⟨"symbol?", 1, some 1, .any⟩,
  ⟨"+", 2, none, .number⟩, ⟨"-", 2, none, .number⟩, ⟨"*", 2, none, .number⟩,
  ⟨"/", 2, none, .number⟩,
  ⟨"not", 1, some 1, .any⟩, ⟨"and", 2, none, .any⟩, ⟨"or", 2, none, .any⟩,
  ⟨">", 2, none, .number⟩, ⟨">=", 2, none, .number⟩, ⟨"<", 2, none, .number⟩,
  ⟨"<=", 2, none, .number⟩, ⟨"=", 2, none, .number⟩,
  ⟨"string-append", 2, none, .string⟩, ⟨"string>?", 2, none, .string⟩,
  ⟨"string<?", 2, none, .string⟩, ⟨"string=?", 2, none, .string⟩,
  ⟨"eqv?", 2, some 2, .any⟩, ⟨"equal?", 2, some 2, .any⟩,
  ⟨"begin", 1, none, .any⟩,
  ⟨"if", 2, some 3, .any⟩, ⟨"cond", 1, none, .any⟩,
  ⟨"clean-environment", 0, some 0, .any⟩,
  -- Proj2 p.30 "(exit 0) → ERROR (incorrect number of arguments) : exit"
  ⟨"exit", 0, some 0, .any⟩,
  -- Proj3
  ⟨"lambda", 2, none, .any⟩, ⟨"let", 2, none, .any⟩,
  ⟨"verbose", 1, some 1, .any⟩, ⟨"verbose?", 0, some 0, .any⟩,
  -- Proj4
  ⟨"create-error-object", 1, some 1, .string⟩, ⟨"error-object?", 1, some 1, .any⟩,
  ⟨"read", 0, some 0, .any⟩, ⟨"write", 1, some 1, .any⟩,
  ⟨"display-string", 1, some 1, .string⟩, ⟨"newline", 0, some 0, .any⟩,
  ⟨"symbol->string", 1, some 1, .symbol⟩, ⟨"number->string", 1, some 1, .number⟩,
  ⟨"eval", 1, some 1, .any⟩, ⟨"set!", 2, some 2, .any⟩
]

def primInfo? (name : String) : Option PrimInfo := primitiveTable.find? (·.name == name)

/-- "primitive symbol" = a pre-defined symbol (HowTo p.7-8); these cannot be (re)defined,
`set!`, or used as `let` / `lambda` variables. -/
def isPrimitiveName (name : String) : Bool := (primInfo? name).isSome

def arityOk (p : PrimInfo) (n : Nat) : Bool :=
  decide (p.minArgs ≤ n) && match p.maxArgs with
    | some m => decide (n ≤ m)
    | none => true

def ArgType.accepts : ArgType → Value → Bool
  | .any, _ => true
  | .pair, v => v.isCons
  | .number, v => v.isNumber
  | .string, v => (v.stringContent?).isSome
  | .symbol, .sym _ => true
  | .symbol, _ => false

/-! ## Arithmetic (Proj2 p.16-18)

INT op INT gives INT (32-bit, `/` is integer division: Proj2 p.17 "(/ 5 2) ; integer
division → 2"); as soon as a FLOAT is involved the result is a FLOAT (Proj2 p.17
"(/ 5 2.0) → 2.500").  Operations fold from left to right. -/

def toFloat : Value → Float
  | .int n => Num.intToFloat n
  | .float f => f
  | _ => 0

def arith2 (op : String) (a b : Value) : Value :=
  match a, b with
  | .int x, .int y =>
    if op == "+" then .int (Num.wrap32 (x + y))
    else if op == "-" then .int (Num.wrap32 (x - y))
    else if op == "*" then .int (Num.wrap32 (x * y))
    else .int (Num.div32 x y)
  | _, _ =>
    let x := toFloat a
    let y := toFloat b
    if op == "+" then .float (x + y)
    else if op == "-" then .float (x - y)
    else if op == "*" then .float (x * y)
    else .float (x / y)

def arith (op : String) : List Value → Value
  | [] => .int 0
  | a :: rest => rest.foldl (arith2 op) a

/-- Is a (number) value zero?  Checked for every divisor of `/`
(Proj2 p.18 "always test for 'division by 0' before performing division"). -/
def isZero : Value → Bool
  | .int n => n == 0
  | .float f => f == 0
  | _ => false

/-- Numeric comparison of two numbers (INT/INT exactly, otherwise as doubles). -/
def numCompare (op : String) (a b : Value) : Bool :=
  match a, b with
  | .int x, .int y =>
    if op == ">" then decide (x > y) else if op == ">=" then decide (x ≥ y)
    else if op == "<" then decide (x < y) else if op == "<=" then decide (x ≤ y)
    else x == y
  | _, _ =>
    let x := toFloat a
    let y := toFloat b
    if op == ">" then decide (x > y) else if op == ">=" then decide (x ≥ y)
    else if op == "<" then decide (x < y) else if op == "<=" then decide (x ≤ y)
    else x == y

def strCompare (op : String) (a b : String) : Bool :=
  if op == "string>?" then decide (a > b)
  else if op == "string<?" then decide (a < b)
  else a == b

/-- `(op a1 a2 ... an)` holds iff it holds for every adjacent pair (Proj2 p.19:
`(string>? "az" "aw" "atuv")` → #t, `(string>? "az" "aw" "ax")` → nil). -/
def chain (rel : Value → Value → Bool) : List Value → Bool
  | a :: b :: rest => rel a b && chain rel (b :: rest)
  | _ => true

/-! ## Equivalence (OurSchemeIntro.md p.6-7, Proj2 p.20-21)

`eqv?` : #t for the same atom (numbers by numeric value – the reference implementation
answers #t for `(eqv? 1 1.0)` – symbols by name, nil, #t) and for objects that "occupy the
same memory space" (cons cells, strings, error objects, functions).
`equal?` : structural equality ("the usual notion of equality comparison").
(The reference implementation crashes when a symbol is compared with nil, #t or a function:
deviation D4; the documents leave no doubt that the answer is nil.) -/

def numEq (a b : Value) : Bool := numCompare "=" a b

def eqv : Value → Value → Bool
  | .int x, .int y => x == y
  | a@(.int _), b@(.float _) | a@(.float _), b@(.int _) | a@(.float _), b@(.float _) => numEq a b
  | .sym x, .sym y => x == y
  | .nil, .nil | .t, .t => true
  | .str i _, .str j _ | .errObj i _, .errObj j _ | .cons i _ _, .cons j _ _ => i == j
  | .lambda i .., .lambda j .. => i == j
  | .prim x, .prim y => x == y
  | _, _ => false

def equal : Value → Value → Bool
  | .cons _ a1 d1, .cons _ a2 d2 => equal a1 a2 && equal d1 d2
  | a, b =>
    match a.stringContent?, b.stringContent? with
    | some x, some y => x == y
    | _, _ => eqv a b

end OurScheme
