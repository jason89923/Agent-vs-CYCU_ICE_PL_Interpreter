import OurC.Lang.Lexer

/-!
# Projects 2–4 — abstract syntax

The abstract syntax mirrors Our-C-Grammar-2016-07-15.md p.3–5.  Tokens are kept where the
pretty printer (ListFunction / ListVariable, OurC-Proj2 p.6–9) must reproduce the source text
exactly (e.g. `1.50`, `.5`, `0023` are printed as written).
-/
namespace OurC.Lang

/-- `type_specifier : INT | CHAR | FLOAT | STRING | BOOL` (Grammar p.3). -/
inductive BaseType where
  | int | char | float | string | bool
  deriving BEq, Repr, Inhabited

def BaseType.name : BaseType → String
  | .int => "int" | .char => "char" | .float => "float" | .string => "string" | .bool => "bool"

def BaseType.ofWord : String → Option BaseType
  | "int" => some .int | "char" => some .char | "float" => some .float
  | "string" => some .string | "bool" => some .bool | _ => none

/-- Expressions.  `paren` records `'(' expression ')'` because it is printed. -/
inductive Expr where
  | const (t : Token)
  | var (id : Token)
  | index (id : Token) (idx : Expr)
  | call (id : Token) (args : List Expr)
  | paren (e : Expr)
  /-- `sign`: one of `+ - !` (Grammar p.4) -/
  | sign (op : String) (e : Expr)
  /-- `( PP | MM ) Identifier [ '[' expression ']' ]` -/
  | preIncDec (op : String) (target : Expr)
  /-- `Identifier [ '[' expression ']' ] ( PP | MM )`.  `deferred` marks the form of
      `rest_of_Identifier_started_basic_exp` (`x++` *starting* a basic expression), whose
      increment takes effect after the rest of that basic expression (see `Eval.lean`). -/
  | postIncDec (op : String) (target : Expr) (deferred : Bool)
  /-- A basic expression that starts with a deferred postfix `++`/`--` (printing-transparent). -/
  | deferScope (e : Expr)
  | binary (op : String) (l r : Expr)
  /-- `assignment_operator : '=' | TE | DE | RE | PE | ME` -/
  | assign (op : String) (target : Expr) (rhs : Expr)
  /-- `... '?' basic_expression ':' basic_expression` -/
  | cond (c t e : Expr)
  /-- `expression : basic_expression { ',' basic_expression }` with at least two members -/
  | comma (es : List Expr)
  deriving Inhabited, Repr

/-- One declarator `Identifier [ '[' Constant ']' ]`. -/
structure Declarator where
  name : String
  /-- the `Constant` token text of the array size, if any -/
  size : Option Token
  deriving Inhabited, Repr

structure Decl where
  ty : BaseType
  decls : List Declarator
  deriving Inhabited, Repr

/-- Statements (Grammar p.3).  Declarations appear only inside compound statements
    (`compound_statement : '{' { declaration | statement } '}'`); they are represented as the
    statement form `decl` for uniformity. -/
inductive Stmt where
  | null
  | expr (e : Expr)
  | ret (e : Option Expr)
  | block (items : List Stmt)
  | decl (d : Decl)
  | ifS (c : Expr) (thenS : Stmt) (elseS : Option Stmt)
  | whileS (c : Expr) (body : Stmt)
  | doS (body : Stmt) (c : Expr)
  deriving Inhabited, Repr

/-- `type_specifier [ '&' ] Identifier [ '[' Constant ']' ]` -/
structure Param where
  ty : BaseType
  byRef : Bool
  name : String
  size : Option Token
  deriving Inhabited, Repr

structure FuncDef where
  /-- `none` = `void` -/
  ret : Option BaseType
  name : String
  /-- the parameter list was written as `( void )` -/
  voidParams : Bool
  params : List Param
  body : List Stmt
  deriving Inhabited, Repr

/-- `user_input : ( definition | statement ) { definition | statement }` — one unit. -/
inductive UserInput where
  | varDef (d : Decl)
  | funcDef (f : FuncDef)
  | stmt (s : Stmt)
  deriving Inhabited

end OurC.Lang
