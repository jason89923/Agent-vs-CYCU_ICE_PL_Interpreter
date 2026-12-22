import OurScheme.Lexical
import OurScheme.Value

/-!
# Reader (scanner + parser of S-expressions)

Grammar (HowToWriteOurScheme.md p.2, OurSchemeProj1.md p.3):

```
<S-exp> ::= <ATOM>
          | LEFT-PAREN <S-exp> { <S-exp> } [ DOT <S-exp> ] RIGHT-PAREN
          | QUOTE <S-exp>
<ATOM>  ::= SYMBOL | INT | FLOAT | STRING | NIL | T | LEFT-PAREN RIGHT-PAREN
```

A quoted S-expression `'...` is the same as `(quote ...)` (Proj1 p.3).

## Syntax errors (HowToWriteOurScheme.md p.3, Proj1 p.18-22)

```
ERROR (unexpected token) : atom or '(' expected when token at Line X Column Y is >>...<<
ERROR (unexpected token) : ')' expected when token at Line X Column Y is >>...<<
ERROR (no closing quote) : END-OF-LINE encountered at Line X Column Y
ERROR (no more input) : END-OF-FILE encountered
```

* "Once the attempt to read in an S-expression fails, the line containing the error-token is
  ignored.  Start to read in an S-expression from the next input line." (Proj1 p.3)
* The unclosed string error reports the column just after the last character of the line
  (Proj1 p.18: 18 characters on the line → column 19).

## Line / column numbering (Proj1 p.12-15, p.24-25 Q&A No. 3)

Line and column are relative to the start of the current read:
* after a syntax error the next read starts on the next line, line 1;
* after a successfully read S-expression, if the rest of its last line contains only
  white space and/or a comment, that line does not count and the next read starts on the
  following line (line 1); otherwise line 1 is the rest of the current line and columns are
  counted from the character just after the S-expression (Proj1 p.13: `'(1 2 3) )` reports
  the second `)` at Line 1 Column 2).
* A tab counts as one column.

## Termination
All loops are bounded by the number of remaining input characters (`fuel`), since every step
consumes at least one character; the functions are therefore total.
-/

namespace OurScheme

/-- Input stream with the relative position of the last consumed character. -/
structure Input where
  chars : Array Char
  pos : Nat := 0
  line : Nat := 1
  col : Nat := 0
  deriving Inhabited

namespace Input

def peek? (inp : Input) : Option Char := inp.chars[inp.pos]?

def atEOF (inp : Input) : Bool := inp.pos ≥ inp.chars.size

def remaining (inp : Input) : Nat := inp.chars.size - inp.pos

/-- Consume one character, updating the relative line/column. -/
def advance (inp : Input) : Input :=
  match inp.peek? with
  | none => inp
  | some '\n' => { inp with pos := inp.pos + 1, line := inp.line + 1, col := 0 }
  | some _ => { inp with pos := inp.pos + 1, col := inp.col + 1 }

/-- Start numbering again: the next character is on line 1 and has column 1. -/
def resetPosition (inp : Input) : Input := { inp with line := 1, col := 0 }

/-- Skip everything up to and including the next line-enter (error recovery). -/
def skipLine : Nat → Input → Input
  | 0, inp => inp.resetPosition
  | n + 1, inp =>
    match inp.peek? with
    | none => inp.resetPosition
    | some '\n' => inp.advance.resetPosition
    | some _ => skipLine n inp.advance

/-- Skip white space and line comments. -/
def skipBlanks : Nat → Input → Input
  | 0, inp => inp
  | n + 1, inp =>
    match inp.peek? with
    | some ';' => skipBlanks n (skipToEol inp.remaining inp)
    | some c => if isWhiteSpace c then skipBlanks n inp.advance else inp
    | none => inp
where
  skipToEol : Nat → Input → Input
    | 0, inp => inp
    | m + 1, inp =>
      match inp.peek? with
      | none => inp
      | some '\n' => inp
      | some _ => skipToEol m inp.advance

/-- Rule applied after an S-expression has been read successfully (Proj1 Q&A No. 3): if the
rest of the current line has only spaces/tabs and/or a comment, consume it together with
the line-enter; in every case the next read starts numbering at line 1. -/
def finishLine (inp : Input) : Input :=
  let rec restIsBlank : Nat → Nat → Bool
    | 0, _ => true
    | n + 1, i =>
      match inp.chars[i]? with
      | none => true
      | some '\n' => true
      | some ';' => true
      | some c => (c == ' ' || c == '\t' || c == '\r') && restIsBlank n (i + 1)
  if restIsBlank inp.remaining inp.pos then skipLine inp.remaining inp
  else inp.resetPosition

end Input

inductive ReadError where
  | atomExpected (line col : Nat) (text : String)
  | rparenExpected (line col : Nat) (text : String)
  | noClosingQuote (line col : Nat)
  | eof

def ReadError.message : ReadError → String
  | .atomExpected l c t =>
    s!"ERROR (unexpected token) : atom or '(' expected when token at Line {l} Column {c} is >>{t}<<"
  | .rparenExpected l c t =>
    s!"ERROR (unexpected token) : ')' expected when token at Line {l} Column {c} is >>{t}<<"
  | .noClosingQuote l c => s!"ERROR (no closing quote) : END-OF-LINE encountered at Line {l} Column {c}"
  | .eof => "ERROR (no more input) : END-OF-FILE encountered"

structure ReadState where
  inp : Input
  nextId : Nat

abbrev ReadM := ExceptT ReadError (StateM ReadState)

namespace Reader

def getInput : ReadM Input := return (← get).inp
def setInput (inp : Input) : ReadM Unit := modify fun s => { s with inp := inp }

def freshId : ReadM Nat := modifyGet fun s => (s.nextId, { s with nextId := s.nextId + 1 })

/-- Scan the body of a STRING after its opening quote; processes the escapes
`\n \" \t \\` (Proj1 p.3).  Fails at end of line / end of file. -/
def scanString : Nat → Input → String → Except (Nat × Nat) (String × Input)
  | 0, inp, _ => .error (inp.line, inp.col + 1)
  | n + 1, inp, acc =>
    match inp.peek? with
    | none => .error (inp.line, inp.col + 1)
    | some '\n' => .error (inp.line, inp.col + 1)
    | some '"' => .ok (acc, inp.advance)
    | some '\\' =>
      let inp1 := inp.advance
      match inp1.peek? with
      | some 'n' => scanString n inp1.advance (acc.push '\n')
      | some 't' => scanString n inp1.advance (acc.push '\t')
      | some '"' => scanString n inp1.advance (acc.push '"')
      | some '\\' => scanString n inp1.advance (acc.push '\\')
      | _ => scanString n inp1 (acc.push '\\')
    | some c => scanString n inp.advance (acc.push c)

/-- Scan a non-string atom ("longest match", up to the next separator). -/
def scanWord : Nat → Input → String → String × Input
  | 0, inp, acc => (acc, inp)
  | n + 1, inp, acc =>
    match inp.peek? with
    | some c => if isSeparator c then (acc, inp) else scanWord n inp.advance (acc.push c)
    | none => (acc, inp)

/-- Next token, or `ReadError.eof` when the input is exhausted. -/
def nextToken : ReadM Located := do
  let inp := (← getInput)
  let inp := inp.skipBlanks inp.remaining
  match inp.peek? with
  | none => setInput inp; throw .eof
  | some c =>
    let inp1 := inp.advance
    let line := inp1.line
    let col := inp1.col
    if c == '(' then setInput inp1; return ⟨.lparen, line, col⟩
    else if c == ')' then setInput inp1; return ⟨.rparen, line, col⟩
    else if c == '\'' then setInput inp1; return ⟨.quote, line, col⟩
    else if c == '"' then
      match scanString inp1.remaining inp1 "" with
      | .ok (s, inp2) => setInput inp2; return ⟨.str s, line, col + 1⟩
      | .error (l, cc) =>
        -- strings never span lines: recovery (`skipLine`) skips the rest of this line
        setInput inp1
        throw (.noClosingQuote l cc)
    else
      let (w, inp2) := scanWord inp.remaining inp ""
      setInput inp2
      return ⟨.word w, line, col⟩

def mkCons (a d : Value) : ReadM Value := do return .cons (← freshId) a d

mutual
/-- Parse an S-expression whose first token is `t`. -/
def parseFrom : Nat → Located → ReadM Value
  | 0, _ => throw .eof
  | n + 1, t =>
    match t.tok with
    | .lparen => do
      let t2 ← nextToken
      match t2.tok with
      | .rparen => return .nil                      -- LEFT-PAREN RIGHT-PAREN is nil
      | _ =>
        let first ← parseFrom n t2
        let rest ← parseTail n
        mkCons first rest
    | .quote => do
      let t2 ← nextToken
      let x ← parseFrom n t2
      let inner ← mkCons x .nil
      mkCons (.sym "quote") inner
    | .rparen => throw (.atomExpected t.line t.col ")")
    | .str s => do return .str (← freshId) s
    | .word w =>
      match classifyAtom w with
      | .dot => throw (.atomExpected t.line t.col w)
      | .int i => return .int i
      | .float f => return .float f
      | .nil => return .nil
      | .t => return .t
      | .sym s => return .sym s

/-- After the first element of a list: `{ <S-exp> } [ DOT <S-exp> ] RIGHT-PAREN`. -/
def parseTail : Nat → ReadM Value
  | 0 => throw .eof
  | n + 1 => do
    let t ← nextToken
    match t.tok with
    | .rparen => return .nil
    | .word "." =>
      let t2 ← nextToken
      let v ← parseFrom n t2
      let t3 ← nextToken
      match t3.tok with
      | .rparen => return v
      | tok => throw (.rparenExpected t3.line t3.col tok.display)
    | _ =>
      let x ← parseFrom n t
      let rest ← parseTail n
      mkCons x rest
end

/-- ReadSExp: read one S-expression, applying the error-recovery rule (skip the rest of the
line containing the error) and the line-numbering rule after success. -/
def readSExp : ReadM Value := do
  let inp ← getInput
  let fuel := inp.remaining + 2
  let r ← try
      let t ← nextToken
      parseFrom fuel t
    catch e =>
      match e with
      | .eof => throw ReadError.eof
      | _ =>
        let inp ← getInput
        setInput (inp.skipLine inp.remaining)
        throw e
  let inp ← getInput
  setInput inp.finishLine
  return r

end Reader

/-- Run `ReadSExp` on a read state. -/
def readSExp (s : ReadState) : Except ReadError Value × ReadState :=
  (Reader.readSExp.run).run s

end OurScheme
