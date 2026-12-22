import OurC.Lang.AST
import OurC.Basic.Num

/-!
# Projects 3–4 — values, types, coercions and operators

Source: OurC-Proj234-Overview p.1 ("five primitive data types (int, float, char, bool, and
string), one-dimensional array"), OurC-Proj3 p.1 (operators; type compatibility; coercion),
OurC-Proj3 p.2 (`cout`), Grammar p.2 (operator set).

Type compatibility (Proj3 p.1):
1. string is compatible with any primitive type with regard to `+` (result string);
2. bool is not compatible with any other type (except string), neither is char;
3. int is only compatible with float and string (and int);
4. float is only compatible with int and string (and float);
`%`, `<<`, `>>` need integers on both sides and the right side of `<<`/`>>` is a non-zero integer.

"沒有「型別錯誤」的 error message ... test data 中所有的數據都是 guaranteed to be compatible"
(Proj3 p.1): an incompatible operation is therefore *outside the specification*.  The spec makes
this explicit: such an evaluation yields `UB msg` (undefined behaviour), and the executable stops
with exit code 3 (see `TopLevel.lean`).  The same holds for other situations the documents
exclude from the test data (division by zero, index out of range, reading an uninitialized
variable, `cin` input, ...).
-/
namespace OurC.Lang
open OurC.Num

inductive Value where
  | int (i : Int)
  | flt (f : Float)
  | chr (c : Char)
  | bool (b : Bool)
  | str (s : String)
  /-- result of a call to a `void` function / a function that returned no value -/
  | void
  deriving Inhabited

def Value.typeName : Value → String
  | .int _ => "int" | .flt _ => "float" | .chr _ => "char" | .bool _ => "bool"
  | .str _ => "string" | .void => "void"

/-- Result of an operation: a value or undefined behaviour. -/
abbrev Res := Except String Value

def ub (msg : String) : Except String α := .error msg

/-- Text of a value inside a string concatenation (`string + x`, Proj3 p.1 rule 1).
    Floats use Java's `Double.toString` (the documents do not fix the format; teacher behaviour). -/
def Value.concatText : Value → Except String String
  | .int i => pure (toString i)
  | .flt f => pure (javaDoubleToString f)
  | .chr c => pure (toString c)
  | .bool b => pure (if b then "true" else "false")
  | .str s => pure s
  | .void => ub "void value used"

/-- Interpret the `\n` escape of OurC string constants when printing ("This is a fine day.\n",
    Proj2 p.2; Proj234-Overview p.1 `cout << x << "\n"` prints a line-enter).  No other escape
    sequence appears in the documents; other backslashes are printed as they are. -/
def unescapeNewlines (s : String) : String :=
  -- tail-recursive (strings may be long)
  let rec go : List Char → String → String
    | '\\' :: 'n' :: rest, acc => go rest (acc.push '\n')
    | c :: rest, acc => go rest (acc.push c)
    | [], acc => acc
  go s.toList ""

/-- What `cout << v` prints (Proj3 p.3 item 2: booleans print `true`/`false`).
    Floats print as `%1.3f` (the Proj1 rule, p.11 item 5) followed by a line break — the documents
    give no Project-3 float output format; the line break is the judge's/teacher's behaviour. -/
def Value.coutText : Value → Except String String
  | .int i => pure (toString i)
  | .flt f => pure (fmtFixed3 f ++ "\n")
  | .chr c => pure (toString c)
  | .bool b => pure (if b then "true" else "false")
  | .str s => pure (unescapeNewlines s)
  | .void => ub "cout of a void value"

/-- Value of a constant token. -/
def constValue (t : Token) : Res :=
  match t.kind with
  | .intConst =>
    let n := natOfLiteral t.text
    if n ≤ 2147483647 then pure (.int n) else ub s!"integer constant {t.text} out of range"
  | .floatConst => pure (.flt (floatOfLiteral t.text))
  | .charConst => match t.text.toList with
    | [_, c, _] => pure (.chr c)
    | _ => ub "bad char constant"
  | .stringConst => pure (.str (Str.ofList ((t.text.toList.drop 1).dropLast)))
  | .boolConst => pure (.bool (t.text == "true"))
  | _ => ub "not a constant"

/-- Coercion of a value stored into a variable of declared type `ty` (assignment, Proj3 p.1
    "你的程式要負責作 coercion (when needed)").  int ← float truncates toward zero (C). -/
def coerceTo (ty : BaseType) (v : Value) : Res :=
  match ty, v with
  | .int, .int i => pure (.int i)
  | .int, .flt f => match truncToInt f with
    | some i => if fitsInt32 i then pure (.int i) else ub "float to int overflow"
    | none => ub "float to int of inf/nan"
  | .float, .int i => pure (.flt (intToFloat i))
  | .float, .flt f => pure (.flt f)
  | .char, .chr c => pure (.chr c)
  | .bool, .bool b => pure (.bool b)
  | .string, .str s => pure (.str s)
  | .string, .chr c => pure (.str (toString c))
  | _, _ => ub s!"cannot store a {v.typeName} value into a {ty.name} variable"

def asFloat : Value → Option Float
  | .int i => some (intToFloat i)
  | .flt f => some f
  | _ => none

def isNumeric : Value → Bool
  | .int _ | .flt _ => true
  | _ => false

/-- 32-bit two's complement bit pattern → signed value. -/
def toBits32 (i : Int) : Nat := (i % 4294967296).toNat
def ofBits32 (n : Nat) : Int := wrap32 n

/-- Arithmetic shift right (Java `>>`). -/
def sar (x : Int) (n : Nat) : Int :=
  if x ≥ 0 then (x.toNat / 2 ^ n : Nat) else -(((-x).toNat + 2 ^ n - 1) / 2 ^ n : Nat)

/-- Binary operators other than assignment, `,`, `&&`/`||` handled here on evaluated operands. -/
def binop (op : String) (a b : Value) : Res :=
  match op with
  | "+" =>
    match a, b with
    | .str _, _ | _, .str _ => do
      let x ← a.concatText
      let y ← b.concatText
      -- resource limit of the executable oracle (not an OurC rule)
      if x.length + y.length > 1000000 then ub "string longer than 10^6 characters (resource limit)"
      else pure (.str (x ++ y))
    | .int x, .int y => pure (.int (wrap32 (x + y)))
    | _, _ => match asFloat a, asFloat b with
      | some x, some y => pure (.flt (x + y))
      | _, _ => ub s!"incompatible operands of + ({a.typeName}, {b.typeName})"
  | "-" | "*" =>
    match a, b with
    | .int x, .int y => pure (.int (wrap32 (if op == "-" then x - y else x * y)))
    | _, _ => match asFloat a, asFloat b with
      | some x, some y => pure (.flt (if op == "-" then x - y else x * y))
      | _, _ => ub s!"incompatible operands of {op}"
  | "/" =>
    match a, b with
    | .int x, .int y => if y == 0 then ub "division by zero" else pure (.int (wrap32 (tdiv x y)))
    | _, _ => match asFloat a, asFloat b with
      | some x, some y => if y == 0.0 then ub "division by zero" else pure (.flt (x / y))
      | _, _ => ub "incompatible operands of /"
  | "%" =>
    match a, b with
    | .int x, .int y => if y == 0 then ub "remainder by zero" else pure (.int (tmod x y))
    | _, _ => ub "% needs integers"
  | "<<" | ">>" =>
    match a, b with
    | .int x, .int y =>
      if y ≤ 0 || y ≥ 32 then ub "shift count must be a non-zero integer below 32"
      else if op == "<<" then pure (.int (wrap32 (x * 2 ^ y.toNat)))
      else pure (.int (sar x y.toNat))
    | _, _ => ub "<< / >> need integers"
  | "&" | "|" | "^" =>
    match a, b with
    | .int x, .int y =>
      let p := toBits32 x
      let q := toBits32 y
      pure (.int (ofBits32 (if op == "&" then p &&& q else if op == "|" then p ||| q else p ^^^ q)))
    | _, _ => ub "bitwise operators need integers"
  | "<" | ">" | "<=" | ">=" | "==" | "!=" =>
    -- Comparisons are exact in Projects 3–4 (the 0.0001 tolerance is a Project-1 rule).
    match a, b with
    | .int x, .int y =>
      pure (.bool (match op with
        | "<" => x < y | ">" => x > y | "<=" => x ≤ y | ">=" => x ≥ y | "==" => x == y | _ => x != y))
    | _, _ => match asFloat a, asFloat b with
      | some x, some y =>
        pure (.bool (match op with
          | "<" => x < y | ">" => x > y | "<=" => x ≤ y | ">=" => x ≥ y | "==" => x == y | _ => x != y))
      | _, _ => ub s!"comparison {op} of {a.typeName} and {b.typeName}"
  | "&&" | "||" =>
    match a, b with
    | .bool x, .bool y => pure (.bool (if op == "&&" then x && y else x || y))
    | _, _ => ub s!"{op} needs booleans"
  | _ => ub s!"unknown operator {op}"

/-- Unary sign operators (Grammar p.4 `sign : '+' | '-' | '!'`). -/
def unop (op : String) (v : Value) : Res :=
  match op, v with
  | "-", .int i => pure (.int (wrap32 (-i)))
  | "-", .flt f => pure (.flt (-f))
  | "+", .int i => pure (.int i)
  | "+", .flt f => pure (.flt f)
  | "!", .bool b => pure (.bool (!b))
  | _, _ => ub s!"unary {op} on {v.typeName}"

end OurC.Lang
