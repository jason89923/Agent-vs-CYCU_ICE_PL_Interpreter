import OurC.Lang.AST

/-!
# Projects 2–4 — grammar with interleaved static checks

Source: Our-C-Grammar-2016-07-15.md p.3–5 (EBNF), OurC-Proj2 p.1 (error detection order),
OurC-Proj234-Overview p.1 (error recovery), OurC-Proj4 p.1 item (d) (functions vs. variables).

The parser is a direct transcription of the EBNF as an LL(1) recursive-descent parser.  Tokens are
scanned lazily, one token of look-ahead, so that the *first* error met in reading order is the one
reported (Proj2 p.1 "務必請遵守以下的 error detection 順序"):

1. when a token is needed, the scanner may find an unrecognized character (lexical error);
2. a recognized token that the grammar does not allow is an `unexpected token`;
3. "如果沒有文法上的 error、而且 token 是個 identifier，就檢查 undeclared identifier" — an identifier
   is checked once the parser has seen the token that follows it (that token decides whether the
   identifier is a function name — followed by `'('` — or a variable name, Proj4 p.1 (d)).
   Hence in `x = y $` the lexical error on `$` is reported, not `y`.

Scopes for the identifier check: global variables (plus the predefined `cin` and `cout`, Proj3
p.1 "把 cin 與 cout 當作是 (default 就已宣告的) 兩個變數"), the parameters of the function being
defined, and the declarations of the enclosing compound statements up to the current point.
Function names: user-defined functions plus the system-supported functions (Proj2 p.1).
A function's own name is visible inside its body only in Project 4 (recursion is a Project-4
topic at most; in Projects 2–3 the name is not yet defined while its body is parsed).

All parsing functions are `partial`: they are mutually recursive and each call consumes input,
so they terminate on finite input, but the decrease is not structural.
-/
namespace OurC.Lang

def systemFunctions : List String :=
  ["ListAllVariables", "ListAllFunctions", "ListVariable", "ListFunction", "Done"]

def predefinedVariables : List String := ["cin", "cout"]

structure PCtx where
  src : Src
  level : Nat
  globals : List String
  funcs : List String

inductive PErr where
  | lexical (c : Char) (line pos : Nat)
  | unexpected (t : Token)
  | undefined (t : Token)
  /-- end of input inside a user input -/
  | eof
  deriving Inhabited

structure PState where
  /-- scanner position / line after the last consumed token -/
  pos : Nat
  line : Nat
  peeked : Option Token := none
  /-- local scopes, innermost first -/
  scopes : List (List String) := []
  /-- name of the function whose body is being parsed (Project 4 self-reference) -/
  curFunc : Option String := none

abbrev P := ReaderT PCtx (StateT PState (Except PErr))

def peek : P Token := do
  let st ← get
  match st.peeked with
  | some t => pure t
  | none =>
    match scan (← read).src st.pos st.line with
    | .bad c l p => throw (.lexical c l p)
    | .ok t => set { st with peeked := some t }; pure t

def advance : P Token := do
  let t ← peek
  modify fun st => { st with peeked := none, pos := t.endPos, line := t.line }
  pure t

def unexpected (t : Token) : P α :=
  if t.kind == .eof then throw .eof else throw (.unexpected t)

def expectSym (s : String) : P Token := do
  let t ← peek
  if t.isSym s then advance else unexpected t

def expectKw (s : String) : P Token := do
  let t ← peek
  if t.isKw s then advance else unexpected t

def expectIdent : P Token := do
  let t ← peek
  if t.kind == .ident then advance else unexpected t

/-- Undefined-identifier check for a variable use (called after the next token was peeked). -/
def checkVar (id : Token) : P Unit := do
  let st ← get
  let ctx ← read
  if st.scopes.any (·.contains id.text) || ctx.globals.contains id.text ||
     predefinedVariables.contains id.text then pure ()
  else throw (.undefined id)

/-- Undefined-identifier check for a function call `ID '('`. -/
def checkFunc (id : Token) : P Unit := do
  let st ← get
  let ctx ← read
  if ctx.funcs.contains id.text || systemFunctions.contains id.text ||
     (ctx.level ≥ 4 && st.curFunc == some id.text) then pure ()
  else throw (.undefined id)

def declareLocal (x : String) : P Unit :=
  modify fun st => match st.scopes with
    | s :: rest => { st with scopes := (x :: s) :: rest }
    | [] => st

def pushScope : P Unit := modify fun st => { st with scopes := [] :: st.scopes }
def popScope : P Unit := modify fun st => { st with scopes := st.scopes.drop 1 }

def isSign (t : Token) : Bool := t.isSym "+" || t.isSym "-" || t.isSym "!"
def isPPMM (t : Token) : Bool := t.isSym "++" || t.isSym "--"
def isAssignOp (t : Token) : Bool :=
  ["=", "*=", "/=", "%=", "+=", "-="].any t.isSym
def isTypeKw (t : Token) : Bool := t.kind == .kw && typeWords.contains t.text

/-- Binary operator levels, lowest precedence first (Grammar p.2 precedence table and the
    `maybe_*` / `rest_of_maybe_*` rules of p.4–5). -/
def binOps : Nat → List String
  | 0 => ["||"]
  | 1 => ["&&"]
  | 2 => ["|"]
  | 3 => ["^"]
  | 4 => ["&"]
  | 5 => ["==", "!="]
  | 6 => ["<", ">", "<=", ">="]
  | 7 => ["<<", ">>"]
  | 8 => ["+", "-"]
  | 9 => ["*", "/", "%"]
  | _ => []

def unaryLevel : Nat := 10

mutual
  /-- `expression : basic_expression { ',' basic_expression }` -/
  partial def expression : P Expr := do
    let e ← basicExpression
    let es ← commaRest [e]
    pure (if es.length == 1 then e else .comma es)

  partial def commaRest (acc : List Expr) : P (List Expr) := do
    let t ← peek
    if t.isSym "," then
      discard advance
      let e ← basicExpression
      commaRest (acc ++ [e])
    else pure acc

  /-- `basic_expression` (Grammar p.3) -/
  partial def basicExpression : P Expr := do
    let t ← peek
    if t.kind == .ident then
      discard advance
      restOfIdentifierStartedBasicExp t
    else if isPPMM t then
      discard advance
      let id ← expectIdent
      restOfPPMMIdentifierStartedBasicExp t.text id
    else if isSign t then
      let e ← signedSequence
      romceAndRomloe e
    else if t.isConst then
      discard advance
      romceAndRomloe (.const t)
    else if t.isSym "(" then
      discard advance
      let e ← expression
      discard (expectSym ")")
      romceAndRomloe (.paren e)
    else unexpected t

  /-- `[ '[' expression ']' ]` after a (checked) variable identifier -/
  partial def optIndex (id : Token) : P Expr := do
    let n ← peek
    if n.isSym "[" then
      discard advance
      let e ← expression
      discard (expectSym "]")
      pure (.index id e)
    else pure (.var id)

  /-- `'(' [ actual_parameter_list ] ')'` after a (checked) function identifier -/
  partial def callArgs (id : Token) : P Expr := do
    discard (expectSym "(")
    let n ← peek
    if n.isSym ")" then
      discard advance
      pure (.call id [])
    else
      let a ← basicExpression
      let as ← actualRest [a]
      discard (expectSym ")")
      pure (.call id as)

  /-- `actual_parameter_list : basic_expression { ',' basic_expression }` -/
  partial def actualRest (acc : List Expr) : P (List Expr) := do
    let t ← peek
    if t.isSym "," then
      discard advance
      let e ← basicExpression
      actualRest (acc ++ [e])
    else pure acc

  /-- `rest_of_Identifier_started_basic_exp` (Grammar p.3) -/
  partial def restOfIdentifierStartedBasicExp (id : Token) : P Expr := do
    let n ← peek
    if n.isSym "(" then
      checkFunc id
      let c ← callArgs id
      romceAndRomloe c
    else
      checkVar id
      let target ← optIndex id
      let n2 ← peek
      if isAssignOp n2 then
        discard advance
        let rhs ← basicExpression
        pure (.assign n2.text target rhs)
      else if isPPMM n2 then
        discard advance
        let e ← romceAndRomloe (.postIncDec n2.text target true)
        pure (.deferScope e)
      else romceAndRomloe target

  /-- `rest_of_PPMM_Identifier_started_basic_exp : [ '[' expression ']' ] romce_and_romloe` -/
  partial def restOfPPMMIdentifierStartedBasicExp (op : String) (id : Token) : P Expr := do
    discard peek
    checkVar id
    let target ← optIndex id
    romceAndRomloe (.preIncDec op target)

  /-- `sign { sign } signed_unary_exp` -/
  partial def signedSequence : P Expr := do
    let s ← advance
    let n ← peek
    if isSign n then
      let e ← signedSequence
      pure (.sign s.text e)
    else
      let e ← signedUnaryExp
      pure (.sign s.text e)

  /-- `signed_unary_exp : Identifier [ '(' [ actual_parameter_list ] ')' | '[' expression ']' ]
       | Constant | '(' expression ')'` -/
  partial def signedUnaryExp : P Expr := do
    let t ← peek
    if t.kind == .ident then
      discard advance
      let n ← peek
      if n.isSym "(" then
        checkFunc t
        callArgs t
      else
        checkVar t
        optIndex t
    else if t.isConst then
      discard advance
      pure (.const t)
    else if t.isSym "(" then
      discard advance
      let e ← expression
      discard (expectSym ")")
      pure (.paren e)
    else unexpected t

  /-- `unary_exp : sign { sign } signed_unary_exp | unsigned_unary_exp
                 | ( PP | MM ) Identifier [ '[' expression ']' ]` -/
  partial def unaryExp : P Expr := do
    let t ← peek
    if isSign t then signedSequence
    else if isPPMM t then
      discard advance
      let id ← expectIdent
      discard peek
      checkVar id
      let target ← optIndex id
      pure (.preIncDec t.text target)
    else if t.kind == .ident then
      -- unsigned_unary_exp
      discard advance
      let n ← peek
      if n.isSym "(" then
        checkFunc t
        callArgs t
      else
        checkVar t
        let target ← optIndex t
        let n2 ← peek
        if isPPMM n2 then
          discard advance
          pure (.postIncDec n2.text target false)
        else pure target
    else if t.isConst then
      discard advance
      pure (.const t)
    else if t.isSym "(" then
      discard advance
      let e ← expression
      discard (expectSym ")")
      pure (.paren e)
    else unexpected t

  /-- The `maybe_*_exp` / `rest_of_maybe_*_exp` chain (Grammar p.4–5) at precedence level `k`.
      With `lhs = some e`, `e` is the already parsed first unary operand (the `rest_of_*` rules);
      with `lhs = none` the first operand is parsed here (the `maybe_*` rules). -/
  partial def binLevel (k : Nat) (lhs : Option Expr) : P Expr := do
    if k ≥ unaryLevel then
      match lhs with
      | some e => pure e
      | none => unaryExp
    else
      let first ← binLevel (k + 1) lhs
      binLoop k first

  partial def binLoop (k : Nat) (acc : Expr) : P Expr := do
    let t ← peek
    if t.kind == .sym && (binOps k).contains t.text then
      discard advance
      let r ← binLevel (k + 1) none
      binLoop k (.binary t.text acc r)
    else pure acc

  /-- `romce_and_romloe : rest_of_maybe_logical_OR_exp [ '?' basic_expression ':' basic_expression ]` -/
  partial def romceAndRomloe (lhs : Expr) : P Expr := do
    let e ← binLevel 0 (some lhs)
    let t ← peek
    if t.isSym "?" then
      discard advance
      let a ← basicExpression
      discard (expectSym ":")
      let b ← basicExpression
      pure (.cond e a b)
    else pure e
end

/-- `'[' Constant ']'` of declarators and formal parameters. -/
def optArraySize : P (Option Token) := do
  let t ← peek
  if t.isSym "[" then
    discard advance
    let c ← peek
    if c.isConst then
      discard advance
      discard (expectSym "]")
      pure (some c)
    else unexpected c
  else pure none

/-- `rest_of_declarators : [ '[' Constant ']' ] { ',' Identifier [ '[' Constant ']' ] } ';'`
    (`first` is the already consumed first identifier). -/
partial def restOfDeclarators (first : Token) (local_ : Bool) : P (List Declarator) := do
  let sz ← optArraySize
  if local_ then declareLocal first.text
  let rec more (acc : List Declarator) : P (List Declarator) := do
    let t ← peek
    if t.isSym "," then
      discard advance
      let id ← expectIdent
      let sz ← optArraySize
      if local_ then declareLocal id.text
      more (acc ++ [{ name := id.text, size := sz }])
    else
      discard (expectSym ";")
      pure acc
  more [{ name := first.text, size := sz }]

mutual
  /-- `statement` (Grammar p.3) -/
  partial def statement : P Stmt := do
    let t ← peek
    if t.isSym ";" then
      discard advance
      pure .null
    else if t.isKw "return" then
      discard advance
      let n ← peek
      if n.isSym ";" then
        discard advance
        pure (.ret none)
      else
        let e ← expression
        discard (expectSym ";")
        pure (.ret (some e))
    else if t.isSym "{" then compoundStatement
    else if t.isKw "if" then
      discard advance
      discard (expectSym "(")
      let c ← expression
      discard (expectSym ")")
      let s ← statement
      let n ← peek
      if n.isKw "else" then
        discard advance
        let e ← statement
        pure (.ifS c s (some e))
      else pure (.ifS c s none)
    else if t.isKw "while" then
      discard advance
      discard (expectSym "(")
      let c ← expression
      discard (expectSym ")")
      let s ← statement
      pure (.whileS c s)
    else if t.isKw "do" then
      discard advance
      let s ← statement
      discard (expectKw "while")
      discard (expectSym "(")
      let c ← expression
      discard (expectSym ")")
      discard (expectSym ";")
      pure (.doS s c)
    else
      let e ← expression
      discard (expectSym ";")
      pure (.expr e)

  /-- `compound_statement : '{' { declaration | statement } '}'` -/
  partial def compoundStatement : P Stmt := do
    discard (expectSym "{")
    pushScope
    let items ← compoundItems []
    popScope
    pure (.block items)

  partial def compoundItems (acc : List Stmt) : P (List Stmt) := do
    let t ← peek
    if t.isSym "}" then
      discard advance
      pure acc
    else if isTypeKw t then
      let d ← declaration
      compoundItems (acc ++ [.decl d])
    else
      let s ← statement
      compoundItems (acc ++ [s])

  /-- `declaration : type_specifier Identifier rest_of_declarators` -/
  partial def declaration : P Decl := do
    let t ← advance
    let ty := (BaseType.ofWord t.text).getD .int
    let id ← expectIdent
    let ds ← restOfDeclarators id true
    pure { ty, decls := ds }
end

/-- `formal_parameter_list` (Grammar p.3); the parameters are declared in the current scope. -/
partial def formalParameterList : P (List Param) := do
  let one : P Param := do
    let t ← peek
    if !isTypeKw t then unexpected t
    discard advance
    let ty := (BaseType.ofWord t.text).getD .int
    let n ← peek
    let byRef ← if n.isSym "&" then (do discard advance; pure true) else pure false
    let id ← expectIdent
    let sz ← optArraySize
    declareLocal id.text
    pure { ty, byRef, name := id.text, size := sz }
  let rec more (acc : List Param) : P (List Param) := do
    let t ← peek
    if t.isSym "," then
      discard advance
      let p ← one
      more (acc ++ [p])
    else pure acc
  let p ← one
  more [p]

/-- `function_definition_without_ID : '(' [ VOID | formal_parameter_list ] ')' compound_statement` -/
def functionDefinitionWithoutID (ret : Option BaseType) (id : Token) : P FuncDef := do
  discard (expectSym "(")
  modify fun st => { st with scopes := [[]], curFunc := some id.text }
  let t ← peek
  let (voidParams, params) ← if t.isKw "void" then (do discard advance; pure (true, []))
    else if isTypeKw t then (do let ps ← formalParameterList; pure (false, ps))
    else pure (false, [])
  discard (expectSym ")")
  let body ← compoundStatement
  modify fun st => { st with scopes := [], curFunc := none }
  match body with
  | .block items => pure { ret, name := id.text, voidParams, params, body := items }
  | _ => pure { ret, name := id.text, voidParams, params, body := [] }

/-- `definition : VOID Identifier function_definition_without_ID
                | type_specifier Identifier function_definition_or_declarators` -/
def definition : P UserInput := do
  let t ← advance
  let id ← expectIdent
  if t.isKw "void" then
    pure (.funcDef (← functionDefinitionWithoutID none id))
  else
    let ty := (BaseType.ofWord t.text).getD .int
    let n ← peek
    if n.isSym "(" then pure (.funcDef (← functionDefinitionWithoutID (some ty) id))
    else pure (.varDef { ty, decls := ← restOfDeclarators id false })

/-- One unit of `user_input : ( definition | statement ) { definition | statement }`. -/
def userInput : P UserInput := do
  let t ← peek
  if t.kind == .eof then throw .eof
  if isTypeKw t || t.isKw "void" then definition
  else pure (.stmt (← statement))

end OurC.Lang
