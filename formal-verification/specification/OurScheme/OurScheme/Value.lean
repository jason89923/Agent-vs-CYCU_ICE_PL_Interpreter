import OurScheme.Number

/-!
# S-expressions and run-time values

OurSchemeProj1.md p.4-6: an S-expression is an atom (INT, FLOAT, STRING, SYMBOL, NIL, T) or a
dotted pair; a list `(S1 ... Sn)` is short for `(S1 . (S2 . ( ... (Sn . nil))))`.
`nil`, `#f` and `()` are the same object; `t` and `#t` are the same object.

HowToWriteOurScheme.md p.7 ("value and binding"): the binding of a symbol is either an
S-expression or an *internal function*; functions are first-class values
(`#<procedure car>` "is no different from 3, 5, "Hi" ...").

OurSchemeProj4.md p.1: ERROR objects are a further data type; they contain a string and
behave like strings.

Object identity (needed by `eqv?`, OurSchemeIntro.md p.6 / Proj2 p.20: "eqv? returns #t ...
when the two being compared objects occupy the same memory space") is modelled by a unique
`id` on every allocated object: cons cells, strings, error objects and user functions.  Each
evaluation of `cons`, `list`, `string-append`, reading an S-expression, ... allocates fresh
ids; quoting returns the very object that was read (same ids every time).

User-defined functions carry no captured environment.  This is the observable behaviour of
the reference implementation: a function body sees only its parameters and the global
environment (see `Eval.lean`).
-/

namespace OurScheme

inductive Value where
  | int (n : Int)                 -- INT (32-bit range)
  | float (f : Float)              -- FLOAT
  | str (id : Nat) (s : String)    -- STRING
  | errObj (id : Nat) (msg : String) -- ERROR object (Proj4 p.1)
  | sym (name : String)            -- SYMBOL
  | nil                            -- nil, #f, ()
  | t                              -- t, #t
  | cons (id : Nat) (car cdr : Value)
  | prim (name : String)           -- primitive (system-defined) function / functional form
  | lambda (id : Nat) (name : String) (params : List String) (body : List Value)
    -- user-defined function; `name` is the `define`d name or "lambda"
  deriving Inhabited

namespace Value

def isNil : Value → Bool
  | .nil => true
  | _ => false

def isTrue (v : Value) : Bool := !v.isNil

def ofBool (b : Bool) : Value := if b then .t else .nil

def isCons : Value → Bool
  | .cons .. => true
  | _ => false

def isFunction : Value → Bool
  | .prim _ | .lambda .. => true
  | _ => false

def isNumber : Value → Bool
  | .int _ | .float _ => true
  | _ => false

/-- STRING or ERROR object ("behaves just like a string-object", Proj4 p.1). -/
def stringContent? : Value → Option String
  | .str _ s | .errObj _ s => some s
  | _ => none

/-- Proper list → its elements; `none` for a dotted (non-list) structure or an atom
other than nil. -/
def toList? : Value → Option (List Value)
  | .nil => some []
  | .cons _ a d => (toList? d).map (a :: ·)
  | _ => none

def isProperList (v : Value) : Bool := (toList? v).isSome

def isSymbol (name : String) : Value → Bool
  | .sym n => n == name
  | _ => false

end Value

end OurScheme
