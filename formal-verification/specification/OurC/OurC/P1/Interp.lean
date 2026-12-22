import OurC.P1.Lexer

/-!
# Project 1 — grammar, checks, evaluation and the top-level loop

Source: OurC-Proj1-2016-07-16.md.

Grammar (p.1, the recursive-descent "translation"):
```
<Command> ::= IDENT ( ':=' <ArithExp> | <IDlessArithExpOrBexp> ) ';'
            | <NOT_IDStartArithExpOrBexp> ';'
            | QUIT
<IDlessArithExpOrBexp> ::= { '+' <Term> | '-' <Term> | '*' <Factor> | '/' <Factor> }
                           [ <BooleanOperator> <ArithExp> ]
<BooleanOperator> ::= '=' | '<>' | '>' | '<' | '>=' | '<='
<NOT_ID_StartArithExpOrBexp> ::= <NOT_ID_StartArithExp> [ <BooleanOperator> <ArithExp> ]
<NOT_ID_StartArithExp> ::= <NOT_ID_StartTerm> { '+' <Term> | '-' <Term> }
<NOT_ID_StartTerm> ::= <NOT_ID_StartFactor> { '*' <Factor> | '/' <Factor> }
<NOT_ID_StartFactor> ::= [ SIGN ] NUM | '(' <ArithExp> ')'
<ArithExp> ::= <Term> { '+' <Term> | '-' <Term> }
<Term>     ::= <Factor> { '*' <Factor> | '/' <Factor> }
<Factor>   ::= IDENT | [ SIGN ] NUM | '(' <ArithExp> ')'
```
QUIT is the word `quit` as the *first* token of a command (p.9, p.10 item 1); elsewhere it is an
(always undefined) identifier.

Error priority and detection order (p.3, p.9–10): the first error met during recursive-descent
parsing wins; lexical ("Unrecognized token with first char") before syntactic ("Unexpected token")
before semantic ("Undefined identifier").  An identifier that is *not* the first token is checked as
soon as it is accepted as a `<Factor>`; the first-token identifier is checked when the following
token is seen to be grammatical (p.9 Case 2(a), p.10 example `a + b c ;`).  Any other error (e.g.
division by zero) prints `Error` (p.3).

After an error the rest of the line holding the offending token is discarded (p.2, p.10 item 4).

Evaluation (p.4, p.11): `int op int` is `int` (32-bit, `/` truncates); any `float` operand makes the
result `float` (p.11 item 6).  Floats print with `%1.3f` (p.11 item 5).  Comparisons use the
tolerance 0.0001 (p.4).  Variables may change type (p.11 item 7).

Recursion: the parser functions are `partial` (mutually recursive through `( <ArithExp> )`; every
call consumes at least one token, so they terminate on finite input).
-/
namespace OurC.P1
open OurC.Num

inductive Val where
  | int (i : Int)
  | flt (f : Float)
  | bool (b : Bool)
  deriving Inhabited

def Val.show : Val → String
  | .int i => toString i
  | .flt f => fmtFixed3 f
  | .bool b => if b then "true" else "false"

def Val.toFloat : Val → Float
  | .int i => intToFloat i
  | .flt f => f
  | .bool _ => 0.0

/-- Error messages of Project 1 (p.3). -/
def msgUnrecognized (c : Char) : String := s!"Unrecognized token with first char : '{c}'"
def msgUnexpected (t : String) : String := s!"Unexpected token : '{t}'"
def msgUndefined (x : String) : String := s!"Undefined identifier : '{x}'"
def msgError : String := "Error"

inductive Err where
  /-- report `msg`, then resume reading at position `resume` (start of the next line) -/
  | report (msg : String) (resume : Nat)
  /-- input exhausted inside a command: the session ends (p.10 item 2: EOF only after `quit`) -/
  | eof

structure St where
  pos : Nat
  line : Nat
  peeked : Option Token := none
  vars : List (String × Val)
  /-- a non-lexical, non-syntactic, non-"undefined" error (division by zero) occurred -/
  divZero : Bool := false

abbrev M := ReaderT Src (StateT St (Except Err))

def peek : M Token := do
  let st ← get
  match st.peeked with
  | some t => pure t
  | none =>
    let src ← read
    match scan src st.pos st.line with
    | .bad c _ p => throw (.report (msgUnrecognized c) (src.nextLineStart p))
    | .ok t _ =>
      set { st with peeked := some t }
      pure t

def advance : M Token := do
  let t ← peek
  modify fun st => { st with peeked := none, pos := t.endPos, line := t.line }
  pure t

def unexpected (t : Token) : M α := do
  if t.tok == .eof then throw .eof
  let src ← read
  throw (.report (msgUnexpected t.text) (src.nextLineStart t.startPos))

def isSym (t : Token) (s : String) : Bool := t.tok == .sym s

def expectSym (s : String) : M Token := do
  let t ← peek
  if isSym t s then advance else unexpected t

def lookupVar (x : String) : M (Option Val) := do
  return ((← get).vars.find? (·.1 == x)).map (·.2)

/-- Arithmetic on two values (p.11 item 6).  Division by zero sets the `Error` flag. -/
def arith (op : String) (a b : Val) : M Val := do
  match a, b with
  | .int x, .int y =>
    if op == "+" then return .int (wrap32 (x + y))
    else if op == "-" then return .int (wrap32 (x - y))
    else if op == "*" then return .int (wrap32 (x * y))
    else if y == 0 then modify (fun st => { st with divZero := true }); return .int 0
    else return .int (wrap32 (tdiv x y))
  | _, _ =>
    let x := a.toFloat
    let y := b.toFloat
    if op == "+" then return .flt (x + y)
    else if op == "-" then return .flt (x - y)
    else if op == "*" then return .flt (x * y)
    else if y == 0.0 then modify (fun st => { st with divZero := true }); return .flt 0.0
    else return .flt (x / y)

/-- Comparison with the 0.0001 tolerance of p.4.  `=`/`<>`/`>`/`<` use the tolerance;
    `>=`/`<=` compare exactly (the documents only exemplify `=` and `>`; teacher behaviour). -/
def compare (op : String) (a b : Val) : Bool :=
  match a, b with
  | .int x, .int y =>
    if op == "=" then x == y else if op == "<>" then x != y
    else if op == ">" then x > y else if op == "<" then x < y
    else if op == ">=" then x ≥ y else x ≤ y
  | _, _ =>
    let x := a.toFloat
    let y := b.toFloat
    let tol : Float := 0.0001
    if op == "=" then Float.abs (x - y) ≤ tol
    else if op == "<>" then Float.abs (x - y) > tol
    else if op == ">" then x - y > tol
    else if op == "<" then y - x > tol
    else if op == ">=" then x ≥ y else x ≤ y

def boolOps : List String := ["=", "<>", ">", "<", ">=", "<="]

mutual
  /-- `<Factor> ::= IDENT | [ SIGN ] NUM | '(' <ArithExp> ')'` -/
  partial def factor : M Val := do
    let t ← peek
    match t.tok with
    | .ident x =>
      discard advance
      match ← lookupVar x with
      | some v => pure v
      | none => let src ← read; throw (.report (msgUndefined x) (src.nextLineStart t.startPos))
    | .num s => discard advance; pure (numVal s)
    | .sym "+" | .sym "-" =>
      discard advance
      let n ← peek
      match n.tok with
      | .num s =>
        discard advance
        let v := numVal s
        if isSym t "-" then
          match v with
          | .int i => pure (.int (wrap32 (-i)))
          | .flt f => pure (.flt (-f))
          | b => pure b
        else pure v
      | _ => unexpected n
    | .sym "(" =>
      discard advance
      let v ← arithExp
      discard (expectSym ")")
      pure v
    | _ => unexpected t

  /-- `<Term> ::= <Factor> { '*' <Factor> | '/' <Factor> }` -/
  partial def term : M Val := do
    let v ← factor
    termRest v

  partial def termRest (v : Val) : M Val := do
    let t ← peek
    if isSym t "*" || isSym t "/" then
      discard advance
      let w ← factor
      termRest (← arith t.text v w)
    else pure v

  /-- `<ArithExp> ::= <Term> { '+' <Term> | '-' <Term> }` -/
  partial def arithExp : M Val := do
    let v ← term
    arithRest v

  partial def arithRest (v : Val) : M Val := do
    let t ← peek
    if isSym t "+" || isSym t "-" then
      discard advance
      let w ← term
      arithRest (← arith t.text v w)
    else pure v

  /-- `NUM` literal value: integer unless it contains a `.` -/
  partial def numVal (s : String) : Val :=
    if s.toList.contains '.' then .flt (floatOfLiteral s) else .int (wrap32 (natOfLiteral s))
end

/-- `<IDlessArithExpOrBexp>` given the value of the leading identifier. -/
partial def idLessRest (v : Val) : M Val := do
  let t ← peek
  if isSym t "+" || isSym t "-" then
    discard advance; let w ← term; idLessRest (← arith t.text v w)
  else if isSym t "*" || isSym t "/" then
    discard advance; let w ← factor; idLessRest (← arith t.text v w)
  else pure v

/-- `[ <BooleanOperator> <ArithExp> ] ';'` after an arithmetic expression. -/
def boolTail (v : Val) : M Val := do
  let t ← peek
  let r ← if boolOps.any (isSym t ·) then do
      discard advance
      let w ← arithExp
      pure (Val.bool (compare t.text v w))
    else pure v
  discard (expectSym ";")
  pure r

/-- Result of one command. -/
inductive CmdResult where
  | quit
  | value (v : Val) (assignTo : Option String)

/-- `<Command>` -/
def command : M CmdResult := do
  let t ← peek
  match t.tok with
  | .ident "quit" => discard advance; pure .quit
  | .ident x =>
    discard advance
    let t2 ← peek
    if isSym t2 ":=" then
      discard advance
      let v ← arithExp
      discard (expectSym ";")
      pure (.value v (some x))
    else if ["+", "-", "*", "/", ";"].any (isSym t2 ·) || boolOps.any (isSym t2 ·) then
      -- Case 2(a) of p.9: the identifier must have been defined; the error is located at t2.
      match ← lookupVar x with
      | none => let src ← read; throw (.report (msgUndefined x) (src.nextLineStart t2.startPos))
      | some v =>
        let v ← idLessRest v
        pure (.value (← boolTail v) none)
    else unexpected t2   -- Case 2(b) of p.9
  | _ =>
    -- <NOT_ID_StartFactor> ::= [ SIGN ] NUM | '(' <ArithExp> ')'
    if isSym t "+" || isSym t "-" || isSym t "(" || (match t.tok with | .num _ => true | _ => false) then
      let v ← arithExp
      pure (.value (← boolTail v) none)
    else unexpected t

/-- The whole session: `Program starts...`, then `> ` before each command (p.5–8). -/
def run (src : Src) : String := Id.run do
  let mut out := "Program starts...\n"
  let mut st : St := { pos := 0, line := 1, vars := [] }
  -- each iteration consumes at least one character or ends the session
  for _ in [0:src.size + 2] do
    out := out ++ "> "
    match (command.run src).run { st with peeked := none, divZero := false } with
    | .error .eof => return out
    | .error (.report msg resume) =>
      out := out ++ msg ++ "\n"
      st := { st with pos := resume, line := st.line }
    | .ok (.quit, _) => return out ++ "Program exits...\n"
    | .ok (.value v target, st') =>
      if st'.divZero then
        out := out ++ msgError ++ "\n"
        st := { st' with pos := src.nextLineStart st'.pos }
      else
        out := out ++ v.show ++ "\n"
        let vars := match target with
          | some x => (x, v) :: st'.vars.filter (·.1 != x)
          | none => st'.vars
        st := { st' with vars }
  return out

end OurC.P1
