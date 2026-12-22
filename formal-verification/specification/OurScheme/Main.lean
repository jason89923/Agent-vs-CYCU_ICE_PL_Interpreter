import OurScheme

/-- `ourscheme_spec <project 1..4>`: reads the whole of stdin, writes the interpreter output
to stdout. -/
partial def readAll (h : IO.FS.Stream) (acc : String) : IO String := do
  let line ← h.getLine
  if line.isEmpty then return acc else readAll h (acc ++ line)

def main (args : List String) : IO UInt32 := do
  let project := match args with
    | p :: _ => p.toNat?.getD 4
    | [] => 4
  if project < 1 || project > 4 then
    IO.eprintln "usage: ourscheme_spec <project 1..4>"
    return 2
  let input ← readAll (← IO.getStdin) ""
  let out := OurScheme.runProgram project input
  let stdout ← IO.getStdout
  stdout.putStr out
  stdout.flush
  return 0
