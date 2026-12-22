#define PROJECT 4

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// =====================================================================
//                     Shared character input
// =====================================================================

class InputBuffer {
public:
  InputBuffer() : pos_( 0 ), line_( 1 ) {}

  void Load( istream &in ) {
    stringstream ss;
    ss << in.rdbuf();
    string raw = ss.str();
    for ( size_t i = 0; i < raw.size(); i++ )
      if ( raw[i] != '\r' ) data_ += raw[i];
  }

  int Peek( int off = 0 ) const {
    return pos_ + off < data_.size() ? ( unsigned char ) data_[pos_ + off] : EOF;
  }

  int Get() {
    if ( pos_ >= data_.size() ) return EOF;
    int c = ( unsigned char ) data_[pos_++];
    if ( c == '\n' ) line_++;
    return c;
  }

  void SkipLine() {
    while ( true ) {
      int c = Get();
      if ( c == EOF || c == '\n' ) break;
    }
  }

  int Line() const { return line_; }
  void SetLine( int l ) { line_ = l; }
  bool AtEof() const { return pos_ >= data_.size(); }

private:
  string data_;
  size_t pos_;
  int line_;
};

#if PROJECT == 1

// =====================================================================
//                     Project 1 : simple calculator
// =====================================================================

enum CalcTokType { CT_IDENT, CT_NUM, CT_OP, CT_QUIT, CT_EOF };

class CalcToken {
public:
  CalcTokType type;
  string text;
  CalcToken() : type( CT_EOF ) {}
  CalcToken( CalcTokType t, const string &s ) : type( t ), text( s ) {}
  bool Is( const char *s ) const { return type == CT_OP && text == s; }
};

class CalcError {
public:
  string message;
  explicit CalcError( const string &m ) : message( m ) {}
};

class CalcLexer {
public:
  explicit CalcLexer( InputBuffer &in ) : in_( in ), has_( false ) {}

  CalcToken Peek() {
    if ( !has_ ) {
      tok_ = Scan();
      has_ = true;
    }
    return tok_;
  }

  CalcToken Next() {
    CalcToken t = Peek();
    has_ = false;
    return t;
  }

  void Reset() { has_ = false; }

private:
  InputBuffer &in_;
  bool has_;
  CalcToken tok_;

  CalcToken Scan() {
    while ( true ) {
      int c = in_.Peek();
      if ( c == EOF ) return CalcToken( CT_EOF, "" );
      if ( isspace( c ) ) {
        in_.Get();
      } else if ( c == '/' && in_.Peek( 1 ) == '/' ) {
        while ( in_.Peek() != EOF && in_.Peek() != '\n' ) in_.Get();
      } else {
        break;
      }
    }
    int c = in_.Peek();
    if ( isalpha( c ) ) {
      string s;
      while ( isalnum( in_.Peek() ) || in_.Peek() == '_' ) s += ( char ) in_.Get();
      return CalcToken( CT_IDENT, s );
    }
    if ( isdigit( c ) || ( c == '.' && isdigit( in_.Peek( 1 ) ) ) ) {
      string s;
      bool dot = false;
      while ( isdigit( in_.Peek() ) || ( in_.Peek() == '.' && !dot ) ) {
        if ( in_.Peek() == '.' ) dot = true;
        s += ( char ) in_.Get();
      }
      return CalcToken( CT_NUM, s );
    }
    string two;
    two += ( char ) c;
    if ( in_.Peek( 1 ) != EOF ) two += ( char ) in_.Peek( 1 );
    if ( two == ":=" || two == "<>" || two == ">=" || two == "<=" ) {
      in_.Get();
      in_.Get();
      return CalcToken( CT_OP, two );
    }
    if ( strchr( "+-*/=<>();", c ) ) {
      in_.Get();
      return CalcToken( CT_OP, string( 1, ( char ) c ) );
    }
    in_.Get();
    throw CalcError( string( "Unrecognized token with first char : '" ) + ( char ) c + "'" );
  }
};

class CalcValue {
public:
  bool isFloat;
  bool isBool;
  double f;
  long long i;
  bool b;
  CalcValue() : isFloat( false ), isBool( false ), f( 0 ), i( 0 ), b( false ) {}
  static CalcValue Int( long long v ) {
    CalcValue r;
    r.i = v;
    return r;
  }
  static CalcValue Float( double v ) {
    CalcValue r;
    r.isFloat = true;
    r.f = v;
    return r;
  }
  static CalcValue Bool( bool v ) {
    CalcValue r;
    r.isBool = true;
    r.b = v;
    return r;
  }
  double AsDouble() const { return isFloat ? f : ( double ) i; }
  string ToString() const {
    if ( isBool ) return b ? "true" : "false";
    char buf[128];
    if ( isFloat ) snprintf( buf, sizeof( buf ), "%.3f", f );
    else snprintf( buf, sizeof( buf ), "%lld", i );
    return buf;
  }
};

class CalcExpr {
public:
  virtual ~CalcExpr() {}
  virtual CalcValue Eval() const = 0;
};

class CalcConst : public CalcExpr {
public:
  CalcValue v;
  explicit CalcConst( const CalcValue &val ) : v( val ) {}
  CalcValue Eval() const { return v; }
};

class CalcBinary : public CalcExpr {
public:
  string op;
  CalcExpr *l, *r;
  CalcBinary( const string &o, CalcExpr *a, CalcExpr *b ) : op( o ), l( a ), r( b ) {}
  CalcValue Eval() const {
    CalcValue a = l->Eval(), b = r->Eval();
    bool fl = a.isFloat || b.isFloat;
    if ( op == "+" || op == "-" || op == "*" || op == "/" ) {
      if ( op == "/" && b.AsDouble() == 0 ) throw CalcError( "Error" );
      if ( fl ) {
        double x = a.AsDouble(), y = b.AsDouble();
        if ( op == "+" ) return CalcValue::Float( x + y );
        if ( op == "-" ) return CalcValue::Float( x - y );
        if ( op == "*" ) return CalcValue::Float( x * y );
        return CalcValue::Float( x / y );
      }
      if ( op == "+" ) return CalcValue::Int( a.i + b.i );
      if ( op == "-" ) return CalcValue::Int( a.i - b.i );
      if ( op == "*" ) return CalcValue::Int( a.i * b.i );
      return CalcValue::Int( a.i / b.i );
    }
    double x = a.AsDouble(), y = b.AsDouble();
    bool eq = fl ? fabs( x - y ) <= 0.0001 : x == y;
    if ( op == "=" ) return CalcValue::Bool( eq );
    if ( op == "<>" ) return CalcValue::Bool( !eq );
    if ( op == ">" ) return CalcValue::Bool( !eq && x > y );
    if ( op == "<" ) return CalcValue::Bool( !eq && x < y );
    if ( op == ">=" ) return CalcValue::Bool( eq || x > y );
    return CalcValue::Bool( eq || x < y );
  }
};

class Calculator {
public:
  Calculator() : lex_( in_ ) {}

  void Run() {
    in_.Load( cin );
    in_.SkipLine();
    string out = "Program starts...\n";
    while ( true ) {
      out += "> ";
      CalcToken t;
      try {
        t = lex_.Peek();
        if ( t.type == CT_EOF ) break;
        if ( t.type == CT_IDENT && t.text == "quit" ) break;
        out += Command() + "\n";
      } catch ( CalcError &e ) {
        out += e.message + "\n";
        lex_.Reset();
        in_.SkipLine();
      }
    }
    out += "Program exits...";
    fputs( out.c_str(), stdout );
  }

private:
  InputBuffer in_;
  CalcLexer lex_;
  map<string, CalcValue> vars_;

  static bool IsBoolOp( const CalcToken &t ) {
    return t.Is( "=" ) || t.Is( "<>" ) || t.Is( ">" ) || t.Is( "<" ) || t.Is( ">=" ) || t.Is( "<=" );
  }

  void Unexpected( const CalcToken &t ) {
    if ( t.type == CT_EOF ) throw CalcError( "Unexpected token : ''" );
    throw CalcError( "Unexpected token : '" + t.text + "'" );
  }

  string Command() {
    CalcToken t = lex_.Peek();
    if ( t.type == CT_IDENT ) {
      lex_.Next();
      CalcToken n = lex_.Peek();
      if ( n.Is( ":=" ) ) {
        lex_.Next();
        CalcExpr *e = ArithExp();
        Expect( ";" );
        CalcValue v = e->Eval();
        vars_[t.text] = v;
        return v.ToString();
      }
      if ( !( n.Is( "+" ) || n.Is( "-" ) || n.Is( "*" ) || n.Is( "/" ) || n.Is( ";" ) || IsBoolOp( n ) ) ) {
        lex_.Next();
        Unexpected( n );
      }
      CalcExpr *first = IdentFactor( t );
      CalcExpr *e = RestOfArith( RestOfTerm( first ) );
      e = MaybeBool( e );
      Expect( ";" );
      return e->Eval().ToString();
    }
    CalcExpr *e = MaybeBool( ArithExp() );
    Expect( ";" );
    return e->Eval().ToString();
  }

  void Expect( const char *s ) {
    CalcToken t = lex_.Next();
    if ( !t.Is( s ) ) Unexpected( t );
  }

  CalcExpr *MaybeBool( CalcExpr *e ) {
    CalcToken t = lex_.Peek();
    if ( IsBoolOp( t ) ) {
      lex_.Next();
      CalcExpr *r = ArithExp();
      return new CalcBinary( t.text, e, r );
    }
    return e;
  }

  CalcExpr *ArithExp() { return RestOfArith( Term() ); }

  CalcExpr *RestOfArith( CalcExpr *e ) {
    while ( true ) {
      CalcToken t = lex_.Peek();
      if ( t.Is( "+" ) || t.Is( "-" ) ) {
        lex_.Next();
        e = new CalcBinary( t.text, e, Term() );
      } else {
        return e;
      }
    }
  }

  CalcExpr *Term() { return RestOfTerm( Factor() ); }

  CalcExpr *RestOfTerm( CalcExpr *e ) {
    while ( true ) {
      CalcToken t = lex_.Peek();
      if ( t.Is( "*" ) || t.Is( "/" ) ) {
        lex_.Next();
        e = new CalcBinary( t.text, e, Factor() );
      } else {
        return e;
      }
    }
  }

  CalcExpr *IdentFactor( const CalcToken &t ) {
    map<string, CalcValue>::iterator it = vars_.find( t.text );
    if ( it == vars_.end() ) throw CalcError( "Undefined identifier : '" + t.text + "'" );
    return new CalcConst( it->second );
  }

  static CalcValue NumValue( const string &s, bool neg ) {
    if ( s.find( '.' ) != string::npos ) {
      double d = atof( s.c_str() );
      return CalcValue::Float( neg ? -d : d );
    }
    long long v = atoll( s.c_str() );
    return CalcValue::Int( neg ? -v : v );
  }

  CalcExpr *Factor() {
    CalcToken t = lex_.Next();
    if ( t.type == CT_IDENT ) return IdentFactor( t );
    if ( t.type == CT_NUM ) return new CalcConst( NumValue( t.text, false ) );
    if ( t.Is( "+" ) || t.Is( "-" ) ) {
      CalcToken n = lex_.Next();
      if ( n.type != CT_NUM ) Unexpected( n );
      return new CalcConst( NumValue( n.text, t.Is( "-" ) ) );
    }
    if ( t.Is( "(" ) ) {
      CalcExpr *e = ArithExp();
      Expect( ")" );
      return e;
    }
    Unexpected( t );
    return NULL;
  }
};

int main() {
  Calculator calc;
  calc.Run();
  return 0;
}

#else

// =====================================================================
//                     Projects 2-4 : Our-C
// =====================================================================

enum CTokKind { K_IDENT, K_CONST, K_KEYWORD, K_OP, K_EOF };
enum ConstKind { CK_INT, CK_FLOAT, CK_CHAR, CK_STRING, CK_BOOL };

class CToken {
public:
  CTokKind kind;
  ConstKind ckind;
  string text;
  int line;
  size_t endPos;
  int endLine;
  CToken() : kind( K_EOF ), ckind( CK_INT ), line( 0 ), endPos( 0 ), endLine( 0 ) {}
  bool Is( const char *s ) const { return ( kind == K_OP || kind == K_KEYWORD ) && text == s; }
  bool IsType() const {
    return kind == K_KEYWORD &&
           ( text == "int" || text == "float" || text == "char" || text == "bool" || text == "string" );
  }
};

// ---------------- errors ----------------

class OurCError {
public:
  int line;
  explicit OurCError( int l ) : line( l ) {}
#if PROJECT >= 3
  static string Sep() { return " "; }
#else
  static string Sep() { return " : "; }
#endif
  virtual ~OurCError() {}
  virtual string Describe() const = 0;
};

class UnrecognizedError : public OurCError {
public:
  char ch;
  UnrecognizedError( char c, int l ) : OurCError( l ), ch( c ) {}
  string Describe() const { return string( "unrecognized token with first char" ) + Sep() + "'" + ch + "'"; }
};

class UnexpectedError : public OurCError {
public:
  string text;
  UnexpectedError( const string &t, int l ) : OurCError( l ), text( t ) {}
  string Describe() const { return "unexpected token" + Sep() + "'" + text + "'"; }
};

class UndefinedError : public OurCError {
public:
  string name;
  UndefinedError( const string &n, int l ) : OurCError( l ), name( n ) {}
  string Describe() const { return "undefined identifier" + Sep() + "'" + name + "'"; }
};

class DoneSignal {};

// ---------------- lexer ----------------

class CInput {
public:
  CInput() : pos_( 0 ), line_( 1 ) {}

  void Load( istream &in ) {
    stringstream ss;
    ss << in.rdbuf();
    string raw = ss.str();
    for ( size_t i = 0; i < raw.size(); i++ )
      if ( raw[i] != '\r' ) data_ += raw[i];
  }

  int Peek( int off = 0 ) const {
    return pos_ + off < data_.size() ? ( unsigned char ) data_[pos_ + off] : EOF;
  }

  int Get() {
    if ( pos_ >= data_.size() ) return EOF;
    int c = ( unsigned char ) data_[pos_++];
    if ( c == '\n' ) line_++;
    return c;
  }

  void SkipLine() {
    while ( true ) {
      int c = Get();
      if ( c == EOF || c == '\n' ) break;
    }
  }

  size_t Pos() const { return pos_; }
  int Line() const { return line_; }
  void Seek( size_t p, int l ) {
    pos_ = p;
    line_ = l;
  }

private:
  string data_;
  size_t pos_;
  int line_;
};

class CLexer {
public:
  explicit CLexer( CInput &in ) : in_( in ), has_( false ) {}

  CToken Peek() {
    if ( !has_ ) {
      tok_ = Scan();
      has_ = true;
    }
    return tok_;
  }

  CToken Next() {
    CToken t = Peek();
    has_ = false;
    return t;
  }

  // Discard everything after the given token up to the end of its line.
  void SkipRestOfLineAfter( const CToken &t ) {
    has_ = false;
    in_.Seek( t.endPos, t.endLine );
    in_.SkipLine();
  }

  void SkipRestOfCurrentLine() {
    has_ = false;
    in_.SkipLine();
  }

  // Line number of the next token (absolute); may throw on bad chars, so done manually.
  int NextTokenLine() {
    if ( has_ ) return tok_.line;
    SkipBlanks();
    return in_.Line();
  }

  bool HasPeek() const { return has_; }

  static bool IsKeyword( const string &s ) {
    static const char *kws[] = { "int", "float", "char", "bool", "string", "void", "if", "else",
                                 "while", "do", "return", NULL };
    for ( int i = 0; kws[i]; i++ )
      if ( s == kws[i] ) return true;
    return false;
  }

private:
  CInput &in_;
  bool has_;
  CToken tok_;

  void SkipBlanks() {
    while ( true ) {
      int c = in_.Peek();
      if ( c == EOF ) return;
      if ( isspace( c ) ) {
        in_.Get();
      } else if ( c == '/' && in_.Peek( 1 ) == '/' ) {
        while ( in_.Peek() != EOF && in_.Peek() != '\n' ) in_.Get();
      } else {
        return;
      }
    }
  }

  void Finish( CToken &t ) {
    t.endPos = in_.Pos();
    t.endLine = in_.Line();
  }

  CToken Scan() {
    SkipBlanks();
    CToken t;
    t.line = in_.Line();
    int c = in_.Peek();
    if ( c == EOF ) {
      t.kind = K_EOF;
      Finish( t );
      return t;
    }
    if ( isalpha( c ) || c == '_' ) {
      while ( isalnum( in_.Peek() ) || in_.Peek() == '_' ) t.text += ( char ) in_.Get();
      if ( t.text == "true" || t.text == "false" ) {
        t.kind = K_CONST;
        t.ckind = CK_BOOL;
      } else if ( IsKeyword( t.text ) ) {
        t.kind = K_KEYWORD;
      } else {
        t.kind = K_IDENT;
      }
      Finish( t );
      return t;
    }
    if ( isdigit( c ) || ( c == '.' && isdigit( in_.Peek( 1 ) ) ) ) {
      bool dot = false;
      while ( isdigit( in_.Peek() ) || ( in_.Peek() == '.' && !dot ) ) {
        if ( in_.Peek() == '.' ) dot = true;
        t.text += ( char ) in_.Get();
      }
      t.kind = K_CONST;
      t.ckind = dot ? CK_FLOAT : CK_INT;
      Finish( t );
      return t;
    }
    if ( c == '"' || c == '\'' ) {
      int q = c;
      t.text += ( char ) in_.Get();
      while ( true ) {
        int d = in_.Peek();
        if ( d == EOF || d == '\n' ) break;
        t.text += ( char ) in_.Get();
        if ( d == '\\' && in_.Peek() != EOF && in_.Peek() != '\n' ) {
          t.text += ( char ) in_.Get();
          continue;
        }
        if ( d == q ) break;
      }
      t.kind = K_CONST;
      t.ckind = q == '"' ? CK_STRING : CK_CHAR;
      Finish( t );
      return t;
    }
    static const char *twos[] = { "&&", "||", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=",
                                  "%=", "++", "--", "<<", ">>", NULL };
    if ( in_.Peek( 1 ) != EOF ) {
      string two;
      two += ( char ) c;
      two += ( char ) in_.Peek( 1 );
      for ( int i = 0; twos[i]; i++ ) {
        if ( two == twos[i] ) {
          in_.Get();
          in_.Get();
          t.kind = K_OP;
          t.text = two;
          Finish( t );
          return t;
        }
      }
    }
    if ( strchr( "()[]{}+-*/%^><&|=!;,?:", c ) ) {
      in_.Get();
      t.kind = K_OP;
      t.text = string( 1, ( char ) c );
      Finish( t );
      return t;
    }
    int line = in_.Line();
    in_.Get();
    throw UnrecognizedError( ( char ) c, line );
  }
};

// ---------------- runtime values ----------------

enum VType { VT_INT, VT_FLOAT, VT_CHAR, VT_BOOL, VT_STRING, VT_VOID, VT_COUT, VT_CIN };

class Value {
public:
  VType type;
  long long i;
  double f;
  string s;
  Value() : type( VT_VOID ), i( 0 ), f( 0 ) {}
  static Value Int( long long v ) {
    Value r;
    r.type = VT_INT;
    r.i = v;
    return r;
  }
  static Value Float( double v ) {
    Value r;
    r.type = VT_FLOAT;
    r.f = v;
    return r;
  }
  static Value Char( char c ) {
    Value r;
    r.type = VT_CHAR;
    r.i = c;
    return r;
  }
  static Value Bool( bool b ) {
    Value r;
    r.type = VT_BOOL;
    r.i = b ? 1 : 0;
    return r;
  }
  static Value Str( const string &v ) {
    Value r;
    r.type = VT_STRING;
    r.s = v;
    return r;
  }
  static Value Special( VType t ) {
    Value r;
    r.type = t;
    return r;
  }

  bool IsNumeric() const { return type == VT_INT || type == VT_FLOAT || type == VT_CHAR || type == VT_BOOL; }
  double AsDouble() const { return type == VT_FLOAT ? f : ( double ) i; }
  long long AsInt() const { return type == VT_FLOAT ? ( long long ) f : i; }
  bool AsBool() const {
    if ( type == VT_FLOAT ) return f != 0;
    if ( type == VT_STRING ) return true;
    return i != 0;
  }

  static string FormatFloat( double d ) {
    char buf[128];
    snprintf( buf, sizeof( buf ), "%g", d );
    return buf;
  }

  string ToText() const {
    char buf[64];
    switch ( type ) {
    case VT_INT:
      snprintf( buf, sizeof( buf ), "%lld", i );
      return buf;
    case VT_FLOAT: return FormatFloat( f );
    case VT_CHAR: return string( 1, ( char ) i );
    case VT_BOOL: return i ? "true" : "false";
    case VT_STRING: return s;
    default: return "";
    }
  }

  static VType TypeOf( const string &name ) {
    if ( name == "int" ) return VT_INT;
    if ( name == "float" ) return VT_FLOAT;
    if ( name == "char" ) return VT_CHAR;
    if ( name == "bool" ) return VT_BOOL;
    if ( name == "string" ) return VT_STRING;
    return VT_VOID;
  }

  Value ConvertTo( VType t ) const {
    switch ( t ) {
    case VT_INT: return type == VT_STRING ? Int( 0 ) : Int( AsInt() );
    case VT_FLOAT: return type == VT_STRING ? Float( 0 ) : Float( AsDouble() );
    case VT_CHAR: return type == VT_STRING ? Char( s.empty() ? 0 : s[0] ) : Char( ( char ) AsInt() );
    case VT_BOOL: return Bool( AsBool() );
    case VT_STRING: return type == VT_STRING ? *this : Str( ToText() );
    default: return *this;
    }
  }

  static Value Default( VType t ) {
    switch ( t ) {
    case VT_INT: return Int( 0 );
    case VT_FLOAT: return Float( 0 );
    case VT_CHAR: return Char( 0 );
    case VT_BOOL: return Bool( false );
    case VT_STRING: return Str( "" );
    default: return Value();
    }
  }
};

class RuntimeError {
public:
  string message;
  explicit RuntimeError( const string &m ) : message( m ) {}
};

class Variable {
public:
  string typeName;
  VType type;
  bool isArray;
  string sizeText;
  vector<Value> vals;
  Value *alias;
  Value &Scalar() { return alias ? *alias : vals[0]; }
  Variable( const string &tn, bool arr, const string &sz ) : typeName( tn ), isArray( arr ), sizeText( sz ), alias( NULL ) {
    type = Value::TypeOf( tn );
    int n = arr ? atoi( sz.c_str() ) : 1;
    if ( n < 1 ) n = 1;
    vals.assign( n, Value::Default( type ) );
  }

  Value &At( long long idx ) {
    if ( idx < 0 || idx >= ( long long ) vals.size() ) throw RuntimeError( "index out of range" );
    return vals[idx];
  }

  string DeclText( const string &name ) const {
    string s = typeName + " " + name;
    if ( isArray ) s += "[ " + sizeText + " ]";
    return s + " ;";
  }
};

class Scope {
public:
  explicit Scope( Scope *parent ) : parent_( parent ) {}

  Variable *Find( const string &name ) {
    for ( Scope *s = this; s; s = s->parent_ ) {
      map<string, Variable *>::iterator it = s->vars_.find( name );
      if ( it != s->vars_.end() ) return it->second;
    }
    return NULL;
  }

  void Bind( const string &name, Variable *v ) { vars_[name] = v; }
  bool Has( const string &name ) const { return vars_.count( name ) > 0; }
  const map<string, Variable *> &Vars() const { return vars_; }

private:
  map<string, Variable *> vars_;
  Scope *parent_;
};

class Runtime;

// ---------------- AST : expressions ----------------

class Expr {
public:
  virtual ~Expr() {}
  virtual string ToText() const = 0;
  virtual Value Eval( Runtime &rt, Scope *sc ) = 0;
  virtual bool IsName( const char * ) const { return false; }
};

class LValue : public Expr {
public:
  virtual Value &Resolve( Runtime &rt, Scope *sc ) = 0;
  virtual Variable *Var( Scope *sc ) = 0;
};

class ConstExpr : public Expr {
public:
  string text;
  Value value;
  ConstExpr( const string &t, ConstKind k ) : text( t ) {
    if ( k == CK_INT ) value = Value::Int( atoll( t.c_str() ) );
    else if ( k == CK_FLOAT ) value = Value::Float( atof( t.c_str() ) );
    else if ( k == CK_BOOL ) value = Value::Bool( t == "true" );
    else {
      string inner = Unescape( t.substr( 1, t.size() >= 2 ? t.size() - 2 : 0 ) );
      if ( k == CK_CHAR ) value = Value::Char( inner.empty() ? 0 : inner[0] );
      else value = Value::Str( inner );
    }
  }
  static string Unescape( const string &s ) {
    string r;
    for ( size_t i = 0; i < s.size(); i++ ) {
      if ( s[i] == '\\' && i + 1 < s.size() ) {
        char n = s[++i];
        if ( n == 'n' ) r += '\n';
        else if ( n == 't' ) r += '\t';
        else if ( n == '0' ) r += '\0';
        else r += n;
      } else {
        r += s[i];
      }
    }
    return r;
  }
  string ToText() const { return text; }
  Value Eval( Runtime &, Scope * ) { return value; }
};

class VarExpr : public LValue {
public:
  string name;
  Expr *index;
  explicit VarExpr( const string &n ) : name( n ), index( NULL ) {}
  string ToText() const {
    if ( index ) return name + "[ " + index->ToText() + " ]";
    return name;
  }
  bool IsName( const char *n ) const { return !index && name == n; }
  Value Eval( Runtime &rt, Scope *sc );
  Value &Resolve( Runtime &rt, Scope *sc );
  Variable *Var( Scope *sc ) { return sc->Find( name ); }
};

class CallExpr : public Expr {
public:
  string name;
  vector<Expr *> args;
  explicit CallExpr( const string &n ) : name( n ) {}
  string ToText() const {
    if ( args.empty() ) return name + "()";
    string s = name + "( ";
    for ( size_t i = 0; i < args.size(); i++ ) {
      if ( i ) s += ", ";
      s += args[i]->ToText();
    }
    return s + " )";
  }
  Value Eval( Runtime &rt, Scope *sc );
};

class UnaryExpr : public Expr {
public:
  string op;
  Expr *operand;
  UnaryExpr( const string &o, Expr *e ) : op( o ), operand( e ) {}
  string ToText() const { return op + operand->ToText(); }
  Value Eval( Runtime &rt, Scope *sc ) {
    Value v = operand->Eval( rt, sc );
    if ( op == "!" ) return Value::Bool( !v.AsBool() );
    if ( op == "-" ) {
      if ( v.type == VT_FLOAT ) return Value::Float( -v.f );
      return Value::Int( -v.AsInt() );
    }
    if ( v.type == VT_CHAR || v.type == VT_BOOL ) return Value::Int( v.i );
    return v;
  }
};

class IncDecExpr : public Expr {
public:
  string op;
  bool prefix;
  LValue *target;
  IncDecExpr( const string &o, bool p, LValue *t ) : op( o ), prefix( p ), target( t ) {}
  string ToText() const { return prefix ? op + target->ToText() : target->ToText() + op; }
  Value Eval( Runtime &rt, Scope *sc ) {
    Value &ref = target->Resolve( rt, sc );
    Value old = ref;
    Value nv;
    int d = op == "++" ? 1 : -1;
    if ( ref.type == VT_FLOAT ) nv = Value::Float( ref.f + d );
    else nv = Value::Int( ref.AsInt() + d ).ConvertTo( ref.type );
    ref = nv;
    return prefix ? nv : old;
  }
};

class Runtime;

class BinaryExpr : public Expr {
public:
  string op;
  Expr *l, *r;
  BinaryExpr( const string &o, Expr *a, Expr *b ) : op( o ), l( a ), r( b ) {}
  string ToText() const { return l->ToText() + " " + op + " " + r->ToText(); }
  Value Eval( Runtime &rt, Scope *sc );
  static Value Compute( const string &op, const Value &a, const Value &b );
};

class AssignExpr : public Expr {
public:
  string op;
  LValue *target;
  Expr *rhs;
  AssignExpr( const string &o, LValue *t, Expr *r ) : op( o ), target( t ), rhs( r ) {}
  string ToText() const { return target->ToText() + " " + op + " " + rhs->ToText(); }
  Value Eval( Runtime &rt, Scope *sc ) {
    Value v = rhs->Eval( rt, sc );
    Value &ref = target->Resolve( rt, sc );
    if ( op != "=" ) v = BinaryExpr::Compute( op.substr( 0, 1 ), ref, v );
    ref = v.ConvertTo( ref.type );
    return ref;
  }
};

class CondExpr : public Expr {
public:
  Expr *c, *a, *b;
  CondExpr( Expr *x, Expr *y, Expr *z ) : c( x ), a( y ), b( z ) {}
  string ToText() const { return c->ToText() + " ? " + a->ToText() + " : " + b->ToText(); }
  Value Eval( Runtime &rt, Scope *sc ) {
    if ( c->Eval( rt, sc ).AsBool() ) return a->Eval( rt, sc );
    return b->Eval( rt, sc );
  }
};

class CommaExpr : public Expr {
public:
  vector<Expr *> items;
  string ToText() const {
    string s;
    for ( size_t i = 0; i < items.size(); i++ ) {
      if ( i ) s += ", ";
      s += items[i]->ToText();
    }
    return s;
  }
  Value Eval( Runtime &rt, Scope *sc ) {
    Value v;
    for ( size_t i = 0; i < items.size(); i++ ) v = items[i]->Eval( rt, sc );
    return v;
  }
};

class ParenExpr : public Expr {
public:
  Expr *inner;
  explicit ParenExpr( Expr *e ) : inner( e ) {}
  string ToText() const { return "( " + inner->ToText() + " )"; }
  Value Eval( Runtime &rt, Scope *sc ) { return inner->Eval( rt, sc ); }
};

// ---------------- AST : statements ----------------

class CodeWriter {
public:
  string text;
  void Line( int indent, const string &s ) {
    text.append( indent * 2, ' ' );
    text += s + "\n";
  }
};

class Stmt {
public:
  virtual ~Stmt() {}
  virtual void Exec( Runtime &rt, Scope *sc ) = 0;
  virtual void Print( CodeWriter &w, int indent ) const = 0;
  virtual bool IsCompound() const { return false; }
  // print as the body of if/while/else/do; head is the text before it
  void PrintAsBody( CodeWriter &w, int indent, const string &head ) const;
};

class Declarator {
public:
  string name;
  bool isArray;
  string sizeText;
  Declarator() : isArray( false ) {}
};

class DeclStmt : public Stmt {
public:
  string typeName;
  vector<Declarator> decls;
  void Exec( Runtime &rt, Scope *sc );
  void Print( CodeWriter &w, int indent ) const {
    string s = typeName + " ";
    for ( size_t i = 0; i < decls.size(); i++ ) {
      if ( i ) s += ", ";
      s += decls[i].name;
      if ( decls[i].isArray ) s += "[ " + decls[i].sizeText + " ]";
    }
    w.Line( indent, s + " ;" );
  }
};

class EmptyStmt : public Stmt {
public:
  void Exec( Runtime &, Scope * ) {}
  void Print( CodeWriter &w, int indent ) const { w.Line( indent, ";" ); }
};

class ExprStmt : public Stmt {
public:
  Expr *expr;
  explicit ExprStmt( Expr *e ) : expr( e ) {}
  void Exec( Runtime &rt, Scope *sc ) { expr->Eval( rt, sc ); }
  void Print( CodeWriter &w, int indent ) const { w.Line( indent, expr->ToText() + " ;" ); }
};

class ReturnSignal {
public:
  Value value;
  explicit ReturnSignal( const Value &v ) : value( v ) {}
};

class ReturnStmt : public Stmt {
public:
  Expr *expr;
  explicit ReturnStmt( Expr *e ) : expr( e ) {}
  void Exec( Runtime &rt, Scope *sc ) {
    Value v;
    if ( expr ) v = expr->Eval( rt, sc );
    throw ReturnSignal( v );
  }
  void Print( CodeWriter &w, int indent ) const {
    if ( expr ) w.Line( indent, "return " + expr->ToText() + " ;" );
    else w.Line( indent, "return ;" );
  }
};

class CompoundStmt : public Stmt {
public:
  vector<Stmt *> items;
  bool IsCompound() const { return true; }
  void Exec( Runtime &rt, Scope *sc ) {
    Scope *local = new Scope( sc );
    for ( size_t i = 0; i < items.size(); i++ ) items[i]->Exec( rt, local );
  }
  void ExecIn( Runtime &rt, Scope *local ) {
    for ( size_t i = 0; i < items.size(); i++ ) items[i]->Exec( rt, local );
  }
  void PrintItems( CodeWriter &w, int indent ) const {
    for ( size_t i = 0; i < items.size(); i++ ) items[i]->Print( w, indent );
  }
  void Print( CodeWriter &w, int indent ) const {
    w.Line( indent, "{" );
    PrintItems( w, indent + 1 );
    w.Line( indent, "}" );
  }
};

void Stmt::PrintAsBody( CodeWriter &w, int indent, const string &head ) const {
  if ( IsCompound() ) {
    w.Line( indent, head + " {" );
    static_cast<const CompoundStmt *>( this )->PrintItems( w, indent + 1 );
    w.Line( indent, "}" );
  } else {
    w.Line( indent, head );
    Print( w, indent + 1 );
  }
}

class IfStmt : public Stmt {
public:
  Expr *cond;
  Stmt *thenS;
  Stmt *elseS;
  IfStmt( Expr *c, Stmt *t, Stmt *e ) : cond( c ), thenS( t ), elseS( e ) {}
  void Exec( Runtime &rt, Scope *sc ) {
    if ( cond->Eval( rt, sc ).AsBool() ) thenS->Exec( rt, sc );
    else if ( elseS ) elseS->Exec( rt, sc );
  }
  void Print( CodeWriter &w, int indent ) const {
    thenS->PrintAsBody( w, indent, "if ( " + cond->ToText() + " )" );
    if ( elseS ) elseS->PrintAsBody( w, indent, "else" );
  }
};

class WhileStmt : public Stmt {
public:
  Expr *cond;
  Stmt *body;
  WhileStmt( Expr *c, Stmt *b ) : cond( c ), body( b ) {}
  void Exec( Runtime &rt, Scope *sc ) {
    while ( cond->Eval( rt, sc ).AsBool() ) body->Exec( rt, sc );
  }
  void Print( CodeWriter &w, int indent ) const { body->PrintAsBody( w, indent, "while ( " + cond->ToText() + " )" ); }
};

class DoWhileStmt : public Stmt {
public:
  Stmt *body;
  Expr *cond;
  DoWhileStmt( Stmt *b, Expr *c ) : body( b ), cond( c ) {}
  void Exec( Runtime &rt, Scope *sc ) {
    do {
      body->Exec( rt, sc );
    } while ( cond->Eval( rt, sc ).AsBool() );
  }
  void Print( CodeWriter &w, int indent ) const {
    body->PrintAsBody( w, indent, "do" );
    w.Line( indent, "while ( " + cond->ToText() + " ) ;" );
  }
};

// ---------------- functions ----------------

class Param {
public:
  string typeName;
  bool isRef;
  string name;
  bool isArray;
  string sizeText;
  Param() : isRef( false ), isArray( false ) {}
  string ToText() const {
    string s = typeName + " " + ( isRef ? "&" : "" ) + name;
    if ( isArray ) s += "[ " + sizeText + " ]";
    return s;
  }
};

class FunctionDef {
public:
  string retType;
  string name;
  vector<Param> params;
  CompoundStmt *body;
  FunctionDef() : body( NULL ) {}

  string ToText() const {
    CodeWriter w;
    string head = retType + " " + name;
    if ( params.empty() ) head += "()";
    else {
      head += "( ";
      for ( size_t i = 0; i < params.size(); i++ ) {
        if ( i ) head += ", ";
        head += params[i].ToText();
      }
      head += " )";
    }
    body->PrintAsBody( w, 0, head );
    return w.text;
  }
};

// ---------------- runtime ----------------

class Runtime {
public:
  Scope *globals;
  map<string, FunctionDef *> funcs;
  string &out;
  int depth;

  explicit Runtime( string &o ) : out( o ), depth( 0 ) { globals = new Scope( NULL ); }

  static bool IsSystemFunc( const string &n ) {
    return n == "ListAllVariables" || n == "ListAllFunctions" || n == "ListVariable" ||
           n == "ListFunction" || n == "Done";
  }

  Value CallSystem( const string &name, const vector<Value> &args ) {
    if ( name == "Done" ) throw DoneSignal();
    if ( name == "ListAllVariables" ) {
      const map<string, Variable *> &vs = globals->Vars();
      for ( map<string, Variable *>::const_iterator it = vs.begin(); it != vs.end(); ++it )
        out += it->first + "\n";
    } else if ( name == "ListAllFunctions" ) {
      for ( map<string, FunctionDef *>::iterator it = funcs.begin(); it != funcs.end(); ++it )
        out += it->first + "()\n";
    } else if ( name == "ListVariable" ) {
      string n = args.empty() ? "" : args[0].ToText();
      Variable *v = globals->Find( n );
      if ( v ) out += v->DeclText( n ) + "\n";
    } else if ( name == "ListFunction" ) {
      string n = args.empty() ? "" : args[0].ToText();
      map<string, FunctionDef *>::iterator it = funcs.find( n );
      if ( it != funcs.end() ) out += it->second->ToText();
    }
    return Value();
  }

  Value CallUser( FunctionDef *f, vector<Expr *> &argExprs, Scope *caller ) {
    Scope *local = new Scope( globals );
    for ( size_t i = 0; i < f->params.size() && i < argExprs.size(); i++ ) {
      const Param &p = f->params[i];
      LValue *lv = dynamic_cast<LValue *>( argExprs[i] );
      if ( p.isRef || p.isArray ) {
        VarExpr *ve = dynamic_cast<VarExpr *>( argExprs[i] );
        if ( lv && ve && !ve->index ) {
          Variable *v = lv->Var( caller );
          if ( v ) {
            local->Bind( p.name, v );
            continue;
          }
        }
        if ( lv && p.isRef && !p.isArray ) {
          Variable *nv = new Variable( p.typeName, false, "" );
          nv->alias = &lv->Resolve( *this, caller );
          local->Bind( p.name, nv );
          continue;
        }
      }
      Variable *nv = new Variable( p.typeName, p.isArray, p.sizeText );
      Value val = argExprs[i]->Eval( *this, caller );
      nv->vals[0] = val.ConvertTo( nv->type );
      local->Bind( p.name, nv );
    }
    Value result;
    depth++;
    try {
      f->body->ExecIn( *this, local );
    } catch ( ReturnSignal &r ) {
      result = r.value;
    }
    depth--;
    VType rt = Value::TypeOf( f->retType );
    if ( rt != VT_VOID && result.type != VT_VOID ) result = result.ConvertTo( rt );
    return result;
  }
};

Value VarExpr::Eval( Runtime &rt, Scope *sc ) {
  if ( !index ) {
    if ( name == "cout" ) return Value::Special( VT_COUT );
    if ( name == "cin" ) return Value::Special( VT_CIN );
  }
  return Resolve( rt, sc );
}

Value &VarExpr::Resolve( Runtime &rt, Scope *sc ) {
  Variable *v = sc->Find( name );
  if ( !v ) throw RuntimeError( "undefined " + name );
  if ( index ) return v->At( index->Eval( rt, sc ).AsInt() );
  return v->Scalar();
}

Value CallExpr::Eval( Runtime &rt, Scope *sc ) {
  if ( Runtime::IsSystemFunc( name ) ) {
    vector<Value> vals;
    for ( size_t i = 0; i < args.size(); i++ ) vals.push_back( args[i]->Eval( rt, sc ) );
    return rt.CallSystem( name, vals );
  }
  map<string, FunctionDef *>::iterator it = rt.funcs.find( name );
  if ( it == rt.funcs.end() ) throw RuntimeError( "undefined function " + name );
  return rt.CallUser( it->second, args, sc );
}

Value BinaryExpr::Compute( const string &op, const Value &a, const Value &b ) {
  if ( op == "+" && ( a.type == VT_STRING || b.type == VT_STRING ) ) return Value::Str( a.ToText() + b.ToText() );
  bool fl = a.type == VT_FLOAT || b.type == VT_FLOAT;
  if ( op == "+" || op == "-" || op == "*" || op == "/" ) {
    if ( fl ) {
      double x = a.AsDouble(), y = b.AsDouble();
      if ( op == "+" ) return Value::Float( x + y );
      if ( op == "-" ) return Value::Float( x - y );
      if ( op == "*" ) return Value::Float( x * y );
      if ( y == 0 ) throw RuntimeError( "Error" );
      return Value::Float( x / y );
    }
    long long x = a.AsInt(), y = b.AsInt();
    if ( op == "+" ) return Value::Int( x + y );
    if ( op == "-" ) return Value::Int( x - y );
    if ( op == "*" ) return Value::Int( x * y );
    if ( y == 0 ) throw RuntimeError( "Error" );
    return Value::Int( x / y );
  }
  if ( op == "%" ) {
    long long y = b.AsInt();
    if ( y == 0 ) throw RuntimeError( "Error" );
    return Value::Int( a.AsInt() % y );
  }
  if ( op == "&" ) return Value::Int( a.AsInt() & b.AsInt() );
  if ( op == "|" ) return Value::Int( a.AsInt() | b.AsInt() );
  if ( op == "^" ) return Value::Int( a.AsInt() ^ b.AsInt() );
  if ( op == "<<" ) return Value::Int( a.AsInt() << b.AsInt() );
  if ( op == ">>" ) return Value::Int( a.AsInt() >> b.AsInt() );
  int cmp;
  if ( a.type == VT_STRING && b.type == VT_STRING ) {
    cmp = a.s < b.s ? -1 : ( a.s > b.s ? 1 : 0 );
  } else {
    double x = a.AsDouble(), y = b.AsDouble();
    cmp = x < y ? -1 : ( x > y ? 1 : 0 );
  }
  if ( op == "==" ) return Value::Bool( cmp == 0 );
  if ( op == "!=" ) return Value::Bool( cmp != 0 );
  if ( op == "<" ) return Value::Bool( cmp < 0 );
  if ( op == ">" ) return Value::Bool( cmp > 0 );
  if ( op == "<=" ) return Value::Bool( cmp <= 0 );
  return Value::Bool( cmp >= 0 );
}

Value BinaryExpr::Eval( Runtime &rt, Scope *sc ) {
  if ( op == "&&" ) {
    if ( !l->Eval( rt, sc ).AsBool() ) return Value::Bool( false );
    return Value::Bool( r->Eval( rt, sc ).AsBool() );
  }
  if ( op == "||" ) {
    if ( l->Eval( rt, sc ).AsBool() ) return Value::Bool( true );
    return Value::Bool( r->Eval( rt, sc ).AsBool() );
  }
  Value a = l->Eval( rt, sc );
  if ( a.type == VT_COUT && op == "<<" ) {
    Value b = r->Eval( rt, sc );
    rt.out += b.ToText();
    return a;
  }
  if ( a.type == VT_CIN && op == ">>" ) {
    r->Eval( rt, sc );
    return a;
  }
  Value b = r->Eval( rt, sc );
  return Compute( op, a, b );
}

void DeclStmt::Exec( Runtime &, Scope *sc ) {
  for ( size_t i = 0; i < decls.size(); i++ )
    sc->Bind( decls[i].name, new Variable( typeName, decls[i].isArray, decls[i].sizeText ) );
}

// ---------------- parser ----------------

class TopUnit {
public:
  enum Kind { U_VARS, U_FUNC, U_STMT } kind;
  DeclStmt *decl;
  FunctionDef *func;
  Stmt *stmt;
  TopUnit() : kind( U_STMT ), decl( NULL ), func( NULL ), stmt( NULL ) {}
};

class CParser {
public:
  CParser( CLexer &lex, Runtime &rt ) : lex_( lex ), rt_( rt ) {}

  TopUnit ParseUnit() {
    scopes_.clear();
    pendingFunc_.clear();
    TopUnit u;
    CToken t = lex_.Peek();
    if ( t.Is( "void" ) || t.IsType() ) {
      lex_.Next();
      CToken id = ExpectIdent();
      if ( t.Is( "void" ) || lex_.Peek().Is( "(" ) ) {
        u.kind = TopUnit::U_FUNC;
        u.func = FunctionRest( t.text, id.text );
        return u;
      }
      u.kind = TopUnit::U_VARS;
      u.decl = DeclaratorsRest( t.text, id.text, false );
      return u;
    }
    u.kind = TopUnit::U_STMT;
    u.stmt = Statement();
    return u;
  }

  CToken LastToken() const { return last_; }

private:
  CLexer &lex_;
  Runtime &rt_;
  vector<set<string> > scopes_;
  string pendingFunc_;
  CToken last_;

  CToken Next() {
    last_ = lex_.Next();
    return last_;
  }

  void Unexpected( const CToken &t ) {
    last_ = t;
    throw UnexpectedError( t.kind == K_EOF ? "" : t.text, t.line );
  }

  CToken Expect( const char *s ) {
    CToken t = lex_.Peek();
    if ( !t.Is( s ) ) {
      lex_.Next();
      Unexpected( t );
    }
    return Next();
  }

  CToken ExpectIdent() {
    CToken t = lex_.Peek();
    if ( t.kind != K_IDENT ) {
      lex_.Next();
      Unexpected( t );
    }
    return Next();
  }

  bool IsDefined( const string &name ) const {
    for ( size_t i = 0; i < scopes_.size(); i++ )
      if ( scopes_[i].count( name ) ) return true;
    if ( name == pendingFunc_ && !name.empty() ) return true;
    if ( name == "cout" || name == "cin" ) return true;
    if ( Runtime::IsSystemFunc( name ) ) return true;
    if ( rt_.globals->Has( name ) ) return true;
    if ( rt_.funcs.count( name ) ) return true;
    return false;
  }

  void CheckDefined( const CToken &t ) {
    if ( !IsDefined( t.text ) ) {
      last_ = t;
      throw UndefinedError( t.text, t.line );
    }
  }

  void Declare( const string &name ) {
    if ( !scopes_.empty() ) scopes_.back().insert( name );
  }

  // after "type id" : [ '[' Constant ']' ] { ',' Identifier [ '[' Constant ']' ] } ';'
  DeclStmt *DeclaratorsRest( const string &type, const string &firstId, bool local ) {
    DeclStmt *d = new DeclStmt();
    d->typeName = type;
    Declarator first;
    first.name = firstId;
    ArraySuffix( first );
    d->decls.push_back( first );
    while ( lex_.Peek().Is( "," ) ) {
      Next();
      Declarator x;
      x.name = ExpectIdent().text;
      ArraySuffix( x );
      d->decls.push_back( x );
    }
    Expect( ";" );
    if ( local )
      for ( size_t i = 0; i < d->decls.size(); i++ ) Declare( d->decls[i].name );
    return d;
  }

  void ArraySuffix( Declarator &x ) {
    if ( lex_.Peek().Is( "[" ) ) {
      Next();
      CToken c = lex_.Peek();
      if ( c.kind != K_CONST ) {
        lex_.Next();
        Unexpected( c );
      }
      Next();
      x.isArray = true;
      x.sizeText = c.text;
      Expect( "]" );
    }
  }

  FunctionDef *FunctionRest( const string &retType, const string &name ) {
    FunctionDef *f = new FunctionDef();
    f->retType = retType;
    f->name = name;
    pendingFunc_ = name;
    Expect( "(" );
    scopes_.push_back( set<string>() );
    CToken t = lex_.Peek();
    if ( t.Is( "void" ) ) {
      Next();
    } else if ( t.IsType() ) {
      while ( true ) {
        Param p;
        CToken ty = lex_.Peek();
        if ( !ty.IsType() ) {
          lex_.Next();
          Unexpected( ty );
        }
        Next();
        p.typeName = ty.text;
        if ( lex_.Peek().Is( "&" ) ) {
          Next();
          p.isRef = true;
        }
        p.name = ExpectIdent().text;
        Declarator tmp;
        ArraySuffix( tmp );
        p.isArray = tmp.isArray;
        p.sizeText = tmp.sizeText;
        f->params.push_back( p );
        Declare( p.name );
        if ( lex_.Peek().Is( "," ) ) {
          Next();
          continue;
        }
        break;
      }
    }
    Expect( ")" );
    f->body = Compound();
    scopes_.pop_back();
    return f;
  }

  CompoundStmt *Compound() {
    Expect( "{" );
    CompoundStmt *c = new CompoundStmt();
    scopes_.push_back( set<string>() );
    while ( true ) {
      CToken t = lex_.Peek();
      if ( t.Is( "}" ) ) break;
      if ( t.IsType() ) {
        Next();
        CToken id = ExpectIdent();
        c->items.push_back( DeclaratorsRest( t.text, id.text, true ) );
      } else {
        c->items.push_back( Statement() );
      }
    }
    Next();
    scopes_.pop_back();
    return c;
  }

  Stmt *Statement() {
    CToken t = lex_.Peek();
    if ( t.Is( ";" ) ) {
      Next();
      return new EmptyStmt();
    }
    if ( t.Is( "return" ) ) {
      Next();
      Expr *e = NULL;
      if ( !lex_.Peek().Is( ";" ) ) e = Expression();
      Expect( ";" );
      return new ReturnStmt( e );
    }
    if ( t.Is( "{" ) ) return Compound();
    if ( t.Is( "if" ) ) {
      Next();
      Expect( "(" );
      Expr *c = Expression();
      Expect( ")" );
      Stmt *th = Statement();
      Stmt *el = NULL;
      if ( lex_.Peek().Is( "else" ) ) {
        Next();
        el = Statement();
      }
      return new IfStmt( c, th, el );
    }
    if ( t.Is( "while" ) ) {
      Next();
      Expect( "(" );
      Expr *c = Expression();
      Expect( ")" );
      return new WhileStmt( c, Statement() );
    }
    if ( t.Is( "do" ) ) {
      Next();
      Stmt *b = Statement();
      Expect( "while" );
      Expect( "(" );
      Expr *c = Expression();
      Expect( ")" );
      Expect( ";" );
      return new DoWhileStmt( b, c );
    }
    Expr *e = Expression();
    Expect( ";" );
    return new ExprStmt( e );
  }

  // ---------- expressions ----------

  static bool IsAssignOp( const CToken &t ) {
    return t.Is( "=" ) || t.Is( "+=" ) || t.Is( "-=" ) || t.Is( "*=" ) || t.Is( "/=" ) || t.Is( "%=" );
  }

  static bool IsSign( const CToken &t ) { return t.Is( "+" ) || t.Is( "-" ) || t.Is( "!" ); }

  static int Prec( const CToken &t ) {
    if ( t.kind != K_OP ) return -1;
    const string &s = t.text;
    if ( s == "||" ) return 1;
    if ( s == "&&" ) return 2;
    if ( s == "|" ) return 3;
    if ( s == "^" ) return 4;
    if ( s == "&" ) return 5;
    if ( s == "==" || s == "!=" ) return 6;
    if ( s == "<" || s == ">" || s == "<=" || s == ">=" ) return 7;
    if ( s == "<<" || s == ">>" ) return 8;
    if ( s == "+" || s == "-" ) return 9;
    if ( s == "*" || s == "/" || s == "%" ) return 10;
    return -1;
  }

  Expr *Expression() {
    Expr *e = BasicExpression();
    if ( !lex_.Peek().Is( "," ) ) return e;
    CommaExpr *c = new CommaExpr();
    c->items.push_back( e );
    while ( lex_.Peek().Is( "," ) ) {
      Next();
      c->items.push_back( BasicExpression() );
    }
    return c;
  }

  Expr *CallRest( const CToken &id ) {
    CallExpr *c = new CallExpr( id.text );
    Expect( "(" );
    if ( !lex_.Peek().Is( ")" ) ) {
      c->args.push_back( BasicExpression() );
      while ( lex_.Peek().Is( "," ) ) {
        Next();
        c->args.push_back( BasicExpression() );
      }
    }
    Expect( ")" );
    return c;
  }

  VarExpr *VarWithIndex( const CToken &id ) {
    VarExpr *v = new VarExpr( id.text );
    if ( lex_.Peek().Is( "[" ) ) {
      Next();
      v->index = Expression();
      Expect( "]" );
    }
    return v;
  }

  Expr *BasicExpression() {
    CToken t = lex_.Peek();
    if ( t.kind == K_IDENT ) {
      Next();
      CheckDefined( t );
      if ( lex_.Peek().Is( "(" ) ) return Romce( CallRest( t ) );
      VarExpr *v = VarWithIndex( t );
      CToken n = lex_.Peek();
      if ( IsAssignOp( n ) ) {
        Next();
        Expr *rhs = BasicExpression();
        return new AssignExpr( n.text, v, rhs );
      }
      if ( n.Is( "++" ) || n.Is( "--" ) ) {
        Next();
        return Romce( new IncDecExpr( n.text, false, v ) );
      }
      return Romce( v );
    }
    if ( t.Is( "++" ) || t.Is( "--" ) ) {
      Next();
      CToken id = ExpectIdent();
      CheckDefined( id );
      return Romce( new IncDecExpr( t.text, true, VarWithIndex( id ) ) );
    }
    if ( IsSign( t ) ) return Romce( SignedChain() );
    if ( t.kind == K_CONST ) {
      Next();
      return Romce( new ConstExpr( t.text, t.ckind ) );
    }
    if ( t.Is( "(" ) ) {
      Next();
      Expr *e = Expression();
      Expect( ")" );
      return Romce( new ParenExpr( e ) );
    }
    lex_.Next();
    Unexpected( t );
    return NULL;
  }

  Expr *SignedChain() {
    CToken s = Next();
    Expr *operand;
    if ( IsSign( lex_.Peek() ) ) operand = SignedChain();
    else operand = SignedUnaryExp();
    return new UnaryExpr( s.text, operand );
  }

  Expr *SignedUnaryExp() {
    CToken t = lex_.Peek();
    if ( t.kind == K_IDENT ) {
      Next();
      CheckDefined( t );
      if ( lex_.Peek().Is( "(" ) ) return CallRest( t );
      return VarWithIndex( t );
    }
    if ( t.kind == K_CONST ) {
      Next();
      return new ConstExpr( t.text, t.ckind );
    }
    if ( t.Is( "(" ) ) {
      Next();
      Expr *e = Expression();
      Expect( ")" );
      return new ParenExpr( e );
    }
    lex_.Next();
    Unexpected( t );
    return NULL;
  }

  Expr *UnaryExp() {
    CToken t = lex_.Peek();
    if ( IsSign( t ) ) return SignedChain();
    if ( t.Is( "++" ) || t.Is( "--" ) ) {
      Next();
      CToken id = ExpectIdent();
      CheckDefined( id );
      return new IncDecExpr( t.text, true, VarWithIndex( id ) );
    }
    if ( t.kind == K_IDENT ) {
      Next();
      CheckDefined( t );
      if ( lex_.Peek().Is( "(" ) ) return CallRest( t );
      VarExpr *v = VarWithIndex( t );
      CToken n = lex_.Peek();
      if ( n.Is( "++" ) || n.Is( "--" ) ) {
        Next();
        return new IncDecExpr( n.text, false, v );
      }
      return v;
    }
    return SignedUnaryExp();
  }

  Expr *BinaryRest( Expr *lhs, int minPrec ) {
    while ( true ) {
      CToken op = lex_.Peek();
      int p = Prec( op );
      if ( p < minPrec ) return lhs;
      Next();
      Expr *rhs = UnaryExp();
      while ( true ) {
        int p2 = Prec( lex_.Peek() );
        if ( p2 <= p ) break;
        rhs = BinaryRest( rhs, p + 1 );
      }
      lhs = new BinaryExpr( op.text, lhs, rhs );
    }
  }

  Expr *Romce( Expr *lhs ) {
    Expr *e = BinaryRest( lhs, 1 );
    if ( lex_.Peek().Is( "?" ) ) {
      Next();
      Expr *a = BasicExpression();
      Expect( ":" );
      Expr *b = BasicExpression();
      return new CondExpr( e, a, b );
    }
    return e;
  }
};

// ---------------- interpreter ----------------

class OurCInterpreter {
public:
  OurCInterpreter() : lex_( in_ ), rt_( out_ ), parser_( lex_, rt_ ), baseLine_( 1 ) {}

  void Run() {
    in_.Load( cin );
    in_.SkipLine();
    baseLine_ = in_.Line();
    out_ += "Our-C running ...\n";
    while ( true ) {
      out_ += "> ";
      try {
        if ( lex_.Peek().kind == K_EOF ) break;
        TopUnit u = parser_.ParseUnit();
        AdvanceBase( parser_.LastToken() );
        if ( !Handle( u ) ) break;
      } catch ( OurCError &e ) {
        char buf[64];
        sprintf( buf, "Line %d : ", e.line - baseLine_ + 1 );
        out_ += buf + e.Describe() + "\n";
        RecoverAfterError( e );
      }
      Flush();
    }
    Flush();
  }

private:
  CInput in_;
  CLexer lex_;
  string out_;
  Runtime rt_;
  CParser parser_;
  int baseLine_;

  void Flush() {
    fputs( out_.c_str(), stdout );
    out_.clear();
  }

  void RecoverAfterError( OurCError &e ) {
    if ( dynamic_cast<UnrecognizedError *>( &e ) ) {
      lex_.SkipRestOfCurrentLine();
    } else {
      lex_.SkipRestOfLineAfter( parser_.LastToken() );
    }
    baseLine_ = in_.Line();
  }

  // After a unit ending with token `last`, decide which line counts as line 1.
  void AdvanceBase( const CToken &last ) {
    if ( lex_.HasPeek() ) {
      CToken p = lex_.Peek();
      baseLine_ = ( p.line == last.endLine ) ? last.endLine : last.endLine + 1;
      if ( p.kind == K_EOF ) baseLine_ = last.endLine + 1;
      return;
    }
    // inspect the rest of the line
    in_.Seek( last.endPos, last.endLine );
    while ( in_.Peek() == ' ' || in_.Peek() == '\t' ) in_.Get();
    if ( in_.Peek() == '\n' || ( in_.Peek() == '/' && in_.Peek( 1 ) == '/' ) || in_.Peek() == EOF ) {
      baseLine_ = last.endLine + 1;
    } else {
      baseLine_ = last.endLine;
    }
  }

  static bool IsDoneCall( Stmt *s ) {
    ExprStmt *es = dynamic_cast<ExprStmt *>( s );
    if ( !es ) return false;
    CallExpr *c = dynamic_cast<CallExpr *>( es->expr );
    return c && c->name == "Done" && c->args.empty();
  }

  bool Handle( TopUnit &u ) {
    if ( u.kind == TopUnit::U_VARS ) {
      for ( size_t i = 0; i < u.decl->decls.size(); i++ ) {
        const Declarator &d = u.decl->decls[i];
        bool exists = rt_.globals->Has( d.name );
        rt_.globals->Bind( d.name, new Variable( u.decl->typeName, d.isArray, d.sizeText ) );
        out_ += ( exists ? "New definition of " : "Definition of " ) + d.name + " entered ...\n";
      }
      return true;
    }
    if ( u.kind == TopUnit::U_FUNC ) {
      bool exists = rt_.funcs.count( u.func->name ) > 0;
      rt_.funcs[u.func->name] = u.func;
      out_ += ( exists ? "New definition of " : "Definition of " ) + u.func->name + "() entered ...\n";
      return true;
    }
    if ( IsDoneCall( u.stmt ) ) {
      out_ += "Our-C exited ...";
      return false;
    }
    try {
#if PROJECT == 2
      ExprStmt *es = dynamic_cast<ExprStmt *>( u.stmt );
      CallExpr *ce = es ? dynamic_cast<CallExpr *>( es->expr ) : NULL;
      if ( ce && Runtime::IsSystemFunc( ce->name ) ) u.stmt->Exec( rt_, rt_.globals );
#else
      u.stmt->Exec( rt_, rt_.globals );
#endif
    } catch ( DoneSignal & ) {
      out_ += "Our-C exited ...";
      return false;
    } catch ( RuntimeError &e ) {
      out_ += e.message + "\n";
      return true;
    } catch ( ReturnSignal & ) {
    }
    out_ += "Statement executed ...\n";
    return true;
  }
};

int main() {
  OurCInterpreter interp;
  interp.Run();
  return 0;
}

#endif
