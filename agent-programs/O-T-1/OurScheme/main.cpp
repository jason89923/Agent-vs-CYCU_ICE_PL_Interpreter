#define PROJECT 4

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ===================== Nodes =====================

enum NodeType {
  NT_INT, NT_FLOAT, NT_STRING, NT_SYMBOL, NT_NIL, NT_T, NT_CONS, NT_PROC, NT_ERROBJ, NT_INFO
};

class Node {
public:
  virtual ~Node() {}
  virtual NodeType Type() const = 0;
  bool IsAtom() const { return Type() != NT_CONS; }
  virtual string AtomText() const { return ""; }
};

class IntNode : public Node {
public:
  int value;
  explicit IntNode( int v ) : value( v ) {}
  NodeType Type() const { return NT_INT; }
  string AtomText() const {
    char buf[64];
    sprintf( buf, "%d", value );
    return buf;
  }
};

class FloatNode : public Node {
public:
  double value;
  explicit FloatNode( double v ) : value( v ) {}
  NodeType Type() const { return NT_FLOAT; }
  string AtomText() const {
    char buf[512];
    snprintf( buf, sizeof( buf ), "%.3f", value );
    return buf;
  }
};

class StringNode : public Node {
public:
  string value;
  explicit StringNode( const string &v ) : value( v ) {}
  NodeType Type() const { return NT_STRING; }
  string AtomText() const { return "\"" + value + "\""; }
};

class SymbolNode : public Node {
public:
  string name;
  explicit SymbolNode( const string &n ) : name( n ) {}
  NodeType Type() const { return NT_SYMBOL; }
  string AtomText() const { return name; }
};

class NilNode : public Node {
public:
  NodeType Type() const { return NT_NIL; }
  string AtomText() const { return "nil"; }
  static NilNode *Get() {
    static NilNode inst;
    return &inst;
  }
};

class TNode : public Node {
public:
  NodeType Type() const { return NT_T; }
  string AtomText() const { return "#t"; }
  static TNode *Get() {
    static TNode inst;
    return &inst;
  }
};

class ConsNode : public Node {
public:
  Node *car;
  Node *cdr;
  ConsNode( Node *a, Node *d ) : car( a ), cdr( d ) {}
  NodeType Type() const { return NT_CONS; }
};

class ErrorObjNode : public Node {
public:
  string message;
  explicit ErrorObjNode( const string &m ) : message( m ) {}
  NodeType Type() const { return NT_ERROBJ; }
  string AtomText() const { return "\"" + message + "\""; }
};

class InfoNode : public Node {
public:
  string text;
  explicit InfoNode( const string &t ) : text( t ) {}
  NodeType Type() const { return NT_INFO; }
  string AtomText() const { return text; }
};

class Environment;

class ProcNode : public Node {
public:
  string name;
  explicit ProcNode( const string &n ) : name( n ) {}
  NodeType Type() const { return NT_PROC; }
  string AtomText() const { return "#<procedure " + name + ">"; }
  virtual bool IsPrimitive() const = 0;
};

enum PrimId {
  P_CONS, P_LIST, P_QUOTE, P_DEFINE, P_CAR, P_CDR, P_ATOMQ, P_PAIRQ, P_LISTQ, P_NULLQ,
  P_INTEGERQ, P_REALQ, P_NUMBERQ, P_STRINGQ, P_BOOLEANQ, P_SYMBOLQ, P_ADD, P_SUB, P_MUL,
  P_DIV, P_NOT, P_AND, P_OR, P_GT, P_GE, P_LT, P_LE, P_EQ, P_STRAPPEND, P_STRGT, P_STRLT,
  P_STREQ, P_EQVQ, P_EQUALQ, P_BEGIN, P_IF, P_COND, P_CLEANENV, P_EXIT, P_LET, P_LAMBDA,
  P_VERBOSE, P_VERBOSEQ, P_CREATEERR, P_ERROBJQ, P_READ, P_WRITE, P_DISPLAYSTR, P_NEWLINE,
  P_EVAL, P_SET, P_SYM2STR, P_NUM2STR
};

class PrimitiveProc : public ProcNode {
public:
  PrimId id;
  int minArgs;
  int maxArgs; // -1 : unlimited
  bool special;
  PrimitiveProc( const string &n, PrimId i, int mn, int mx, bool sp )
    : ProcNode( n ), id( i ), minArgs( mn ), maxArgs( mx ), special( sp ) {}
  bool IsPrimitive() const { return true; }
};

class LambdaProc : public ProcNode {
public:
  vector<string> params;
  vector<Node *> body;
  Environment *closure;
  LambdaProc( const string &n, const vector<string> &p, const vector<Node *> &b, Environment *env )
    : ProcNode( n ), params( p ), body( b ), closure( env ) {}
  bool IsPrimitive() const { return false; }
};

// ===================== Printer =====================

class Printer {
public:
  static string ToString( Node *node ) {
    string out;
    Print( node, 0, false, out );
    return out;
  }

private:
  static void Indent( int level, string &out ) { out.append( level * 2, ' ' ); }

  static void Print( Node *node, int level, bool indentFirst, string &out ) {
    if ( indentFirst ) Indent( level, out );
    if ( node->IsAtom() ) {
      out += node->AtomText();
      out += "\n";
      return;
    }
    out += "( ";
    ConsNode *c = static_cast<ConsNode *>( node );
    Print( c->car, level + 1, false, out );
    Node *rest = c->cdr;
    while ( rest->Type() == NT_CONS ) {
      ConsNode *rc = static_cast<ConsNode *>( rest );
      Print( rc->car, level + 1, true, out );
      rest = rc->cdr;
    }
    if ( rest->Type() != NT_NIL ) {
      Indent( level + 1, out );
      out += ".\n";
      Print( rest, level + 1, true, out );
    }
    Indent( level, out );
    out += ")\n";
  }
};

// ===================== Errors =====================

class SchemeError {
public:
  virtual ~SchemeError() {}
  virtual string Message() const = 0;
};

class SimpleError : public SchemeError {
public:
  string text;
  explicit SimpleError( const string &t ) : text( t ) {}
  string Message() const { return text + "\n"; }
};

class NodeError : public SchemeError {
public:
  string header;
  Node *node;
  NodeError( const string &h, Node *n ) : header( h ), node( n ) {}
  string Message() const { return header + " : " + Printer::ToString( node ); }
};

class ExitSignal {};

class EofSignal {};

class SyntaxError {
public:
  string text;
  explicit SyntaxError( const string &t ) : text( t ) {}
};

// ===================== Lexer / Reader =====================

enum TokenType { TK_LP, TK_RP, TK_DOT, TK_QUOTE, TK_STRING, TK_INT, TK_FLOAT, TK_NIL, TK_T, TK_SYMBOL, TK_EOF };

class Token {
public:
  TokenType type;
  string text;
  string value; // processed string value
  int line;
  int col;
  Token() : type( TK_EOF ), line( 0 ), col( 0 ) {}
};

class CharStream {
public:
  CharStream() : pos_( 0 ), line_( 1 ), col_( 0 ) {}

  void Load( istream &in ) {
    stringstream ss;
    ss << in.rdbuf();
    string raw = ss.str();
    data_.reserve( raw.size() );
    for ( size_t i = 0; i < raw.size(); i++ )
      if ( raw[i] != '\r' ) data_ += raw[i];
  }

  int Peek() const { return pos_ < data_.size() ? ( unsigned char ) data_[pos_] : EOF; }

  int Get() {
    if ( pos_ >= data_.size() ) return EOF;
    int c = ( unsigned char ) data_[pos_++];
    if ( c == '\n' ) {
      line_++;
      col_ = 0;
    } else {
      col_++;
    }
    return c;
  }

  void ResetLineCol() {
    line_ = 1;
    col_ = 0;
  }

  int Line() const { return line_; }
  int Col() const { return col_; }

  void SkipLine() {
    while ( true ) {
      int c = Get();
      if ( c == EOF || c == '\n' ) break;
    }
  }

private:
  string data_;
  size_t pos_;
  int line_;
  int col_;
};

class Lexer {
public:
  explicit Lexer( CharStream &cs ) : cs_( cs ), hasPeek_( false ) {}

  Token Next() {
    if ( hasPeek_ ) {
      hasPeek_ = false;
      return peek_;
    }
    return Scan();
  }

  Token Peek() {
    if ( !hasPeek_ ) {
      peek_ = Scan();
      hasPeek_ = true;
    }
    return peek_;
  }

  void ClearPeek() { hasPeek_ = false; }

  static bool IsSeparator( int c ) {
    return c == EOF || c == ' ' || c == '\t' || c == '\n' || c == '(' || c == ')' || c == '\'' ||
           c == '"' || c == ';';
  }

  static bool IsIntText( const string &s ) {
    size_t i = 0;
    if ( i < s.size() && ( s[i] == '+' || s[i] == '-' ) ) i++;
    if ( i >= s.size() ) return false;
    for ( ; i < s.size(); i++ )
      if ( !isdigit( ( unsigned char ) s[i] ) ) return false;
    return true;
  }

  static bool IsFloatText( const string &s ) {
    size_t i = 0;
    if ( i < s.size() && ( s[i] == '+' || s[i] == '-' ) ) i++;
    int digits = 0, dots = 0;
    for ( ; i < s.size(); i++ ) {
      if ( isdigit( ( unsigned char ) s[i] ) ) digits++;
      else if ( s[i] == '.' ) dots++;
      else return false;
    }
    return digits > 0 && dots == 1;
  }

private:
  CharStream &cs_;
  bool hasPeek_;
  Token peek_;

  Token Scan() {
    while ( true ) {
      int c = cs_.Peek();
      if ( c == EOF ) {
        Token t;
        t.type = TK_EOF;
        return t;
      }
      if ( c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' ) {
        cs_.Get();
      } else if ( c == ';' ) {
        while ( cs_.Peek() != EOF && cs_.Peek() != '\n' ) cs_.Get();
      } else {
        break;
      }
    }

    Token t;
    t.line = cs_.Line();
    int c = cs_.Get();
    t.col = cs_.Col();
    t.text = string( 1, ( char ) c );
    if ( c == '(' ) t.type = TK_LP;
    else if ( c == ')' ) t.type = TK_RP;
    else if ( c == '\'' ) t.type = TK_QUOTE;
    else if ( c == '"' ) ScanString( t );
    else {
      while ( !IsSeparator( cs_.Peek() ) ) t.text += ( char ) cs_.Get();
      Classify( t );
    }
    return t;
  }

  void ScanString( Token &t ) {
    t.type = TK_STRING;
    string val;
    while ( true ) {
      int c = cs_.Peek();
      if ( c == EOF || c == '\n' ) {
        char buf[200];
        sprintf( buf, "ERROR (no closing quote) : END-OF-LINE encountered at Line %d Column %d",
                 cs_.Line(), cs_.Col() + 1 );
        throw SyntaxError( buf );
      }
      cs_.Get();
      t.text += ( char ) c;
      if ( c == '"' ) break;
      if ( c == '\\' ) {
        int n = cs_.Peek();
        if ( n == '"' || n == '\\' || n == 'n' || n == 't' ) {
          cs_.Get();
          t.text += ( char ) n;
          if ( n == 'n' ) val += '\n';
          else if ( n == 't' ) val += '\t';
          else val += ( char ) n;
        } else {
          val += '\\';
        }
      } else {
        val += ( char ) c;
      }
    }
    t.value = val;
  }

  void Classify( Token &t ) {
    const string &s = t.text;
    if ( s == "." ) t.type = TK_DOT;
    else if ( IsIntText( s ) ) t.type = TK_INT;
    else if ( IsFloatText( s ) ) t.type = TK_FLOAT;
    else if ( s == "nil" || s == "#f" ) t.type = TK_NIL;
    else if ( s == "t" || s == "#t" ) t.type = TK_T;
    else t.type = TK_SYMBOL;
  }
};

class Reader {
public:
  Reader() : lexer_( cs_ ) {}

  void Load( istream &in ) { cs_.Load( in ); }

  // Skip the first line (test number).
  void SkipFirstLine() {
    cs_.SkipLine();
    cs_.ResetLineCol();
  }

  Node *ReadSexp() {
    Token t = lexer_.Next();
    if ( t.type == TK_EOF ) throw EofSignal();
    return Parse( t );
  }

  void AfterSexp() {
    lexer_.ClearPeek();
    cs_.ResetLineCol();
    while ( cs_.Peek() == ' ' || cs_.Peek() == '\t' ) cs_.Get();
    if ( cs_.Peek() == '\n' ) {
      cs_.Get();
      cs_.ResetLineCol();
    } else if ( cs_.Peek() == ';' ) {
      cs_.SkipLine();
      cs_.ResetLineCol();
    }
  }

  void AfterError() {
    lexer_.ClearPeek();
    cs_.SkipLine();
    cs_.ResetLineCol();
  }

private:
  CharStream cs_;
  Lexer lexer_;

  static string Unexpected( const string &what, const Token &t ) {
    char buf[100];
    sprintf( buf, "Line %d Column %d is >>", t.line, t.col );
    return "ERROR (unexpected token) : " + what + " expected when token at " + buf + t.text + "<<";
  }

  Node *MakeAtom( const Token &t ) {
    switch ( t.type ) {
    case TK_INT: return new IntNode( atoi( t.text.c_str() ) );
    case TK_FLOAT: return new FloatNode( atof( t.text.c_str() ) );
    case TK_STRING: return new StringNode( t.value );
    case TK_NIL: return NilNode::Get();
    case TK_T: return TNode::Get();
    default: return new SymbolNode( t.text );
    }
  }

  Node *Parse( const Token &t ) {
    if ( t.type == TK_EOF ) throw EofSignal();
    if ( t.type == TK_RP || t.type == TK_DOT ) throw SyntaxError( Unexpected( "atom or '('", t ) );
    if ( t.type == TK_QUOTE ) {
      Node *inner = Parse( lexer_.Next() );
      return new ConsNode( new SymbolNode( "quote" ), new ConsNode( inner, NilNode::Get() ) );
    }
    if ( t.type != TK_LP ) return MakeAtom( t );

    Token p = lexer_.Peek();
    if ( p.type == TK_RP ) {
      lexer_.Next();
      return NilNode::Get();
    }
    vector<Node *> elems;
    elems.push_back( Parse( lexer_.Next() ) );
    Node *tail = NilNode::Get();
    while ( true ) {
      p = lexer_.Peek();
      if ( p.type == TK_RP ) {
        lexer_.Next();
        break;
      }
      if ( p.type == TK_DOT ) {
        lexer_.Next();
        tail = Parse( lexer_.Next() );
        Token r = lexer_.Next();
        if ( r.type == TK_EOF ) throw EofSignal();
        if ( r.type != TK_RP ) throw SyntaxError( Unexpected( "')'", r ) );
        break;
      }
      elems.push_back( Parse( lexer_.Next() ) );
    }
    Node *result = tail;
    for ( int i = ( int ) elems.size() - 1; i >= 0; i-- ) result = new ConsNode( elems[i], result );
    // ( a . ( b c ) ) style is already a normal list structurally
    return result;
  }
};

// ===================== Environment =====================

class Environment {
public:
  explicit Environment( Environment *parent ) : parent_( parent ) {}

  Node *Find( const string &name ) {
    for ( Environment *e = this; e; e = e->parent_ ) {
      map<string, Node *>::iterator it = e->vars_.find( name );
      if ( it != e->vars_.end() ) return it->second;
    }
    return NULL;
  }

  Environment *FindOwner( const string &name ) {
    for ( Environment *e = this; e; e = e->parent_ )
      if ( e->vars_.count( name ) ) return e;
    return NULL;
  }

  void Bind( const string &name, Node *val ) { vars_[name] = val; }
  void Clear() { vars_.clear(); }

private:
  map<string, Node *> vars_;
  Environment *parent_;
};

// ===================== Evaluator =====================

class Evaluator {
public:
  Evaluator( Reader &reader, string &out ) : reader_( reader ), out_( out ), verbose_( true ) {
    global_ = new Environment( NULL );
    RegisterPrimitives();
  }

  Environment *Global() { return global_; }

  Node *Eval( Node *e, Environment *env, int level ) {
    NodeType tp = e->Type();
    if ( tp == NT_SYMBOL ) {
      SymbolNode *s = static_cast<SymbolNode *>( e );
      Node *v = Lookup( s->name, env );
      if ( !v ) throw SimpleError( "ERROR (unbound symbol) : " + s->name );
      return v;
    }
    if ( tp != NT_CONS ) return e;

    if ( !IsProperList( e ) ) throw NodeError( "ERROR (non-list)", e );
    ConsNode *c = static_cast<ConsNode *>( e );
    Node *head = c->car;
    Node *fn = NULL;
    if ( head->Type() == NT_SYMBOL ) {
      SymbolNode *s = static_cast<SymbolNode *>( head );
      fn = Lookup( s->name, env );
      if ( !fn ) throw SimpleError( "ERROR (unbound symbol) : " + s->name );
      if ( fn->Type() != NT_PROC ) throw NodeError( "ERROR (attempt to apply non-function)", fn );
    } else if ( head->Type() == NT_CONS ) {
      fn = Eval( head, env, level + 1 );
      if ( !fn ) throw NodeError( "ERROR (no return value)", head );
      if ( fn->Type() != NT_PROC ) throw NodeError( "ERROR (attempt to apply non-function)", fn );
    } else {
      throw NodeError( "ERROR (attempt to apply non-function)", head );
    }

    vector<Node *> argExprs = ListToVector( c->cdr );
    return Apply( static_cast<ProcNode *>( fn ), e, argExprs, env, level );
  }

private:
  Reader &reader_;
  string &out_;
  bool verbose_;
  Environment *global_;
  map<string, PrimitiveProc *> prims_;

  void AddPrim( const string &n, PrimId id, int mn, int mx, bool sp ) {
    prims_[n] = new PrimitiveProc( n, id, mn, mx, sp );
  }

  void RegisterPrimitives() {
    AddPrim( "cons", P_CONS, 2, 2, false );
    AddPrim( "list", P_LIST, 0, -1, false );
    AddPrim( "quote", P_QUOTE, 1, 1, true );
    AddPrim( "define", P_DEFINE, 0, -1, true );
    AddPrim( "car", P_CAR, 1, 1, false );
    AddPrim( "cdr", P_CDR, 1, 1, false );
    AddPrim( "atom?", P_ATOMQ, 1, 1, false );
    AddPrim( "pair?", P_PAIRQ, 1, 1, false );
    AddPrim( "list?", P_LISTQ, 1, 1, false );
    AddPrim( "null?", P_NULLQ, 1, 1, false );
    AddPrim( "integer?", P_INTEGERQ, 1, 1, false );
    AddPrim( "real?", P_REALQ, 1, 1, false );
    AddPrim( "number?", P_NUMBERQ, 1, 1, false );
    AddPrim( "string?", P_STRINGQ, 1, 1, false );
    AddPrim( "boolean?", P_BOOLEANQ, 1, 1, false );
    AddPrim( "symbol?", P_SYMBOLQ, 1, 1, false );
    AddPrim( "+", P_ADD, 2, -1, false );
    AddPrim( "-", P_SUB, 2, -1, false );
    AddPrim( "*", P_MUL, 2, -1, false );
    AddPrim( "/", P_DIV, 2, -1, false );
    AddPrim( "not", P_NOT, 1, 1, false );
    AddPrim( "and", P_AND, 2, -1, true );
    AddPrim( "or", P_OR, 2, -1, true );
    AddPrim( ">", P_GT, 2, -1, false );
    AddPrim( ">=", P_GE, 2, -1, false );
    AddPrim( "<", P_LT, 2, -1, false );
    AddPrim( "<=", P_LE, 2, -1, false );
    AddPrim( "=", P_EQ, 2, -1, false );
    AddPrim( "string-append", P_STRAPPEND, 2, -1, false );
    AddPrim( "string>?", P_STRGT, 2, -1, false );
    AddPrim( "string<?", P_STRLT, 2, -1, false );
    AddPrim( "string=?", P_STREQ, 2, -1, false );
    AddPrim( "eqv?", P_EQVQ, 2, 2, false );
    AddPrim( "equal?", P_EQUALQ, 2, 2, false );
    AddPrim( "begin", P_BEGIN, 1, -1, true );
    AddPrim( "if", P_IF, 2, 3, true );
    AddPrim( "cond", P_COND, 0, -1, true );
    AddPrim( "clean-environment", P_CLEANENV, 0, 0, true );
    AddPrim( "exit", P_EXIT, 0, 0, true );
#if PROJECT >= 3
    AddPrim( "let", P_LET, 0, -1, true );
    AddPrim( "lambda", P_LAMBDA, 0, -1, true );
    AddPrim( "verbose", P_VERBOSE, 1, 1, false );
    AddPrim( "verbose?", P_VERBOSEQ, 0, 0, false );
#endif
#if PROJECT >= 4
    AddPrim( "create-error-object", P_CREATEERR, 1, 1, false );
    AddPrim( "error-object?", P_ERROBJQ, 1, 1, false );
    AddPrim( "read", P_READ, 0, 0, false );
    AddPrim( "write", P_WRITE, 1, 1, false );
    AddPrim( "display-string", P_DISPLAYSTR, 1, 1, false );
    AddPrim( "newline", P_NEWLINE, 0, 0, false );
    AddPrim( "eval", P_EVAL, 1, 1, false );
    AddPrim( "set!", P_SET, 0, -1, true );
    AddPrim( "symbol->string", P_SYM2STR, 1, 1, false );
    AddPrim( "number->string", P_NUM2STR, 1, 1, false );
#endif
  }

  Node *Announce( const string &text ) {
    if ( !text.empty() ) out_ += text + "\n";
    return new InfoNode( "" );
  }

  bool IsPrimName( const string &n ) const { return prims_.count( n ) > 0; }

  Node *Lookup( const string &name, Environment *env ) {
    Node *v = env->Find( name );
    if ( v ) return v;
    map<string, PrimitiveProc *>::iterator it = prims_.find( name );
    if ( it != prims_.end() ) return it->second;
    return NULL;
  }

  static bool IsProperList( Node *n ) {
    while ( n->Type() == NT_CONS ) n = static_cast<ConsNode *>( n )->cdr;
    return n->Type() == NT_NIL;
  }

  static vector<Node *> ListToVector( Node *n ) {
    vector<Node *> v;
    while ( n->Type() == NT_CONS ) {
      v.push_back( static_cast<ConsNode *>( n )->car );
      n = static_cast<ConsNode *>( n )->cdr;
    }
    return v;
  }

  static Node *Bool( bool b ) {
    if ( b ) return TNode::Get();
    return NilNode::Get();
  }

  static bool IsTrue( Node *n ) { return n->Type() != NT_NIL; }

  static bool IsNumber( Node *n ) { return n->Type() == NT_INT || n->Type() == NT_FLOAT; }

  static double NumVal( Node *n ) {
    if ( n->Type() == NT_INT ) return static_cast<IntNode *>( n )->value;
    return static_cast<FloatNode *>( n )->value;
  }

  static bool IsSymbolNamed( Node *n, const char *name ) {
    return n->Type() == NT_SYMBOL && static_cast<SymbolNode *>( n )->name == name;
  }

  Node *EvalArg( Node *argExpr, Environment *env, int level ) {
    Node *v = Eval( argExpr, env, level + 1 );
    if ( !v ) throw NodeError( PROJECT >= 3 ? "ERROR (unbound parameter)" : "ERROR (no return value)", argExpr );
    return v;
  }

  Node *EvalTest( Node *expr, Environment *env, int level ) {
    Node *v = Eval( expr, env, level + 1 );
    if ( !v ) throw NodeError( PROJECT >= 3 ? "ERROR (unbound test-condition)" : "ERROR (no return value)", expr );
    return v;
  }

  Node *EvalCond( Node *expr, Environment *env, int level ) {
    Node *v = Eval( expr, env, level + 1 );
    if ( !v ) throw NodeError( PROJECT >= 3 ? "ERROR (unbound condition)" : "ERROR (no return value)", expr );
    return v;
  }

  void ThrowArgCount( const string &name ) {
    throw SimpleError( "ERROR (incorrect number of arguments) : " + name );
  }

  void ThrowArgType( const string &name, Node *v ) {
    throw NodeError( "ERROR (" + name + " with incorrect argument type)", v );
  }

  Node *Apply( ProcNode *fn, Node *whole, const vector<Node *> &argExprs, Environment *env, int level ) {
    int n = ( int ) argExprs.size();
    if ( fn->IsPrimitive() ) {
      PrimitiveProc *p = static_cast<PrimitiveProc *>( fn );
      if ( p->special ) return ApplySpecial( p, whole, argExprs, env, level );
      if ( n < p->minArgs || ( p->maxArgs >= 0 && n > p->maxArgs ) ) ThrowArgCount( p->name );
      vector<Node *> args;
      for ( int i = 0; i < n; i++ ) args.push_back( EvalArg( argExprs[i], env, level ) );
      return ApplyPrimitive( p, args, level );
    }
    LambdaProc *lp = static_cast<LambdaProc *>( fn );
    if ( n != ( int ) lp->params.size() ) ThrowArgCount( lp->name );
    vector<Node *> args;
    for ( int i = 0; i < n; i++ ) args.push_back( EvalArg( argExprs[i], env, level ) );
    return CallLambda( lp, args, env, level );
  }

  Node *CallLambda( LambdaProc *lp, const vector<Node *> &args, Environment *caller, int level ) {
    Environment *local = new Environment( global_ );
    ( void ) caller;
    for ( size_t i = 0; i < args.size(); i++ ) local->Bind( lp->params[i], args[i] );
    Node *result = NULL;
    for ( size_t i = 0; i < lp->body.size(); i++ ) result = Eval( lp->body[i], local, level + 1 );
    return result;
  }

  // ---------- special forms ----------

  Node *ApplySpecial( PrimitiveProc *p, Node *whole, const vector<Node *> &a, Environment *env, int level ) {
    int n = ( int ) a.size();
    switch ( p->id ) {
    case P_QUOTE:
      if ( n != 1 ) ThrowArgCount( p->name );
      return a[0];
    case P_DEFINE: return DoDefine( whole, a, env, level );
    case P_CLEANENV:
      if ( level != 0 ) throw SimpleError( "ERROR (level of CLEAN-ENVIRONMENT)" );
      if ( n != 0 ) ThrowArgCount( p->name );
      global_->Clear();
      return Announce( verbose_ ? "environment cleaned" : "" );
    case P_EXIT:
      if ( level != 0 ) throw SimpleError( "ERROR (level of EXIT)" );
      if ( n != 0 ) ThrowArgCount( p->name );
      throw ExitSignal();
    case P_AND:
    case P_OR: {
      if ( n < 2 ) ThrowArgCount( p->name );
      Node *v = NULL;
      for ( int i = 0; i < n; i++ ) {
        v = EvalCond( a[i], env, level );
        if ( p->id == P_AND && !IsTrue( v ) ) return v;
        if ( p->id == P_OR && IsTrue( v ) ) return v;
      }
      return v;
    }
    case P_BEGIN: {
      if ( n < 1 ) ThrowArgCount( p->name );
      Node *v = NULL;
      for ( int i = 0; i < n; i++ ) v = Eval( a[i], env, level + 1 );
      return v;
    }
    case P_IF: {
      if ( n < 2 || n > 3 ) ThrowArgCount( p->name );
      Node *t = EvalTest( a[0], env, level );
      if ( IsTrue( t ) ) return Eval( a[1], env, level + 1 );
      if ( n == 3 ) return Eval( a[2], env, level + 1 );
      return NULL;
    }
    case P_COND: return DoCond( whole, a, env, level );
    case P_LET: return DoLet( whole, a, env, level );
    case P_LAMBDA: return DoLambda( whole, a, env );
    case P_SET: return DoSet( whole, a, env, level );
    default: break;
    }
    return NULL;
  }

  Node *DoDefine( Node *whole, const vector<Node *> &a, Environment *env, int level ) {
    if ( level != 0 ) throw SimpleError( "ERROR (level of DEFINE)" );
    int n = ( int ) a.size();
    if ( n < 2 ) throw NodeError( "ERROR (DEFINE format)", whole );
    if ( a[0]->Type() == NT_SYMBOL ) {
      string name = static_cast<SymbolNode *>( a[0] )->name;
      if ( n != 2 || IsPrimName( name ) ) throw NodeError( "ERROR (DEFINE format)", whole );
      Node *v = Eval( a[1], env, level + 1 );
      if ( !v ) throw NodeError( "ERROR (no return value)", a[1] );
      global_->Bind( name, v );
      return Announce( verbose_ ? name + " defined" : "" );
    }
#if PROJECT >= 3
    if ( a[0]->Type() == NT_CONS && IsProperList( a[0] ) ) {
      vector<Node *> sig = ListToVector( a[0] );
      vector<string> params;
      for ( size_t i = 0; i < sig.size(); i++ ) {
        if ( sig[i]->Type() != NT_SYMBOL ) throw NodeError( "ERROR (DEFINE format)", whole );
        if ( i > 0 ) params.push_back( static_cast<SymbolNode *>( sig[i] )->name );
      }
      string name = static_cast<SymbolNode *>( sig[0] )->name;
      if ( IsPrimName( name ) ) throw NodeError( "ERROR (DEFINE format)", whole );
      vector<Node *> body( a.begin() + 1, a.end() );
      global_->Bind( name, new LambdaProc( name, params, body, env ) );
      return Announce( verbose_ ? name + " defined" : "" );
    }
#endif
    throw NodeError( "ERROR (DEFINE format)", whole );
  }

  Node *DoCond( Node *whole, const vector<Node *> &a, Environment *env, int level ) {
    int n = ( int ) a.size();
    if ( n < 1 ) throw NodeError( "ERROR (COND format)", whole );
    for ( int i = 0; i < n; i++ ) {
      if ( a[i]->Type() != NT_CONS || !IsProperList( a[i] ) || ListToVector( a[i] ).size() < 2 )
        throw NodeError( "ERROR (COND format)", whole );
    }
    for ( int i = 0; i < n; i++ ) {
      vector<Node *> cl = ListToVector( a[i] );
      bool ok;
      if ( i == n - 1 && IsSymbolNamed( cl[0], "else" ) ) ok = true;
      else ok = IsTrue( EvalTest( cl[0], env, level ) );
      if ( ok ) {
        Node *v = NULL;
        for ( size_t j = 1; j < cl.size(); j++ ) v = Eval( cl[j], env, level + 1 );
        return v;
      }
    }
    return NULL;
  }

  Node *DoLet( Node *whole, const vector<Node *> &a, Environment *env, int level ) {
    int n = ( int ) a.size();
    if ( n < 2 || !IsProperList( a[0] ) ) throw NodeError( "ERROR (LET format)", whole );
    vector<Node *> binds = ListToVector( a[0] );
    for ( size_t i = 0; i < binds.size(); i++ ) {
      if ( binds[i]->Type() != NT_CONS || !IsProperList( binds[i] ) ) throw NodeError( "ERROR (LET format)", whole );
      vector<Node *> b = ListToVector( binds[i] );
      if ( b.size() != 2 || b[0]->Type() != NT_SYMBOL || IsPrimName( static_cast<SymbolNode *>( b[0] )->name ) )
        throw NodeError( "ERROR (LET format)", whole );
    }
    Environment *local = new Environment( env );
    for ( size_t i = 0; i < binds.size(); i++ ) {
      vector<Node *> b = ListToVector( binds[i] );
      Node *v = Eval( b[1], env, level + 1 );
      if ( !v ) throw NodeError( "ERROR (no return value)", b[1] );
      local->Bind( static_cast<SymbolNode *>( b[0] )->name, v );
    }
    Node *v = NULL;
    for ( int i = 1; i < n; i++ ) v = Eval( a[i], local, level + 1 );
    return v;
  }

  Node *DoLambda( Node *whole, const vector<Node *> &a, Environment *env ) {
    int n = ( int ) a.size();
    if ( n < 2 || !IsProperList( a[0] ) ) throw NodeError( "ERROR (LAMBDA format)", whole );
    vector<Node *> ps = ListToVector( a[0] );
    vector<string> params;
    for ( size_t i = 0; i < ps.size(); i++ ) {
      if ( ps[i]->Type() != NT_SYMBOL ) throw NodeError( "ERROR (LAMBDA format)", whole );
      params.push_back( static_cast<SymbolNode *>( ps[i] )->name );
    }
    vector<Node *> body( a.begin() + 1, a.end() );
    return new LambdaProc( "lambda", params, body, env );
  }

  Node *DoSet( Node *whole, const vector<Node *> &a, Environment *env, int level ) {
    if ( a.size() != 2 || a[0]->Type() != NT_SYMBOL ) throw NodeError( "ERROR (SET! format)", whole );
    string name = static_cast<SymbolNode *>( a[0] )->name;
    Node *v = Eval( a[1], env, level + 1 );
    if ( !v ) throw NodeError( "ERROR (no return value)", a[1] );
    Environment *owner = env->FindOwner( name );
    if ( !owner ) owner = global_;
    owner->Bind( name, v );
    return v;
  }

  // ---------- primitive functions ----------

  Node *ApplyPrimitive( PrimitiveProc *p, const vector<Node *> &args, int level ) {
    int n = ( int ) args.size();
    switch ( p->id ) {
    case P_CONS: return new ConsNode( args[0], args[1] );
    case P_LIST: {
      Node *r = NilNode::Get();
      for ( int i = n - 1; i >= 0; i-- ) r = new ConsNode( args[i], r );
      return r;
    }
    case P_CAR:
      if ( args[0]->Type() != NT_CONS ) ThrowArgType( p->name, args[0] );
      return static_cast<ConsNode *>( args[0] )->car;
    case P_CDR:
      if ( args[0]->Type() != NT_CONS ) ThrowArgType( p->name, args[0] );
      return static_cast<ConsNode *>( args[0] )->cdr;
    case P_ATOMQ: return Bool( args[0]->IsAtom() );
    case P_PAIRQ: return Bool( args[0]->Type() == NT_CONS );
    case P_LISTQ: return Bool( IsProperList( args[0] ) );
    case P_NULLQ: return Bool( args[0]->Type() == NT_NIL );
    case P_INTEGERQ: return Bool( args[0]->Type() == NT_INT );
    case P_REALQ:
    case P_NUMBERQ: return Bool( IsNumber( args[0] ) );
    case P_STRINGQ: return Bool( args[0]->Type() == NT_STRING );
    case P_BOOLEANQ: return Bool( args[0]->Type() == NT_NIL || args[0]->Type() == NT_T );
    case P_SYMBOLQ: return Bool( args[0]->Type() == NT_SYMBOL );
    case P_ADD:
    case P_SUB:
    case P_MUL:
    case P_DIV: return Arith( p, args );
    case P_NOT: return Bool( !IsTrue( args[0] ) );
    case P_GT:
    case P_GE:
    case P_LT:
    case P_LE:
    case P_EQ: return NumCompare( p, args );
    case P_STRAPPEND: {
      string s;
      for ( int i = 0; i < n; i++ ) {
        if ( args[i]->Type() != NT_STRING ) ThrowArgType( p->name, args[i] );
        s += static_cast<StringNode *>( args[i] )->value;
      }
      return new StringNode( s );
    }
    case P_STRGT:
    case P_STRLT:
    case P_STREQ: return StrCompare( p, args );
    case P_EQVQ: return Bool( Eqv( args[0], args[1] ) );
    case P_EQUALQ: return Bool( Equal( args[0], args[1] ) );
    case P_VERBOSE:
      verbose_ = IsTrue( args[0] );
      return Bool( verbose_ );
    case P_VERBOSEQ: return Bool( verbose_ );
    case P_CREATEERR:
      if ( args[0]->Type() != NT_STRING ) ThrowArgType( p->name, args[0] );
      return new ErrorObjNode( static_cast<StringNode *>( args[0] )->value );
    case P_ERROBJQ: return Bool( args[0]->Type() == NT_ERROBJ );
    case P_READ: return DoRead();
    case P_WRITE: {
      string s = Printer::ToString( args[0] );
      if ( !s.empty() && s[s.size() - 1] == '\n' ) s.erase( s.size() - 1 );
      out_ += s;
      return args[0];
    }
    case P_DISPLAYSTR:
      if ( args[0]->Type() == NT_STRING ) out_ += static_cast<StringNode *>( args[0] )->value;
      else if ( args[0]->Type() == NT_ERROBJ ) out_ += static_cast<ErrorObjNode *>( args[0] )->message;
      else ThrowArgType( p->name, args[0] );
      return args[0];
    case P_NEWLINE:
      out_ += "\n";
      return NilNode::Get();
    case P_EVAL: return Eval( args[0], global_, 0 );
    case P_SYM2STR:
      if ( args[0]->Type() != NT_SYMBOL ) ThrowArgType( p->name, args[0] );
      return new StringNode( static_cast<SymbolNode *>( args[0] )->name );
    case P_NUM2STR:
      if ( !IsNumber( args[0] ) ) ThrowArgType( p->name, args[0] );
      return new StringNode( args[0]->AtomText() );
    default: break;
    }
    ( void ) level;
    return NULL;
  }

  Node *DoRead() {
    try {
      Node *n = reader_.ReadSexp();
      reader_.AfterSexp();
      return n;
    } catch ( SyntaxError &e ) {
      reader_.AfterError();
      return new ErrorObjNode( e.text );
    } catch ( EofSignal & ) {
      return new ErrorObjNode( "ERROR (no more input) : END-OF-FILE encountered" );
    }
  }

  Node *Arith( PrimitiveProc *p, const vector<Node *> &args ) {
    bool isFloat = false;
    for ( size_t i = 0; i < args.size(); i++ ) {
      if ( !IsNumber( args[i] ) ) ThrowArgType( p->name, args[i] );
      if ( args[i]->Type() == NT_FLOAT ) isFloat = true;
    }
    if ( isFloat ) {
      double r = NumVal( args[0] );
      for ( size_t i = 1; i < args.size(); i++ ) {
        double v = NumVal( args[i] );
        if ( p->id == P_ADD ) r += v;
        else if ( p->id == P_SUB ) r -= v;
        else if ( p->id == P_MUL ) r *= v;
        else {
          if ( v == 0 ) throw SimpleError( "ERROR (division by zero) : /" );
          r /= v;
        }
      }
      return new FloatNode( r );
    }
    int r = static_cast<IntNode *>( args[0] )->value;
    for ( size_t i = 1; i < args.size(); i++ ) {
      int v = static_cast<IntNode *>( args[i] )->value;
      if ( p->id == P_ADD ) r += v;
      else if ( p->id == P_SUB ) r -= v;
      else if ( p->id == P_MUL ) r *= v;
      else {
        if ( v == 0 ) throw SimpleError( "ERROR (division by zero) : /" );
        r /= v;
      }
    }
    return new IntNode( r );
  }

  Node *NumCompare( PrimitiveProc *p, const vector<Node *> &args ) {
    for ( size_t i = 0; i < args.size(); i++ )
      if ( !IsNumber( args[i] ) ) ThrowArgType( p->name, args[i] );
    bool ok = true;
    for ( size_t i = 0; i + 1 < args.size(); i++ ) {
      double x = NumVal( args[i] ), y = NumVal( args[i + 1] );
      bool r;
      if ( p->id == P_GT ) r = x > y;
      else if ( p->id == P_GE ) r = x >= y;
      else if ( p->id == P_LT ) r = x < y;
      else if ( p->id == P_LE ) r = x <= y;
      else r = x == y;
      if ( !r ) ok = false;
    }
    return Bool( ok );
  }

  Node *StrCompare( PrimitiveProc *p, const vector<Node *> &args ) {
    for ( size_t i = 0; i < args.size(); i++ )
      if ( args[i]->Type() != NT_STRING ) ThrowArgType( p->name, args[i] );
    bool ok = true;
    for ( size_t i = 0; i + 1 < args.size(); i++ ) {
      const string &x = static_cast<StringNode *>( args[i] )->value;
      const string &y = static_cast<StringNode *>( args[i + 1] )->value;
      bool r;
      if ( p->id == P_STRGT ) r = x > y;
      else if ( p->id == P_STRLT ) r = x < y;
      else r = x == y;
      if ( !r ) ok = false;
    }
    return Bool( ok );
  }

  static bool Eqv( Node *x, Node *y ) {
    if ( x == y ) return true;
    if ( x->Type() != y->Type() ) return false;
    switch ( x->Type() ) {
    case NT_INT: return static_cast<IntNode *>( x )->value == static_cast<IntNode *>( y )->value;
    case NT_FLOAT: return static_cast<FloatNode *>( x )->value == static_cast<FloatNode *>( y )->value;
    case NT_SYMBOL: return static_cast<SymbolNode *>( x )->name == static_cast<SymbolNode *>( y )->name;
    case NT_NIL:
    case NT_T: return true;
    default: return false;
    }
  }

  static bool Equal( Node *x, Node *y ) {
    if ( Eqv( x, y ) ) return true;
    if ( x->Type() != y->Type() ) return false;
    if ( x->Type() == NT_STRING ) return static_cast<StringNode *>( x )->value == static_cast<StringNode *>( y )->value;
    if ( x->Type() == NT_CONS ) {
      ConsNode *a = static_cast<ConsNode *>( x ), *b = static_cast<ConsNode *>( y );
      return Equal( a->car, b->car ) && Equal( a->cdr, b->cdr );
    }
    return false;
  }
};

// ===================== Interpreter =====================

class Interpreter {
public:
  Interpreter() : evaluator_( reader_, out_ ) {}

  void Run() {
    reader_.Load( cin );
    reader_.SkipFirstLine();
    out_ += "Welcome to OurScheme!\n\n";
    while ( true ) {
      out_ += "> ";
      Node *expr = NULL;
      try {
        expr = reader_.ReadSexp();
      } catch ( EofSignal & ) {
        out_ += "ERROR (no more input) : END-OF-FILE encountered";
        break;
      } catch ( SyntaxError &e ) {
        out_ += e.text + "\n\n";
        reader_.AfterError();
        Flush();
        continue;
      }
      reader_.AfterSexp();
      if ( IsExitExpr( expr ) && PROJECT == 1 ) break;
      if ( !EvaluateAndPrint( expr ) ) break;
      out_ += "\n";
      Flush();
    }
    out_ += "\nThanks for using OurScheme!";
    Flush();
  }

private:
  Reader reader_;
  string out_;
  Evaluator evaluator_;

  void Flush() {
    fputs( out_.c_str(), stdout );
    out_.clear();
  }

  static bool IsExitExpr( Node *e ) {
    if ( e->Type() != NT_CONS ) return false;
    ConsNode *c = static_cast<ConsNode *>( e );
    return c->car->Type() == NT_SYMBOL && static_cast<SymbolNode *>( c->car )->name == "exit" &&
           c->cdr->Type() == NT_NIL;
  }

  // returns false if exit requested
  bool EvaluateAndPrint( Node *expr ) {
#if PROJECT == 1
    out_ += Printer::ToString( expr );
    return true;
#else
    try {
      Node *v = evaluator_.Eval( expr, evaluator_.Global(), 0 );
      if ( !v ) throw NodeError( "ERROR (no return value)", expr );
      if ( v->Type() == NT_INFO ) {
        string t = static_cast<InfoNode *>( v )->text;
        if ( !t.empty() ) out_ += t + "\n";
      } else {
        out_ += Printer::ToString( v );
      }
    } catch ( SchemeError &e ) {
      out_ += e.Message();
    } catch ( ExitSignal & ) {
      return false;
    }
    return true;
#endif
  }
};

int main() {
  Interpreter interp;
  interp.Run();
  return 0;
}
