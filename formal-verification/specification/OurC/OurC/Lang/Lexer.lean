import OurC.Basic.Source

/-!
# Projects 2–4 — lexical syntax

Source: Our-C-Grammar-2016-07-15.md p.1–2 ("the lexical part"), OurC-Proj2 p.1 (error order).

* Tokens: `Identifier`, `Constant` (e.g. `35`, `35.67`, `'a'`, `"Hi, there"`, `true`, `false`,
  `.35`, `35.`, `0023`), the reserved words `int float char bool string void if else while do
  return` (all lower case; `String` is an identifier, Proj2 p.4), and the operator/punctuation
  tokens listed on Grammar p.2 (`( ) [ ] { } + - * / % ^ > < >= <= == != & | = ! && || += -= *=
  /= %= ++ -- >> << ; , ? :`).
* "go for the longest match" (Proj2 p.1), hence `a++b` is `a ++ b` (Grammar p.1 note).
* An identifier starts with a letter or `_` and continues with letters, digits and `_`
  (the C convention; the documents give no explicit rule for Projects 2–4 — teacher accepts `_x`).
* A char constant is exactly one character between single quotes; a string constant runs to the
  next double quote on the same line.  No escape processing happens in the scanner (`"\n"` is
  interpreted only when printed, see `Value.lean`).  A quote that does not start such a constant is
  an unrecognized character (documents silent; the teacher reports `'''` for `'ab'`).
* `//` starts a comment up to the end of line ("comments should be skipped", Proj2 p.4);
  there are no `/* */` comments in OurC (`/*` is `/` followed by `*`).
* Lexical error (Proj2 p.1): "如果 the first non-white-space char 並不是任何 token 的 first char,
  那就是 lexical level 的 error" ⇒ `unrecognized token with first char`.
-/
namespace OurC.Lang

inductive TokKind where
  | ident
  | intConst
  | floatConst
  | charConst
  | stringConst
  | boolConst
  /-- reserved word -/
  | kw
  /-- operator or punctuation -/
  | sym
  | eof
  deriving BEq, Repr, Inhabited

structure Token where
  kind : TokKind
  /-- exact source text (used in messages and in pretty printing) -/
  text : String
  /-- absolute line number (1-based, counted from the first program line) -/
  line : Nat
  startPos : Nat
  endPos : Nat
  deriving Inhabited, Repr

def Token.is (t : Token) (k : TokKind) (s : String) : Bool := t.kind == k && t.text == s
def Token.isSym (t : Token) (s : String) : Bool := t.is .sym s
def Token.isKw (t : Token) (s : String) : Bool := t.is .kw s
def Token.isConst (t : Token) : Bool :=
  t.kind == .intConst || t.kind == .floatConst || t.kind == .charConst ||
  t.kind == .stringConst || t.kind == .boolConst

def reservedWords : List String :=
  ["int", "float", "char", "bool", "string", "void", "if", "else", "while", "do", "return"]

def typeWords : List String := ["int", "float", "char", "bool", "string"]

def twoCharSyms : List String :=
  ["&&", "||", ">=", "<=", "==", "!=", "+=", "-=", "*=", "/=", "%=", "++", "--", ">>", "<<"]

def oneCharSyms : List Char := "()[]{}+-*/%^><&|=!;,?:".toList

inductive LexResult where
  | ok (t : Token)
  | bad (c : Char) (line pos : Nat)

/-- Skip white space and `//` comments, counting lines.  Total (fuel = text size). -/
def skipBlank (src : Src) (pos line : Nat) : Nat × Nat :=
  let rec go (p l : Nat) (fuel : Nat) : Nat × Nat :=
    match fuel with
    | 0 => (p, l)
    | f + 1 =>
      match src.get? p with
      | some '\n' => go (p + 1) (l + 1) f
      | some c =>
        if c == ' ' || c == '\t' || c == '\r' || c == '\x0c' || c == '\x0b' then go (p + 1) l f
        else if c == '/' && src.get? (p + 1) == some '/' then
          let q := src.nextLineStart p
          -- a comment on the last line without '\n' ends the text
          if q ≥ src.size && src.get? (q - 1) != some '\n' then (q, l) else go q (l + 1) f
        else (p, l)
      | none => (p, l)
  go pos line (src.size + 1)

def spanWhile (src : Src) (p : Nat) (pred : Char → Bool) : Nat :=
  let rec go (i : Nat) (fuel : Nat) : Nat :=
    match fuel with
    | 0 => i
    | f + 1 => match src.get? i with
      | some c => if pred c then go (i + 1) f else i
      | none => i
  go p (src.size + 1)

def slice (src : Src) (a b : Nat) : String := Str.ofList (src.chars.extract a b).toList

/-- Position of the closing `"` of a string starting at `p`, if it is on the same line. -/
def stringEnd (src : Src) (p : Nat) : Option Nat :=
  let rec go (i : Nat) (fuel : Nat) : Option Nat :=
    match fuel with
    | 0 => none
    | f + 1 => match src.get? i with
      | some '"' => some i
      | some '\n' => none
      | some _ => go (i + 1) f
      | none => none
  go (p + 1) (src.size + 1)

/-- Scan the next token at or after `pos`. -/
def scan (src : Src) (pos line : Nat) : LexResult :=
  let (p, l) := skipBlank src pos line
  let mk (k : TokKind) (e : Nat) : LexResult :=
    .ok { kind := k, text := slice src p e, line := l, startPos := p, endPos := e }
  match src.get? p with
  | none => .ok { kind := .eof, text := "EOF", line := l, startPos := p, endPos := p }
  | some c =>
    if isIdStart c then
      let e := spanWhile src (p + 1) isIdChar
      let w := slice src p e
      if w == "true" || w == "false" then mk .boolConst e
      else if reservedWords.contains w then mk .kw e
      else mk .ident e
    else if c.isDigit then
      let e1 := spanWhile src p Char.isDigit
      if src.get? e1 == some '.' then mk .floatConst (spanWhile src (e1 + 1) Char.isDigit)
      else mk .intConst e1
    else if c == '.' then
      match src.get? (p + 1) with
      | some d => if d.isDigit then mk .floatConst (spanWhile src (p + 1) Char.isDigit) else .bad c l p
      | none => .bad c l p
    else if c == '\'' then
      match src.get? (p + 1), src.get? (p + 2) with
      | some ch, some '\'' => if ch != '\n' then mk .charConst (p + 3) else .bad c l p
      | _, _ => .bad c l p
    else if c == '"' then
      match stringEnd src p with
      | some e => mk .stringConst (e + 1)
      | none => .bad c l p
    else
      let two := slice src p (p + 2)
      if twoCharSyms.contains two then mk .sym (p + 2)
      else if oneCharSyms.contains c then mk .sym (p + 1)
      else .bad c l p

end OurC.Lang
