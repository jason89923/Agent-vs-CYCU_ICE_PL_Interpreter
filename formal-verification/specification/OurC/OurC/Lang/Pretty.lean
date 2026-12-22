import OurC.Lang.AST
import OurC.Basic.Str

/-!
# Projects 2–4 — pretty printer (ListVariable / ListFunction)

Source: OurC-Proj2 p.6–9 (ListFunction output of `AddFive` and `Sort`),
OurC-Proj234-Overview p.2 ("all comments are stripped off ; this is 'pretty print'"),
OurC-Proj2 p.6 / p.4 (ListVariable output `char chArray[ 30 ] ;`, `float hello ;`).

Layout (derived from the examples):
* one statement / declaration per line, indented by two spaces per nesting level;
* `{` ends the line of the construct that owns it (`int AddFive( int x ) {`,
  `if ( ... ) {`, `while ( ... ) {`, `else {`, `do {`); a free-standing compound statement puts
  `{` on its own line; `}` is on its own line at the owner's indentation;
* the statement controlled by `if`/`else`/`while`/`do` that is not compound goes on the next line,
  indented one level more; `while ( ... ) ;` of a do-while goes on its own line;
* tokens are separated by one space, except: no space between an identifier and a following `(`
  or `[` (`AddTwo( x )`, `intArray[ j ]`), none before `,`, none inside an empty `()`,
  and `++`/`--` are attached to an adjacent identifier (`i++`, `++x`).
-/
namespace OurC.Lang

/-- Token texts of an expression, in source order. -/
partial def exprToks : Expr → List String
  | .const t => [t.text]
  | .var id => [id.text]
  | .index id e => [id.text, "["] ++ exprToks e ++ ["]"]
  | .call id args =>
    [id.text, "("] ++ (Str.joinSepL (args.map exprToks)) ++ [")"]
  | .paren e => ["("] ++ exprToks e ++ [")"]
  | .sign op e => [op] ++ exprToks e
  | .preIncDec op t => [op] ++ exprToks t
  | .postIncDec op t _ => exprToks t ++ [op]
  | .deferScope e => exprToks e
  | .binary op l r => exprToks l ++ [op] ++ exprToks r
  | .assign op t r => exprToks t ++ [op] ++ exprToks r
  | .cond c a b => exprToks c ++ ["?"] ++ exprToks a ++ [":"] ++ exprToks b
  | .comma es => Str.joinSepL (es.map exprToks)

def isIdentText (s : String) : Bool :=
  match s.toList with
  | c :: _ => (c.isAlpha || c == '_') && !(s == "true" || s == "false")
  | [] => false

/-- Whether a space separates two adjacent printed tokens. -/
def spaceBetween (a b : String) : Bool :=
  if b == "," then false
  else if (b == "(" || b == "[") && isIdentText a then false
  else if a == "(" && b == ")" then false
  else if (a == "++" || a == "--") && isIdentText b then false
  else if isIdentText a && (b == "++" || b == "--") then false
  else true

def joinToks : List String → String
  | [] => ""
  | t :: ts => (ts.foldl (fun (acc : String × String) b =>
      (acc.1 ++ (if spaceBetween acc.2 b then " " else "") ++ b, b)) (t, t)).1

def exprText (e : Expr) : String := joinToks (exprToks e)

def sizeText : Option Token → String
  | none => ""
  | some t => "[ " ++ t.text ++ " ]"

def declText (d : Decl) : String :=
  d.ty.name ++ " " ++ Str.joinSep ", " (d.decls.map fun x => x.name ++ sizeText x.size) ++ " ;"

def indent (n : Nat) : String := Str.replicate n ' '

mutual
  /-- Lines of a statement printed at indentation `ind`. -/
  partial def stmtLines (ind : Nat) : Stmt → List String
    | .null => [indent ind ++ ";"]
    | .expr e => [indent ind ++ exprText e ++ " ;"]
    | .ret none => [indent ind ++ "return ;"]
    | .ret (some e) => [indent ind ++ "return " ++ exprText e ++ " ;"]
    | .decl d => [indent ind ++ declText d]
    | .block items => [indent ind ++ "{"] ++ itemsLines (ind + 2) items ++ [indent ind ++ "}"]
    | .ifS c t e =>
      ownedLines ind ("if ( " ++ exprText c ++ " )") t ++
      (match e with
       | none => []
       | some s => ownedLines ind "else" s)
    | .whileS c b => ownedLines ind ("while ( " ++ exprText c ++ " )") b
    | .doS b c => ownedLines ind "do" b ++ [indent ind ++ "while ( " ++ exprText c ++ " ) ;"]

  /-- A header (`if ( c )`, `else`, `while ( c )`, `do`) owning statement `s`. -/
  partial def ownedLines (ind : Nat) (header : String) (s : Stmt) : List String :=
    match s with
    | .block items => [indent ind ++ header ++ " {"] ++ itemsLines (ind + 2) items ++ [indent ind ++ "}"]
    | _ => [indent ind ++ header] ++ stmtLines (ind + 2) s

  partial def itemsLines (ind : Nat) (items : List Stmt) : List String :=
    items.foldl (fun acc s => acc ++ stmtLines ind s) []
end

def paramText (p : Param) : String :=
  p.ty.name ++ " " ++ (if p.byRef then "& " else "") ++ p.name ++ sizeText p.size

def funcHeader (f : FuncDef) : String :=
  let rt := match f.ret with | none => "void" | some t => t.name
  let ps := if f.voidParams then "( void )"
    else if f.params.isEmpty then "()"
    else "( " ++ Str.joinSep ", " (f.params.map paramText) ++ " )"
  rt ++ " " ++ f.name ++ ps ++ " {"

/-- `ListFunction("F")` output (without the final `Statement executed ...`). -/
def funcText (f : FuncDef) : String :=
  let lines := [funcHeader f] ++ itemsLines 2 f.body ++ ["}"]
  String.join (lines.map (· ++ "\n"))

/-- `ListVariable("x")` output for a global declared as `ty x[ n ]`. -/
def varText (ty : BaseType) (name : String) (size : Option Token) : String :=
  ty.name ++ " " ++ name ++ sizeText size ++ " ;\n"

end OurC.Lang
