import OurC.Lang.Eval

/-!
# Projects 2–4 — the top-level read–parse–execute loop

Sources: OurC-Proj234-Overview p.1–2 (session shape), OurC-Proj2 p.1–9, OurC-Proj3 p.1–6.

```
Our-C running ...
> <response to user input 1>
> <response to user input 2>
...
> Our-C exited ...
```

* One *user input* is a definition or a statement (Grammar p.3 `user_input`).  The system "gets
  input until end of definition or statement" (Overview p.1).
* Responses: `Definition of x entered ...` per declared variable, `Definition of F() entered ...`
  for a function (`New definition of ...` when the name is already defined, Proj2 p.8);
  for a statement, whatever it prints followed by `Statement executed ...`.
* Project 2 is a syntax checker / pretty printer: statements are not executed, except the
  system-supported functions (Proj234-Overview p.3 "Project 2 : implement OurC as a syntax checker
  and pretty printer, with the above-mentioned system supported functions").  The spec executes a
  top-level statement of the form `F( args ) ;` where `F` is a system-supported function.
* Projects 3–4 execute each statement as soon as it has been parsed without error (Proj3 p.3
  item 3: "如果第一關(syntax check)沒通過，就不會有第二關(evaluate)").
* `Done();` ends the session with `Our-C exited ...` (Proj2 p.2).
* End of input: the session simply ends (only the prompt has been written).

## Line numbers (Proj2 p.4–9 examples; Proj2 p.9 "Something to be aware of"; Proj3 p.1 (a),(b))
Error messages carry the line number *relative to the start of the current user input*:
* after an error, the rest of the line of the offending token is discarded and the next user
  input starts on the next line (its line 1);
* after a successful user input that ended with its last token, the rest of that line is
  inspected: if only white space and/or a comment remain, the next input starts at the next line,
  otherwise the next input starts on the same line (e.g. `x = 1 ; y = 2 ;` gives line 1 for
  both statements);
* if the parser had to look at one token beyond the user input (only `if` without `else` needs
  this, to decide that no `else` follows), the next user input starts with that token and its
  line is line 1 (Proj2 p.9 discusses exactly this case and calls it controversial; the
  judge answers follow this rule).
-/
namespace OurC.Lang

inductive Outcome where
  /-- the session ended normally (by `Done()` or at end of input) -/
  | finished
  /-- evaluation reached behaviour the documents leave unspecified -/
  | undefinedBehaviour (msg : String)

structure Session where
  level : Nat
  src : Src
  pos : Nat
  line : Nat
  base : Nat
  env : EvalState
  out : String

/-- After a successful user input: where the next one starts (position, line, base line). -/
def nextInputStart (src : Src) (st : PState) : Nat × Nat :=
  match st.peeked with
  | some t => (t.startPos, t.line)
  | none =>
    let p := spanWhile src st.pos (fun c => c == ' ' || c == '\t' || c == '\r')
    match src.get? p with
    | some '\n' => (p + 1, st.line + 1)
    | some '/' =>
      if src.get? (p + 1) == some '/' then (src.nextLineStart p, st.line + 1) else (st.pos, st.line)
    | none => (p, st.line)
    | some _ => (st.pos, st.line)

/-- Run an evaluation action on the session environment. -/
def runE (env : EvalState) (act : E α) : Except Signal α × EvalState :=
  (act.run).run env

/-- Process one statement according to the project level; returns the response text and
    whether the session continues. -/
def runStatement (level : Nat) (env : EvalState) (s : Stmt) :
    String × EvalState × Option Outcome :=
  let env := { env with out := "", scopes := [] }
  let act : E Unit :=
    if level == 2 then
      match s with
      | .expr (.call id args) =>
        if systemFunctions.contains id.text then discard (callFunction id.text args) else pure ()
      | _ => pure ()
    else exec s
  match runE env act with
  | (.ok (), env') => (env'.out ++ msgStmtExecuted ++ "\n", env', none)
  | (.error (.ret _), env') => (env'.out ++ msgStmtExecuted ++ "\n", env', none)
  | (.error .exit, env') => (env'.out ++ msgExited ++ "\n", env', some .finished)
  | (.error (.ub m), env') => (env'.out, env', some (.undefinedBehaviour m))

/-- The whole session for Projects 2–4. -/
def runSession (level : Nat) (src : Src) : String × Outcome := Id.run do
  let mut s : Session :=
    { level, src, pos := 0, line := 1, base := 1, env := { level }, out := msgRunning ++ "\n" }
  -- every iteration consumes input (a token or the rest of a line) or ends the session
  for _ in [0:src.size + 2] do
    s := { s with out := s.out ++ "> " }
    let ctx : PCtx := { src, level, globals := s.env.globals.map (·.1), funcs := s.env.funcs.map (·.1) }
    let rel (l : Nat) : Nat := l + 1 - s.base
    match (userInput.run ctx).run { pos := s.pos, line := s.line } with
    | .error .eof => return (s.out, .finished)
    | .error (.lexical c l p) =>
      let msg := msgUnrecognized level (rel l) c
      s := { s with out := s.out ++ msg ++ "\n", pos := src.nextLineStart p, line := l + 1, base := l + 1 }
    | .error (.unexpected t) =>
      let msg := msgUnexpected level (rel t.line) t.text
      s := { s with out := s.out ++ msg ++ "\n", pos := src.nextLineStart t.startPos,
                    line := t.line + 1, base := t.line + 1 }
    | .error (.undefined t) =>
      let msg := msgUndefined level (rel t.line) t.text
      s := { s with out := s.out ++ msg ++ "\n", pos := src.nextLineStart t.startPos,
                    line := t.line + 1, base := t.line + 1 }
    | .ok (ui, pst) =>
      let (np, nl) := nextInputStart src pst
      s := { s with pos := np, line := nl, base := nl }
      match ui with
      | .varDef d =>
        match runE s.env (defineGlobals d) with
        | (.ok msgs, env') => s := { s with env := env', out := s.out ++ String.join (msgs.map (· ++ "\n")) }
        | (.error (.ub m), env') => return (s.out ++ env'.out, .undefinedBehaviour m)
        | (.error _, _) => return (s.out, .undefinedBehaviour "internal")
      | .funcDef f =>
        match runE s.env (defineFunction f) with
        | (.ok msg, env') => s := { s with env := env', out := s.out ++ msg ++ "\n" }
        | _ => return (s.out, .undefinedBehaviour "internal")
      | .stmt st =>
        let (resp, env', fin) := runStatement level s.env st
        s := { s with env := { env' with out := "", scopes := [] }, out := s.out ++ resp }
        match fin with
        | some o => return (s.out, o)
        | none => pure ()
  return (s.out, .finished)

end OurC.Lang
