import OurC.Basic.Str

/-!
# Source text model (all project levels)

The program text (everything after the first input line, which holds the test number and is
ignored — OurC-Proj1 p.5 "The very first input entry ... test number") is an array of characters.
A *position* is an index into it; lines are counted from 1 (absolute line numbers).

Error recovery is line based in every project:

* OurC-Proj1 p.2: "once an input error ... is encountered, the remaining input on the same line is
  ignored; input-processing will resume for the next line";
* OurC-Proj234-Overview p.1: "when an error occurs, the current user input is discarded; the system
  resumes parsing (of a brand new user input) from the start of the next line".
-/
namespace OurC

structure Src where
  chars : Array Char

namespace Src

def get? (s : Src) (i : Nat) : Option Char := s.chars[i]?

def size (s : Src) : Nat := s.chars.size

/-- Split stdin into (first line, rest).  The first line is the test number (ignored). -/
def ofStdin (all : String) : Src :=
  let l := all.toList.filter (· != '\r')
  let rest := match l.dropWhile (· != '\n') with
    | [] => []
    | _ :: r => r
  { chars := rest.toArray }

/-- Position just after the end of the line containing position `p` (i.e. after its `'\n'`),
    or the end of the text. Total: bounded by the text size. -/
def nextLineStart (s : Src) (p : Nat) : Nat :=
  let rec go (i : Nat) (fuel : Nat) : Nat :=
    match fuel with
    | 0 => s.size
    | f + 1 => match s.get? i with
      | none => s.size
      | some '\n' => i + 1
      | some _ => go (i + 1) f
  go p (s.size + 1)

end Src

def isIdStart (c : Char) : Bool := c.isAlpha || c == '_'
def isIdChar (c : Char) : Bool := c.isAlphanum || c == '_'

end OurC
