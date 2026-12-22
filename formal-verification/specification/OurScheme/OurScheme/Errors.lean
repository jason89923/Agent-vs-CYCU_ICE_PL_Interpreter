import OurScheme.Printer

/-!
# Evaluation errors (all ERROR message forms)

Sources:
* HowToWriteOurScheme.md p.3-6 ("The part of eval() concerning error messages"),
* OurSchemeProj2.md p.29-33 ("Project 2 可能會出現的error - 總整理"),
* OurSchemeProj3.md p.3-9 (format errors of let / lambda / define) and p.10-15
  (Part II, the "no return value" family),
* OurSchemeIntro.md / HowToWriteOurScheme.md (level errors: "ERROR (level of DEFINE)" ...).

Where the documents give different spellings for the same error, the spelling used by the
judge answers (identical to the reference implementation) is taken:
* format errors are `ERROR (DEFINE format) : <the main S-exp>` (HowTo p.4; Proj2 p.16) and
  likewise `COND`, `SET!`, `LET`, `LAMBDA` (Proj3 p.4-9 shows the abbreviated forms
  "ERROR (let format)" etc., HowTo p.4 the full form);
* "no return value" (Proj2/Proj3; the older Intro uses "no return result").

Every message is followed by a line-enter.  Messages that end with an S-expression print it
with the pretty printer (HowTo p.3 "(...)要pretty print"), which supplies the line-enter.
-/

namespace OurScheme

inductive EvalError where
  /-- `ERROR (unbound symbol) : abc` -/
  | unboundSymbol (name : String)
  /-- `ERROR (non-list) : (...)` – the main S-expression is not a pure list. -/
  | nonList (expr : Value)
  /-- `ERROR (attempt to apply non-function) : ☆` -/
  | nonFunction (v : Value)
  /-- `ERROR (incorrect number of arguments) : name` -/
  | arity (name : String)
  /-- `ERROR (xxx with incorrect argument type) : the-evaluated-result` -/
  | argType (fn : String) (v : Value)
  /-- `ERROR (division by zero) : /` -/
  | divByZero
  /-- `ERROR (no return value) : <code>` (Proj3 p.13-14 (d), (e), (f)) -/
  | noReturnValue (code : Value)
  /-- `ERROR (unbound parameter) : <code of the actual parameter>` (Proj3 p.13 (a)) -/
  | unboundParameter (code : Value)
  /-- `ERROR (unbound test-condition) : <code>` (Proj3 p.13 (b)) -/
  | unboundTestCondition (code : Value)
  /-- `ERROR (unbound condition) : <code>` (Proj3 p.13-14 (c)) -/
  | unboundCondition (code : Value)
  /-- `ERROR (DEFINE format) : <the main S-exp>` and COND / SET! / LET / LAMBDA -/
  | format (form : String) (expr : Value)
  /-- `ERROR (level of DEFINE)` / `CLEAN-ENVIRONMENT` / `EXIT` -/
  | level (form : String)
  /-- HowTo p.5 "error message 之「其他」": `ERROR : aaa` for errors the project does not
  specify (used for calling a functional form through another name, which the documents do
  not define and the reference implementation crashes on). -/
  | other (what : Value)
  /-- Evaluation depth limit of the specification exceeded (no counterpart in the documents;
  the reference implementation dies with a Java StackOverflowError). -/
  | outOfFuel
  deriving Inhabited

def EvalError.render : EvalError → String
  | .unboundSymbol n => s!"ERROR (unbound symbol) : {n}\n"
  | .nonList e => "ERROR (non-list) : " ++ prettyPrint e
  | .nonFunction v => "ERROR (attempt to apply non-function) : " ++ prettyPrint v
  | .arity n => s!"ERROR (incorrect number of arguments) : {n}\n"
  | .argType f v => s!"ERROR ({f} with incorrect argument type) : " ++ prettyPrint v
  | .divByZero => "ERROR (division by zero) : /\n"
  | .noReturnValue c => "ERROR (no return value) : " ++ prettyPrint c
  | .unboundParameter c => "ERROR (unbound parameter) : " ++ prettyPrint c
  | .unboundTestCondition c => "ERROR (unbound test-condition) : " ++ prettyPrint c
  | .unboundCondition c => "ERROR (unbound condition) : " ++ prettyPrint c
  | .format f e => s!"ERROR ({f} format) : " ++ prettyPrint e
  | .level f => s!"ERROR (level of {f})\n"
  | .other w => "ERROR : " ++ prettyPrint w
  | .outOfFuel => "ERROR (evaluation too deep for the specification)\n"

end OurScheme
