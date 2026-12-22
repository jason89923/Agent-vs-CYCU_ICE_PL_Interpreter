import OurScheme.Eval

/-!
# Top-level read-eval-print loop

Sources: HowToWriteOurScheme.md p.1 (main code skeletons), OurSchemeProj1.md p.1, p.14-22
(I/O requirements and examples), OurSchemeProj2.md p.1-3, OurSchemeProj3.md p.14-15.

```
Print 'Welcome to OurScheme!'
repeat
  Print '> '
  ReadSExp(exp)
  Project 1   : if no error then PrintSExp(exp) else PrintErrorMessage()
  Projects 2-4: if no error then result <- EvalSExp(exp);
                                 if error PrintErrorMessage() else PrintSExp(result)
                else PrintErrorMessage()
until user entered (exit) or END-OF-FILE encountered
if END-OF-FILE: Print 'ERROR (no more input) : END-OF-FILE encountered'
Print '\n'
Print 'Thanks for using OurScheme!'
```

Layout (Proj1 p.16-18 "here is what really happens"): `Welcome to OurScheme!`, an empty line,
then for every input `> ` followed by the output of that input and an empty line.
After the last prompt either the EOF message or nothing is printed, then a line-enter and
`Thanks for using OurScheme!`.  Trailing white space of the whole output is irrelevant
(Proj1 p.18).

Project 1 recognises `(exit)` structurally: a list with the single element `exit`
(Proj1 p.14).  In Projects 2-4 `exit` is a primitive with zero arguments (Proj2 p.30).

`define` and `clean-environment` print their own feedback (Proj3 p.14-15); when the
S-expression entered at the prompt is such a form, its lack of a return value is not an
error ("there are two exceptions to (e): DEFINE and CLEAN-ENVIRONMENT").
-/

namespace OurScheme

/-- Fuel (maximum nesting depth) for one top-level evaluation. -/
def evalFuel : Nat := 400000

def isExitForm (v : Value) : Bool :=
  match v.toList? with
  | some [.sym "exit"] => true
  | _ => false

def isDefineOrClean : Value → Bool
  | .cons _ (.sym s) _ => s == "define" || s == "clean-environment"
  | _ => false

def bye : String := "\nThanks for using OurScheme!\n"

/-- The loop; `k` bounds the number of iterations by the input length (every iteration
consumes input or stops), so the function is total. -/
def repl (project : Nat) : Nat → EvalM Unit
  | 0 => emit ("ERROR (no more input) : END-OF-FILE encountered" ++ bye)
  | k + 1 => do
    emit "\n> "
    match ← readFromInput with
    | .error .eof => emit ("ERROR (no more input) : END-OF-FILE encountered" ++ bye)
    | .error err =>
      emit (err.message ++ "\n")
      repl project k
    | .ok v =>
      if project == 1 then
        if isExitForm v then emit bye
        else
          emit (prettyPrint v)
          repl project k
      else
        let res : Except Signal (Option Value) ← tryCatch
          (do let r ← eval evalFuel [] true v; pure (Except.ok r))
          (fun sig => pure (Except.error sig))
        match res with
        | .error .exit => emit bye
        | .error (.error err) =>
          emit err.render
          repl project k
        | .ok (some r) =>
          emit (prettyPrint r)
          repl project k
        | .ok none =>
          if !isDefineOrClean v then emit (EvalError.noReturnValue v).render
          repl project k

/-- Remove the first input line (the test-case number, which is read and ignored). -/
def dropFirstLine (s : String) : String :=
  match s.toList.dropWhile (· != '\n') with
  | '\n' :: rest => String.ofList rest
  | _ => ""

/-- The whole program: stdin text ↦ stdout text, for project level 1..4. -/
def runProgram (project : Nat) (stdin : String) : String :=
  let text := (stdin.replace "\r\n" "\n")
  let chars := (dropFirstLine text).toList.toArray
  let st : State := { input := { chars := chars } }
  let prog : EvalM Unit := do
    emit "Welcome to OurScheme!\n"
    repl project (chars.size + 2)
  let (_, st') := (prog.run).run st
  st'.out

end OurScheme
