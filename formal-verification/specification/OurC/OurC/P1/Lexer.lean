import OurC.Basic.Num
import OurC.Basic.Source

/-!
# Project 1 — lexical syntax

Source: OurC-Proj1-2016-07-16.md, p.1 and p.9–11.

* `IDENT` "starts with a letter and is followed by digits or letters or underlines" (p.1).
  Hence `_` cannot start a token at all in Project 1 (it is an unrecognized character).
* `NUM` "is either an integer or a float number (e.g., 35, 7, 43.8, 43., .35, 1.0 and 07)" (p.1);
  `3.4.5` scans as `3.4` followed by `.5` (p.10 item 3).
* Operators: `:=`, `+`, `-`, `*`, `/`, `(`, `)`, `;`, and the boolean operators
  `=`, `<>`, `>`, `<`, `>=`, `<=` (p.1).  Longest match is used (`<>`, `>=`, `<=`, `:=`).
* Line comments start with `//` and end at the line end (p.1).  White space separates tokens.
* Any other first character is a lexical error "Unrecognized token with first char" (p.3); in
  particular a `:` not followed by `=` (p.3–4 example `a:bc`).
-/
namespace OurC.P1

inductive Tok where
  | ident (s : String)
  | num (s : String)
  | sym (s : String)
  | eof
  deriving BEq, Repr, Inhabited

structure Token where
  tok : Tok
  text : String
  line : Nat
  startPos : Nat
  endPos : Nat
  deriving Inhabited

inductive LexResult where
  | ok (t : Token) (nextLine : Nat)
  /-- unrecognized character `c` at position `pos` (line `line`) -/
  | bad (c : Char) (line pos : Nat)

/-- Skip white space and `//` comments; returns the new position and line.  Total (fuel = text size). -/
def skipBlank (src : Src) (pos line : Nat) : Nat × Nat :=
  let rec go (p l : Nat) (fuel : Nat) : Nat × Nat :=
    match fuel with
    | 0 => (p, l)
    | f + 1 =>
      match src.get? p with
      | some '\n' => go (p + 1) (l + 1) f
      | some c =>
        if c == ' ' || c == '\t' then go (p + 1) l f
        else if c == '/' && src.get? (p + 1) == some '/' then go (src.nextLineStart p) (l + 1) f
        else (p, l)
      | none => (p, l)
  go pos line (src.size + 1)

/-- Longest run of characters satisfying `pred` starting at `p`. -/
def spanWhile (src : Src) (p : Nat) (pred : Char → Bool) : Nat :=
  let rec go (i : Nat) (fuel : Nat) : Nat :=
    match fuel with
    | 0 => i
    | f + 1 => match src.get? i with
      | some c => if pred c then go (i + 1) f else i
      | none => i
  go p (src.size + 1)

def slice (src : Src) (a b : Nat) : String :=
  Str.ofList (src.chars.extract a b).toList

/-- Scan one token starting at `pos` (after blanks). -/
def scan (src : Src) (pos line : Nat) : LexResult :=
  let (p, l) := skipBlank src pos line
  let mk (tok : Tok) (e : Nat) : LexResult := .ok { tok, text := slice src p e, line := l, startPos := p, endPos := e } l
  match src.get? p with
  | none => .ok { tok := .eof, text := "", line := l, startPos := p, endPos := p } l
  | some c =>
    if c.isAlpha then
      let e := spanWhile src (p + 1) isIdChar
      mk (.ident (slice src p e)) e
    else if c.isDigit then
      let e1 := spanWhile src p Char.isDigit
      let e := if src.get? e1 == some '.' then spanWhile src (e1 + 1) Char.isDigit else e1
      mk (.num (slice src p e)) e
    else if c == '.' then
      match src.get? (p + 1) with
      | some d => if d.isDigit then
                    let e := spanWhile src (p + 1) Char.isDigit
                    mk (.num (slice src p e)) e
                  else .bad c l p
      | none => .bad c l p
    else
      let two := slice src p (p + 2)
      if two == ":=" || two == "<>" || two == ">=" || two == "<=" then mk (.sym two) (p + 2)
      else if "+-*/()=<>;".toList.contains c then mk (.sym (toString c)) (p + 1)
      else .bad c l p

end OurC.P1
