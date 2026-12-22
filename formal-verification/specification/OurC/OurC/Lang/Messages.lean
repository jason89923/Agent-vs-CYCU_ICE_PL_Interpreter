/-!
# Projects 2–4 — all message forms

* Greeting / farewell / prompt: OurC-Proj234-Overview p.1–2, OurC-Proj2 p.2
  (`Our-C running ...`, `> `, `Our-C exited ...`).
* Definitions: `Definition of x entered ...`, `New definition of test entered ...`,
  `Definition of AddTwo() entered ...` (Proj2 p.2, p.6–8).
* Statements: `Statement executed ...` (Proj2 p.2).
* Errors (Proj2 p.1, Proj3 p.1, Proj4 p.1):
  `Line 3 : unrecognized token with first char : '$'`,
  `Line 2 : unexpected token : '*'`, `Line 5 : undefined identifier : 'bcd'`.

  The Project 2 examples (p.5–8) use exactly these forms.  For Projects 3 and 4 the documents show
  the same forms, but the official answers (PAL judge, e.g. Proj3 problems 15/16) are printed
  without the colon before the quoted item: `Line 52 : undefined identifier 'm'`.  The judge
  answers are the only executable evidence for that detail, so the spec follows them for P3/P4.
-/
namespace OurC.Lang

def msgRunning : String := "Our-C running ..."
def msgExited : String := "Our-C exited ..."
def msgStmtExecuted : String := "Statement executed ..."

def msgVarDefined (x : String) (isNew : Bool) : String :=
  (if isNew then "New definition of " else "Definition of ") ++ x ++ " entered ..."

def msgFuncDefined (f : String) (isNew : Bool) : String :=
  (if isNew then "New definition of " else "Definition of ") ++ f ++ "() entered ..."

/-- separator between the message text and the quoted item -/
def errSep (level : Nat) : String := if level == 2 then " : " else " "

def msgUnrecognized (level line : Nat) (c : Char) : String :=
  s!"Line {line} : unrecognized token with first char{errSep level}'{c}'"

def msgUnexpected (level line : Nat) (tok : String) : String :=
  s!"Line {line} : unexpected token{errSep level}'{tok}'"

def msgUndefined (level line : Nat) (x : String) : String :=
  s!"Line {line} : undefined identifier{errSep level}'{x}'"

end OurC.Lang
