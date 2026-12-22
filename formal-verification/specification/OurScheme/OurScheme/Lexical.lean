import OurScheme.Number

/-!
# Lexical syntax (tokens)

Source: HowToWriteOurScheme.md p.1-2, OurSchemeProj1.md p.1-3 ("2. Syntax of OurScheme").

```
terminal (token) :
  LEFT-PAREN   '('
  RIGHT-PAREN  ')'
  INT          e.g., '123', '+123', '-123'
  STRING       "string's (example)."  (strings do not extend across lines)
  DOT          '.'
  FLOAT        '123.567', '123.', '.567', '+123.4', '-.123'
  NIL          'nil' or '#f', but not 'NIL' nor 'nIL'
  T            't' or '#t', but not 'T' nor '#T'
  QUOTE        '
  SYMBOL       a consecutive sequence of printable characters that are not numbers,
               strings, #t or nil, and do not contain '(', ')', single-quote,
               double-quote, semi-colon and white-spaces
```

Separators (Proj1 p.2): white-space, `(`, `)`, `'`, `"` (starts a STRING) and `;` (starts a
line comment that extends to the end of the line, Proj1 p.6 "l. Line comments").

String escapes (Proj1 p.3): `\n`, `\"`, `\t`, `\\`; a backslash followed by any other
character has no special meaning and stays an ordinary backslash.
-/

namespace OurScheme

/-- White-space characters. (`\r` only occurs if the input is not normalised; it is treated as
white space.) -/
def isWhiteSpace (c : Char) : Bool :=
  c == ' ' || c == '\t' || c == '\n' || c == '\r'

/-- Token separators (Proj1 p.2, "(a)"–"(f)"). -/
def isSeparator (c : Char) : Bool :=
  isWhiteSpace c || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';'

/-- Raw tokens as produced by the scanner.  Non-string atoms keep their source text; they are
classified by `classifyAtom`. -/
inductive Token where
  | lparen
  | rparen
  | quote
  | str (content : String)     -- STRING, escapes already processed
  | word (text : String)       -- INT | FLOAT | NIL | T | SYMBOL | DOT (by `classifyAtom`)
  deriving Inhabited, BEq

/-- A token with the (relative) line/column that error messages report. -/
structure Located where
  tok : Token
  line : Nat
  col : Nat
  deriving Inhabited

/-- Text shown between `>>` and `<<` in "unexpected token" messages.  For a STRING token the
reference implementation shows the processed content without the enclosing quotes (the
documents give no example of a string in this position). -/
def Token.display : Token → String
  | .lparen => "("
  | .rparen => ")"
  | .quote => "'"
  | .str s => s
  | .word w => w

/-- Classification of a non-string atom text. -/
inductive Atom where
  | int (n : Int)
  | float (f : Float)
  | nil
  | t
  | dot
  | sym (name : String)

private def splitSign : List Char → Bool × List Char
  | '+' :: r => (false, r)
  | '-' :: r => (true, r)
  | r => (false, r)

private def digitsToNat (l : List Char) : Nat :=
  l.foldl (fun acc c => acc * 10 + (c.toNat - '0'.toNat)) 0

/-- INT ::= [+-]? digit+   (Proj1 p.1 "e.g., '123', '+123', '-123'"). -/
def isIntText (s : String) : Bool :=
  let (_, b) := splitSign s.toList
  !b.isEmpty && b.all Char.isDigit

/-- FLOAT ::= [+-]? ( digit+ '.' digit* | '.' digit+ )
(Proj1 p.1-2: '123.567', '123.', '.567', '+123.4', '-.123', '+3.'). Returns sign, integral
digits and fraction digits. -/
def floatParts? (s : String) : Option (Bool × List Char × List Char) :=
  let (neg, b) := splitSign s.toList
  let (l, rest) := b.span (· != '.')
  match rest with
  | '.' :: r =>
    if l.all Char.isDigit && r.all Char.isDigit && (l.length + r.length ≥ 1) then
      some (neg, l, r)
    else none
  | _ => none

/-- Classify the text of a non-string atom (Proj1 p.2 notes on '.' and '#'):
'.' is a DOT only when it stands alone; '#t'/'#f' only when they stand alone.
Numbers are exactly the INT / FLOAT shapes above; everything else (e.g. `++1`, `1e5`, `1d`,
`Infinity`) is a SYMBOL ("a consecutive sequence of printable characters that are not
numbers").  The reference implementation reads some of these with Java's number parsers – a
documented deviation (TEACHER_DEVIATIONS.md, D1; the judge answers agree with the spec). -/
def classifyAtom (s : String) : Atom :=
  if s == "." then .dot
  else if s == "nil" || s == "#f" then .nil
  else if s == "t" || s == "#t" then .t
  else if isIntText s then
    let (neg, b) := splitSign s.toList
    let mag := digitsToNat b
    let n : Int := if neg then -(mag : Int) else (mag : Int)
    -- Out-of-range integer literals are read as FLOATs (reference implementation).
    if Num.inInt32 n then .int n else .float (Num.decimalToFloat neg mag 0)
  else
    match floatParts? s with
    | some (neg, l, r) => .float (Num.decimalToFloat neg (digitsToNat (l ++ r)) r.length)
    | none => .sym s

end OurScheme
