import OurC.P1.Interp
import OurC.Lang.TopLevel

/-!
`ourc_spec <project 1..4>` — executable specification of the OurC projects.

Reads the whole of stdin (first line = test number, ignored), writes the session transcript to
stdout.  If the run reaches behaviour that the assignment documents leave unspecified (see
`OurC/Lang/Value.lean`), the transcript up to that point is written, the reason is written to
stderr as `UNSPECIFIED: <reason>`, and the exit code is 3.
-/
def main (args : List String) : IO UInt32 := do
  let stdin ← IO.getStdin
  let input ← stdin.readToEnd
  let src := OurC.Src.ofStdin input
  let stdout ← IO.getStdout
  match args with
  | ["1"] =>
    stdout.putStr (OurC.P1.run src)
    stdout.flush
    return 0
  | [n] =>
    match n.toNat? with
    | some lv =>
      if lv < 2 || lv > 4 then
        IO.eprintln "usage: ourc_spec <1|2|3|4>"; return 2
      let (out, outcome) := OurC.Lang.runSession lv src
      stdout.putStr out
      stdout.flush
      match outcome with
      | .finished => return 0
      | .undefinedBehaviour m =>
        IO.eprintln s!"UNSPECIFIED: {m}"
        return 3
    | none => IO.eprintln "usage: ourc_spec <1|2|3|4>"; return 2
  | _ => IO.eprintln "usage: ourc_spec <1|2|3|4>"; return 2
