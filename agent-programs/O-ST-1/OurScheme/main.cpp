#define PROJECT 2
#ifndef SCOPE_MODE
#define SCOPE_MODE 2
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

// ============================================================================
// Data model
// ============================================================================

enum NodeKind { K_INT, K_FLOAT, K_STRING, K_ERROROBJ, K_SYMBOL, K_NIL, K_T, K_CONS, K_PROC, K_VOID };

class Node {
public:
  virtual ~Node() {}
  virtual NodeKind Kind() const = 0;
  virtual string AtomText() const { return ""; }
  bool Is( NodeKind k ) const { return Kind() == k; }
  bool IsNil() const { return Kind() == K_NIL; }
  bool IsCons() const { return Kind() == K_CONS; }
  bool IsNumber() const { return Kind() == K_INT || Kind() == K_FLOAT; }
  bool IsStringLike() const { return Kind() == K_STRING || Kind() == K_ERROROBJ; }
};

class IntNode : public Node {
public:
  long long mValue;
  explicit IntNode( long long v ) : mValue( v ) {}
  NodeKind Kind() const { return K_INT; }
  string AtomText() const {
    char buf[64];
    sprintf( buf, "%lld", mValue );
    return buf;
  }
};

class FloatNode : public Node {
public:
  double mValue;
  explicit FloatNode( double v ) : mValue( v ) {}
  NodeKind Kind() const { return K_FLOAT; }
  string AtomText() const {
    char buf[512];
    snprintf( buf, sizeof( buf ), "%.3f", mValue );
    return buf;
  }
};

class StringNode : public Node {
public:
  string mValue;
  explicit StringNode( const string &v ) : mValue( v ) {}
  NodeKind Kind() const { return K_STRING; }
  string AtomText() const { return "\"" + mValue + "\""; }
};

class ErrorObjNode : public StringNode {
public:
  explicit ErrorObjNode( const string &v ) : StringNode( v ) {}
  NodeKind Kind() const { return K_ERROROBJ; }
};

class SymbolNode : public Node {
public:
  string mName;
  explicit SymbolNode( const string &n ) : mName( n ) {}
  NodeKind Kind() const { return K_SYMBOL; }
  string AtomText() const { return mName; }
};

class NilNode : public Node {
public:
  NodeKind Kind() const { return K_NIL; }
  string AtomText() const { return "nil"; }
};

class TrueNode : public Node {
public:
  NodeKind Kind() const { return K_T; }
  string AtomText() const { return "#t"; }
};

class VoidNode : public Node {
public:
  NodeKind Kind() const { return K_VOID; }
};

class ConsNode : public Node {
public:
  Node *mCar;
  Node *mCdr;
  ConsNode( Node *a, Node *d ) : mCar( a ), mCdr( d ) {}
  NodeKind Kind() const { return K_CONS; }
};

class Environment;

class ProcNode : public Node {
public:
  string mName;
  explicit ProcNode( const string &n ) : mName( n ) {}
  NodeKind Kind() const { return K_PROC; }
  string AtomText() const { return "#<procedure " + mName + ">"; }
  virtual bool IsSpecialForm() const { return false; }
  virtual bool IsLambda() const { return false; }
};

class Evaluator;

class PrimitiveProc : public ProcNode {
public:
  typedef function<Node *( vector<Node *> & )> Impl;
  int mMinArgs;
  int mMaxArgs; // -1 : unlimited
  Impl mImpl;
  PrimitiveProc( const string &n, int mn, int mx, Impl impl )
    : ProcNode( n ), mMinArgs( mn ), mMaxArgs( mx ), mImpl( impl ) {}
  bool ArgCountOk( int n ) const { return n >= mMinArgs && ( mMaxArgs < 0 || n <= mMaxArgs ); }
};

class SpecialFormProc : public ProcNode {
public:
  explicit SpecialFormProc( const string &n ) : ProcNode( n ) {}
  bool IsSpecialForm() const { return true; }
};

class LambdaProc : public ProcNode {
public:
  vector<string> mParams;
  vector<Node *> mBody;
  Environment *mEnv;
  bool mAnonymous;
  LambdaProc( const string &n, const vector<string> &p, const vector<Node *> &b, Environment *e, bool anon )
    : ProcNode( n ), mParams( p ), mBody( b ), mEnv( e ), mAnonymous( anon ) {}
  bool IsLambda() const { return true; }
};

class Environment {
public:
  unordered_map<string, Node *> mVars;
  Environment *mParent;
  explicit Environment( Environment *parent ) : mParent( parent ) {}

  Node *Lookup( const string &name ) {
    for ( Environment *e = this ; e != NULL ; e = e->mParent ) {
      unordered_map<string, Node *>::iterator it = e->mVars.find( name );
      if ( it != e->mVars.end() ) return it->second;
    } // for

    return NULL;
  } // Lookup()

  Environment *FindOwner( const string &name ) {
    for ( Environment *e = this ; e != NULL ; e = e->mParent )
      if ( e->mVars.count( name ) ) return e;
    return NULL;
  } // FindOwner()

  void Define( const string &name, Node *v ) { mVars[name] = v; }
};

// ============================================================================
// Errors / signals
// ============================================================================

class SchemeError {
public:
  string mMessage; // full text, ending with '\n'
  explicit SchemeError( const string &m ) : mMessage( m ) {}
  virtual ~SchemeError() {}
};

class SyntaxError : public SchemeError {
public:
  explicit SyntaxError( const string &m ) : SchemeError( m ) {}
};

class EofSignal {};
class ExitSignal {};

// ============================================================================
// Printer
// ============================================================================

class Printer {
public:
  static string Pretty( Node *n ) {
    string out;
    Print( n, 0, out );
    return out;
  } // Pretty()

private:
  static void Print( Node *n, int col, string &out ) {
    if ( !n->IsCons() ) {
      out += n->AtomText();
      out += "\n";
      return;
    } // if

    out += "( ";
    ConsNode *c = ( ConsNode * ) n;
    Print( c->mCar, col + 2, out );
    Node *rest = c->mCdr;
    while ( rest->IsCons() ) {
      ConsNode *rc = ( ConsNode * ) rest;
      out += string( col + 2, ' ' );
      Print( rc->mCar, col + 2, out );
      rest = rc->mCdr;
    } // while

    if ( !rest->IsNil() ) {
      out += string( col + 2, ' ' );
      out += ".\n";
      out += string( col + 2, ' ' );
      Print( rest, col + 2, out );
    } // if

    out += string( col, ' ' );
    out += ")\n";
  } // Print()
};

// ============================================================================
// Scanner & Parser
// ============================================================================

enum TokenType { T_LP, T_RP, T_DOT, T_QUOTE, T_INT, T_FLOAT, T_STRING, T_NIL, T_T, T_SYMBOL };

class Token {
public:
  TokenType mType;
  string mText;   // raw text
  string mValue;  // processed string value
  int mLine;
  int mCol;
};

class Scanner {
public:
  explicit Scanner( const string &buf ) : mBuf( buf ), mPos( 0 ), mLine( 1 ), mCol( 0 ) {}

  bool AtEof() const { return mPos >= mBuf.size(); }

  void SkipFirstLine() {
    while ( !AtEof() && mBuf[mPos] != '\n' ) mPos++;
    if ( !AtEof() ) mPos++;
    mLine = 1;
    mCol = 0;
  } // SkipFirstLine()

  // returns false at EOF
  bool SkipSpaces() {
    while ( !AtEof() ) {
      char c = mBuf[mPos];
      if ( c == ';' ) {
        while ( !AtEof() && mBuf[mPos] != '\n' ) Get();
      } // if
      else if ( isspace( ( unsigned char ) c ) ) Get();
      else return true;
    } // while

    return false;
  } // SkipSpaces()

  Token NextToken() {
    if ( !SkipSpaces() ) throw EofSignal();
    Token t;
    char c = Get();
    t.mLine = mLine;
    t.mCol = mCol;
    if ( c == '(' ) { t.mType = T_LP; t.mText = "("; return t; }
    if ( c == ')' ) { t.mType = T_RP; t.mText = ")"; return t; }
    if ( c == '\'' ) { t.mType = T_QUOTE; t.mText = "'"; return t; }
    if ( c == '"' ) {
      string val, raw = "\"";
      while ( true ) {
        if ( AtEof() || mBuf[mPos] == '\n' ) {
          char buf[200];
          sprintf( buf, "ERROR (no closing quote) : END-OF-LINE encountered at Line %d Column %d\n",
                   mLine, mCol + 1 );
          throw SyntaxError( buf );
        } // if

        char d = Get();
        raw += d;
        if ( d == '"' ) break;
        if ( d == '\\' && !AtEof() ) {
          char e = mBuf[mPos];
          if ( e == 'n' ) { Get(); raw += e; val += '\n'; }
          else if ( e == 't' ) { Get(); raw += e; val += '\t'; }
          else if ( e == '"' ) { Get(); raw += e; val += '"'; }
          else if ( e == '\\' ) { Get(); raw += e; val += '\\'; }
          else val += d;
        } // if
        else val += d;
      } // while

      t.mType = T_STRING;
      t.mText = raw;
      t.mValue = val;
      return t;
    } // if

    string s( 1, c );
    while ( !AtEof() ) {
      char d = mBuf[mPos];
      if ( isspace( ( unsigned char ) d ) || d == '(' || d == ')' || d == '\'' || d == '"' || d == ';' )
        break;
      s += Get();
    } // while

    t.mText = s;
    t.mType = Classify( s );
    return t;
  } // NextToken()

  // After a complete S-expression has been read.
  void FinishSExp() {
    mLine = 1;
    mCol = 0;
    size_t p = mPos;
    while ( p < mBuf.size() && ( mBuf[p] == ' ' || mBuf[p] == '\t' || mBuf[p] == '\r' ) ) p++;
    if ( p >= mBuf.size() || mBuf[p] == '\n' || mBuf[p] == ';' ) {
      while ( p < mBuf.size() && mBuf[p] != '\n' ) p++;
      if ( p < mBuf.size() ) p++;
      mPos = p;
    } // if
  } // FinishSExp()

  void SkipRestOfLine() {
    while ( !AtEof() && mBuf[mPos] != '\n' ) mPos++;
    if ( !AtEof() ) mPos++;
    mLine = 1;
    mCol = 0;
  } // SkipRestOfLine()

private:
  string mBuf;
  size_t mPos;
  int mLine;
  int mCol;

  char Get() {
    char c = mBuf[mPos++];
    if ( c == '\n' ) {
      mLine++;
      mCol = 0;
    } // if
    else mCol++;
    return c;
  } // Get()

  static TokenType Classify( const string &s ) {
    if ( s == "." ) return T_DOT;
    if ( s == "nil" || s == "#f" ) return T_NIL;
    if ( s == "t" || s == "#t" ) return T_T;
    size_t i = 0;
    if ( s[0] == '+' || s[0] == '-' ) i = 1;
    int digitsBefore = 0, digitsAfter = 0, dots = 0;
    bool ok = i < s.size();
    for ( size_t k = i ; k < s.size() && ok ; k++ ) {
      if ( isdigit( ( unsigned char ) s[k] ) ) {
        if ( dots ) digitsAfter++;
        else digitsBefore++;
      } // if
      else if ( s[k] == '.' ) {
        dots++;
        if ( dots > 1 ) ok = false;
      } // else if
      else ok = false;
    } // for

    if ( ok && digitsBefore + digitsAfter > 0 ) return dots ? T_FLOAT : T_INT;
    return T_SYMBOL;
  } // Classify()
};

class Parser {
public:
  explicit Parser( Scanner &sc ) : mScanner( sc ), mHasPeek( false ) {}

  // Reads one S-expression; throws SyntaxError or EofSignal.
  Node *ReadSExp() {
    mHasPeek = false;
    try {
      Node *n = ParseSExp();
      mScanner.FinishSExp();
      return n;
    } // try
    catch ( SyntaxError &e ) {
      mHasPeek = false;
      mScanner.SkipRestOfLine();
      throw;
    } // catch
  } // ReadSExp()

private:
  Scanner &mScanner;
  bool mHasPeek;
  Token mPeek;

  Token &Peek() {
    if ( !mHasPeek ) {
      mPeek = mScanner.NextToken();
      mHasPeek = true;
    } // if

    return mPeek;
  } // Peek()

  Token Next() {
    Peek();
    mHasPeek = false;
    return mPeek;
  } // Next()

  static string Where( const Token &t ) {
    char buf[100];
    sprintf( buf, "Line %d Column %d", t.mLine, t.mCol );
    return buf;
  } // Where()

  Node *ParseSExp() {
    Token t = Next();
    switch ( t.mType ) {
      case T_INT: return new IntNode( strtoll( t.mText.c_str(), NULL, 10 ) );
      case T_FLOAT: return new FloatNode( strtod( t.mText.c_str(), NULL ) );
      case T_STRING: return new StringNode( t.mValue );
      case T_NIL: return new NilNode();
      case T_T: return new TrueNode();
      case T_SYMBOL: return new SymbolNode( t.mText );
      case T_QUOTE: {
        Node *inner = ParseSExp();
        return new ConsNode( new SymbolNode( "quote" ), new ConsNode( inner, new NilNode() ) );
      } // case
      case T_LP: {
        if ( Peek().mType == T_RP ) {
          Next();
          return new NilNode();
        } // if

        vector<Node *> items;
        items.push_back( ParseSExp() );
        Node *tail = new NilNode();
        while ( true ) {
          Token &p = Peek();
          if ( p.mType == T_RP ) {
            Next();
            break;
          } // if

          if ( p.mType == T_DOT ) {
            Next();
            tail = ParseSExp();
            Token r = Next();
            if ( r.mType != T_RP )
              throw SyntaxError( "ERROR (unexpected token) : ')' expected when token at " + Where( r ) +
                                 " is >>" + r.mText + "<<\n" );
            break;
          } // if

          items.push_back( ParseSExp() );
        } // while

        Node *res = tail;
        for ( int i = ( int ) items.size() - 1 ; i >= 0 ; i-- ) res = new ConsNode( items[i], res );
        return res;
      } // case
      default:
        throw SyntaxError( "ERROR (unexpected token) : atom or '(' expected when token at " + Where( t ) +
                           " is >>" + t.mText + "<<\n" );
    } // switch
  } // ParseSExp()
};

// ============================================================================
// Evaluator
// ============================================================================

class Evaluator {
public:
  Evaluator( Parser &parser, string &out ) : mParser( parser ), mOut( out ), mVerbose( true ) {
    mGlobal = new Environment( NULL );
    InstallBuiltins();
  } // Evaluator()

  Node *EvalTop( Node *expr ) { return Eval( expr, mGlobal, true ); }

  static bool HasValue( Node *n ) { return n != NULL && !n->Is( K_VOID ); }

private:
  Parser &mParser;
  string &mOut;
  bool mVerbose;
  Environment *mGlobal;
  map<string, Node *> mBuiltins;

  // ---------------------------------------------------------------- helpers
  static Node *Nil() { return new NilNode(); }
  static Node *True() { return new TrueNode(); }
  static Node *Bool( bool b ) { return b ? True() : Nil(); }

  static bool IsProperList( Node *n ) {
    while ( n->IsCons() ) n = ( ( ConsNode * ) n )->mCdr;
    return n->IsNil();
  } // IsProperList()

  static vector<Node *> ListToVector( Node *n ) {
    vector<Node *> v;
    while ( n->IsCons() ) {
      v.push_back( ( ( ConsNode * ) n )->mCar );
      n = ( ( ConsNode * ) n )->mCdr;
    } // while

    return v;
  } // ListToVector()

  static Node *Car( Node *n ) { return ( ( ConsNode * ) n )->mCar; }
  static Node *Cdr( Node *n ) { return ( ( ConsNode * ) n )->mCdr; }

  bool IsPrimitiveName( const string &s ) const { return mBuiltins.count( s ) > 0; }

  bool IsUserSymbol( Node *n ) const {
    return n->Is( K_SYMBOL ) && !IsPrimitiveName( ( ( SymbolNode * ) n )->mName );
  } // IsUserSymbol()

  static SchemeError Err( const string &head, Node *n ) {
    return SchemeError( "ERROR (" + head + ") : " + Printer::Pretty( n ) );
  } // Err()

  // Proj. 2 reports every missing value as "no return value"; Proj. 3+ distinguish the context.
  static string NoValueHead( const string &proj3Head ) {
#if PROJECT == 2
    return "no return value";
#else
    return proj3Head;
#endif
  } // NoValueHead()

  static SchemeError ErrName( const string &head, const string &name ) {
    return SchemeError( "ERROR (" + head + ") : " + name + "\n" );
  } // ErrName()

  static double NumVal( Node *n ) {
    if ( n->Is( K_INT ) ) return ( double ) ( ( IntNode * ) n )->mValue;
    return ( ( FloatNode * ) n )->mValue;
  } // NumVal()

  static bool Eqv( Node *a, Node *b ) {
    if ( a == b ) return true;
    if ( a->Kind() != b->Kind() ) return false;
    switch ( a->Kind() ) {
      case K_INT: return ( ( IntNode * ) a )->mValue == ( ( IntNode * ) b )->mValue;
      case K_FLOAT: return ( ( FloatNode * ) a )->mValue == ( ( FloatNode * ) b )->mValue;
      case K_SYMBOL: return ( ( SymbolNode * ) a )->mName == ( ( SymbolNode * ) b )->mName;
      case K_NIL:
      case K_T: return true;
      default: return false;
    } // switch
  } // Eqv()

  static bool Equal( Node *a, Node *b ) {
    if ( Eqv( a, b ) ) return true;
    if ( a->IsCons() && b->IsCons() )
      return Equal( Car( a ), Car( b ) ) && Equal( Cdr( a ), Cdr( b ) );
    if ( a->IsStringLike() && b->IsStringLike() && a->Kind() == b->Kind() )
      return ( ( StringNode * ) a )->mValue == ( ( StringNode * ) b )->mValue;
    return false;
  } // Equal()

  void Add( const string &name, int mn, int mx, PrimitiveProc::Impl impl ) {
    mBuiltins[name] = new PrimitiveProc( name, mn, mx, impl );
  } // Add()

  void AddSpecial( const string &name ) { mBuiltins[name] = new SpecialFormProc( name ); }

  void ResetGlobal() {
    mGlobal->mVars.clear();
    for ( map<string, Node *>::iterator it = mBuiltins.begin() ; it != mBuiltins.end() ; ++it )
      mGlobal->Define( it->first, it->second );
  } // ResetGlobal()

  void CheckNumbers( const string &name, vector<Node *> &a ) {
    for ( size_t i = 0 ; i < a.size() ; i++ )
      if ( !a[i]->IsNumber() ) throw Err( name + " with incorrect argument type", a[i] );
  } // CheckNumbers()

  void CheckStrings( const string &name, vector<Node *> &a ) {
    for ( size_t i = 0 ; i < a.size() ; i++ )
      if ( !a[i]->IsStringLike() ) throw Err( name + " with incorrect argument type", a[i] );
  } // CheckStrings()

  static bool AllInt( vector<Node *> &a ) {
    for ( size_t i = 0 ; i < a.size() ; i++ )
      if ( !a[i]->Is( K_INT ) ) return false;
    return true;
  } // AllInt()

  Node *Arith( const string &op, vector<Node *> &a ) {
    CheckNumbers( op, a );
    if ( op == "/" ) {
      for ( size_t i = 1 ; i < a.size() ; i++ )
        if ( NumVal( a[i] ) == 0 ) throw ErrName( "division by zero", "/" );
    } // if

    if ( AllInt( a ) ) {
      long long r = ( ( IntNode * ) a[0] )->mValue;
      for ( size_t i = 1 ; i < a.size() ; i++ ) {
        long long v = ( ( IntNode * ) a[i] )->mValue;
        if ( op == "+" ) r += v;
        else if ( op == "-" ) r -= v;
        else if ( op == "*" ) r *= v;
        else r /= v;
      } // for

      return new IntNode( r );
    } // if

    double r = NumVal( a[0] );
    for ( size_t i = 1 ; i < a.size() ; i++ ) {
      double v = NumVal( a[i] );
      if ( op == "+" ) r += v;
      else if ( op == "-" ) r -= v;
      else if ( op == "*" ) r *= v;
      else r /= v;
    } // for

    return new FloatNode( r );
  } // Arith()

  Node *Compare( const string &op, vector<Node *> &a ) {
    CheckNumbers( op, a );
    bool ok = true;
    for ( size_t i = 0 ; i + 1 < a.size() ; i++ ) {
      double x = NumVal( a[i] ), y = NumVal( a[i + 1] );
      bool r;
      if ( op == ">" ) r = x > y;
      else if ( op == ">=" ) r = x >= y;
      else if ( op == "<" ) r = x < y;
      else if ( op == "<=" ) r = x <= y;
      else r = x == y;
      if ( !r ) ok = false;
    } // for

    return Bool( ok );
  } // Compare()

  Node *StrCompare( const string &op, vector<Node *> &a ) {
    CheckStrings( op, a );
    bool ok = true;
    for ( size_t i = 0 ; i + 1 < a.size() ; i++ ) {
      const string &x = ( ( StringNode * ) a[i] )->mValue;
      const string &y = ( ( StringNode * ) a[i + 1] )->mValue;
      bool r;
      if ( op == "string>?" ) r = x > y;
      else if ( op == "string<?" ) r = x < y;
      else r = x == y;
      if ( !r ) ok = false;
    } // for

    return Bool( ok );
  } // StrCompare()

  void InstallBuiltins() {
    const char *specials[] = { "quote", "and", "or", "begin", "if", "cond", "define", "lambda", "set!", "let" };
    for ( size_t i = 0 ; i < sizeof( specials ) / sizeof( specials[0] ) ; i++ ) AddSpecial( specials[i] );

    Add( "cons", 2, 2, []( vector<Node *> &a ) -> Node * { return new ConsNode( a[0], a[1] ); } );
    Add( "list", 0, -1, []( vector<Node *> &a ) -> Node * {
      Node *r = new NilNode();
      for ( int i = ( int ) a.size() - 1 ; i >= 0 ; i-- ) r = new ConsNode( a[i], r );
      return r;
    } );
    Add( "car", 1, 1, []( vector<Node *> &a ) -> Node * {
      if ( !a[0]->IsCons() ) throw Err( "car with incorrect argument type", a[0] );
      return Car( a[0] );
    } );
    Add( "cdr", 1, 1, []( vector<Node *> &a ) -> Node * {
      if ( !a[0]->IsCons() ) throw Err( "cdr with incorrect argument type", a[0] );
      return Cdr( a[0] );
    } );
    Add( "atom?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( !a[0]->IsCons() ); } );
    Add( "pair?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->IsCons() ); } );
    Add( "list?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( IsProperList( a[0] ) ); } );
    Add( "null?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->IsNil() ); } );
    Add( "integer?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->Is( K_INT ) ); } );
    Add( "real?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->IsNumber() ); } );
    Add( "number?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->IsNumber() ); } );
    Add( "string?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->Is( K_STRING ) ); } );
    Add( "boolean?", 1, 1, []( vector<Node *> &a ) -> Node * {
      return Bool( a[0]->IsNil() || a[0]->Is( K_T ) );
    } );
    Add( "symbol?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->Is( K_SYMBOL ) ); } );
    const char *ariths[] = { "+", "-", "*", "/" };
    for ( int i = 0 ; i < 4 ; i++ ) {
      string op = ariths[i];
      Add( op, 2, -1, [this, op]( vector<Node *> &a ) -> Node * { return Arith( op, a ); } );
    } // for

    Add( "not", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->IsNil() ); } );
    const char *cmps[] = { ">", ">=", "<", "<=", "=" };
    for ( int i = 0 ; i < 5 ; i++ ) {
      string op = cmps[i];
      Add( op, 2, -1, [this, op]( vector<Node *> &a ) -> Node * { return Compare( op, a ); } );
    } // for

    Add( "string-append", 2, -1, [this]( vector<Node *> &a ) -> Node * {
      CheckStrings( "string-append", a );
      string s;
      for ( size_t i = 0 ; i < a.size() ; i++ ) s += ( ( StringNode * ) a[i] )->mValue;
      return new StringNode( s );
    } );
    const char *scmps[] = { "string>?", "string<?", "string=?" };
    for ( int i = 0 ; i < 3 ; i++ ) {
      string op = scmps[i];
      Add( op, 2, -1, [this, op]( vector<Node *> &a ) -> Node * { return StrCompare( op, a ); } );
    } // for

    Add( "eqv?", 2, 2, []( vector<Node *> &a ) -> Node * { return Bool( Eqv( a[0], a[1] ) ); } );
    Add( "equal?", 2, 2, []( vector<Node *> &a ) -> Node * { return Bool( Equal( a[0], a[1] ) ); } );
    Add( "clean-environment", 0, 0, [this]( vector<Node *> &a ) -> Node * {
      ResetGlobal();
      if ( mVerbose ) mOut += "environment cleaned\n";
      return new VoidNode();
    } );
    Add( "exit", 0, 0, []( vector<Node *> &a ) -> Node * { throw ExitSignal(); } );
    Add( "verbose", 1, 1, [this]( vector<Node *> &a ) -> Node * {
      mVerbose = !a[0]->IsNil();
      return Bool( mVerbose );
    } );
    Add( "verbose?", 0, 0, [this]( vector<Node *> &a ) -> Node * { return Bool( mVerbose ); } );
    Add( "create-error-object", 1, 1, []( vector<Node *> &a ) -> Node * {
      if ( !a[0]->IsStringLike() ) throw Err( "create-error-object with incorrect argument type", a[0] );
      return new ErrorObjNode( ( ( StringNode * ) a[0] )->mValue );
    } );
    Add( "error-object?", 1, 1, []( vector<Node *> &a ) -> Node * { return Bool( a[0]->Is( K_ERROROBJ ) ); } );
    Add( "read", 0, 0, [this]( vector<Node *> &a ) -> Node * {
      try {
        return mParser.ReadSExp();
      } // try
      catch ( SyntaxError &e ) {
        string m = e.mMessage;
        if ( !m.empty() && m[m.size() - 1] == '\n' ) m.erase( m.size() - 1 );
        return new ErrorObjNode( m );
      } // catch
    } );
    Add( "write", 1, 1, [this]( vector<Node *> &a ) -> Node * {
      string s = Printer::Pretty( a[0] );
      s.erase( s.size() - 1 );
      mOut += s;
      return a[0];
    } );
    Add( "display-string", 1, 1, [this]( vector<Node *> &a ) -> Node * {
      if ( !a[0]->IsStringLike() ) throw Err( "display-string with incorrect argument type", a[0] );
      mOut += ( ( StringNode * ) a[0] )->mValue;
      return a[0];
    } );
    Add( "newline", 0, 0, [this]( vector<Node *> &a ) -> Node * {
      mOut += "\n";
      return Nil();
    } );
    Add( "eval", 1, 1, [this]( vector<Node *> &a ) -> Node * { return Eval( a[0], mGlobal, true ); } );
    Add( "symbol->string", 1, 1, []( vector<Node *> &a ) -> Node * {
      if ( !a[0]->Is( K_SYMBOL ) ) throw Err( "symbol->string with incorrect argument type", a[0] );
      return new StringNode( ( ( SymbolNode * ) a[0] )->mName );
    } );
    Add( "number->string", 1, 1, []( vector<Node *> &a ) -> Node * {
      if ( !a[0]->IsNumber() ) throw Err( "number->string with incorrect argument type", a[0] );
      return new StringNode( a[0]->AtomText() );
    } );
    ResetGlobal();
  } // InstallBuiltins()

  // ---------------------------------------------------------------- eval
  Node *Eval( Node *e, Environment *env, bool top ) {
    if ( e->Is( K_SYMBOL ) ) {
      Node *v = env->Lookup( ( ( SymbolNode * ) e )->mName );
      if ( v == NULL ) throw ErrName( "unbound symbol", ( ( SymbolNode * ) e )->mName );
      return v;
    } // if

    if ( !e->IsCons() ) return e;
    if ( !IsProperList( e ) ) throw Err( "non-list", e );

    Node *head = Car( e );
    Node *fn = NULL;
    bool viaSymbol = false;
    if ( head->Is( K_SYMBOL ) ) {
      fn = env->Lookup( ( ( SymbolNode * ) head )->mName );
      if ( fn == NULL ) throw ErrName( "unbound symbol", ( ( SymbolNode * ) head )->mName );
      if ( !fn->Is( K_PROC ) ) throw Err( "attempt to apply non-function", fn );
      viaSymbol = true;
    } // if
    else if ( head->IsCons() ) {
      fn = Eval( head, env, false );
      if ( !HasValue( fn ) ) throw Err( "no return value", head );
      if ( !fn->Is( K_PROC ) ) throw Err( "attempt to apply non-function", fn );
    } // else if
    else throw Err( "attempt to apply non-function", head );

    ProcNode *proc = ( ProcNode * ) fn;
    vector<Node *> args = ListToVector( Cdr( e ) );

    if ( !top ) {
      if ( proc->mName == "define" && proc->IsSpecialForm() ) throw SchemeError( "ERROR (level of DEFINE)\n" );
      if ( proc->mName == "clean-environment" && !proc->IsLambda() )
        throw SchemeError( "ERROR (level of CLEAN-ENVIRONMENT)\n" );
      if ( proc->mName == "exit" && !proc->IsLambda() ) throw SchemeError( "ERROR (level of EXIT)\n" );
    } // if

    if ( proc->IsSpecialForm() ) return EvalSpecial( proc->mName, e, args, env );

    if ( proc->IsLambda() ) {
      LambdaProc *lp = ( LambdaProc * ) proc;
      if ( args.size() != lp->mParams.size() ) {
        string name = lp->mName;
        if ( lp->mAnonymous ) name = "lambda";
        throw ErrName( "incorrect number of arguments", name );
      } // if

      vector<Node *> vals = EvalArgs( args, env );
      Environment *frame = new Environment( SCOPE_MODE == 0 ? lp->mEnv : ( SCOPE_MODE == 1 ? env : mGlobal ) );
      for ( size_t i = 0 ; i < vals.size() ; i++ ) frame->Define( lp->mParams[i], vals[i] );
      Node *result = NULL;
      for ( size_t i = 0 ; i < lp->mBody.size() ; i++ ) result = Eval( lp->mBody[i], frame, false );
      return result;
    } // if

    PrimitiveProc *pp = ( PrimitiveProc * ) proc;
    if ( !pp->ArgCountOk( ( int ) args.size() ) ) throw ErrName( "incorrect number of arguments", pp->mName );
    vector<Node *> vals = EvalArgs( args, env );
    return pp->mImpl( vals );
  } // Eval()

  vector<Node *> EvalArgs( vector<Node *> &args, Environment *env ) {
    vector<Node *> vals;
    for ( size_t i = 0 ; i < args.size() ; i++ ) {
      Node *v = Eval( args[i], env, false );
      if ( !HasValue( v ) ) throw Err( NoValueHead( "unbound parameter" ), args[i] );
      vals.push_back( v );
    } // for

    return vals;
  } // EvalArgs()

  Node *EvalBody( vector<Node *> &body, size_t from, Environment *env ) {
    Node *r = NULL;
    for ( size_t i = from ; i < body.size() ; i++ ) r = Eval( body[i], env, false );
    return r;
  } // EvalBody()

  bool SymbolListOk( Node *lst, vector<string> &names ) {
    if ( !IsProperList( lst ) ) return false;
    vector<Node *> v = ListToVector( lst );
    for ( size_t i = 0 ; i < v.size() ; i++ ) {
      if ( !IsUserSymbol( v[i] ) ) return false;
      names.push_back( ( ( SymbolNode * ) v[i] )->mName );
    } // for

    return true;
  } // SymbolListOk()

  Node *EvalSpecial( const string &name, Node *e, vector<Node *> &args, Environment *env ) {
    if ( name == "quote" ) {
      if ( args.size() != 1 ) throw ErrName( "incorrect number of arguments", "quote" );
      return args[0];
    } // if

    if ( name == "define" ) return EvalDefine( e, args, env );

    if ( name == "set!" ) {
      if ( args.size() != 2 || !IsUserSymbol( args[0] ) ) throw Err( "SET! format", e );
      Node *v = Eval( args[1], env, false );
      if ( !HasValue( v ) ) throw Err( "no return value", args[1] );
      string sym = ( ( SymbolNode * ) args[0] )->mName;
      Environment *owner = env->FindOwner( sym );
      if ( owner == NULL ) owner = mGlobal;
      owner->Define( sym, v );
      return v;
    } // if

    if ( name == "lambda" ) {
      vector<string> params;
      if ( args.size() < 2 || !SymbolListOk( args[0], params ) ) throw Err( "LAMBDA format", e );
      vector<Node *> body( args.begin() + 1, args.end() );
      return new LambdaProc( "lambda", params, body, env, true );
    } // if

    if ( name == "let" ) {
      bool ok = args.size() >= 2 && IsProperList( args[0] );
      vector<Node *> pairs;
      if ( ok ) pairs = ListToVector( args[0] );
      for ( size_t i = 0 ; ok && i < pairs.size() ; i++ ) {
        Node *p = pairs[i];
        if ( !p->IsCons() || !IsProperList( p ) || ListToVector( p ).size() != 2 || !IsUserSymbol( Car( p ) ) )
          ok = false;
      } // for

      if ( !ok ) throw Err( "LET format", e );
      Environment *frame = new Environment( env );
      for ( size_t i = 0 ; i < pairs.size() ; i++ ) {
        Node *expr = Car( Cdr( pairs[i] ) );
        Node *v = Eval( expr, env, false );
        if ( !HasValue( v ) ) throw Err( "no return value", expr );
        frame->Define( ( ( SymbolNode * ) Car( pairs[i] ) )->mName, v );
      } // for

      return EvalBody( args, 1, frame );
    } // if

    if ( name == "cond" ) {
      bool ok = args.size() >= 1;
      for ( size_t i = 0 ; ok && i < args.size() ; i++ ) {
        if ( !args[i]->IsCons() || !IsProperList( args[i] ) || ListToVector( args[i] ).size() < 2 ) ok = false;
      } // for

      if ( !ok ) throw Err( "COND format", e );
      for ( size_t i = 0 ; i < args.size() ; i++ ) {
        vector<Node *> clause = ListToVector( args[i] );
        Node *test = clause[0];
        bool pass;
        if ( i + 1 == args.size() && test->Is( K_SYMBOL ) && ( ( SymbolNode * ) test )->mName == "else" )
          pass = true;
        else {
          Node *tv = Eval( test, env, false );
          if ( !HasValue( tv ) ) throw Err( NoValueHead( "unbound test-condition" ), test );
          pass = !tv->IsNil();
        } // else

        if ( pass ) return EvalBody( clause, 1, env );
      } // for

      return NULL;
    } // if

    if ( name == "if" ) {
      if ( args.size() != 2 && args.size() != 3 ) throw ErrName( "incorrect number of arguments", "if" );
      Node *tv = Eval( args[0], env, false );
      if ( !HasValue( tv ) ) throw Err( NoValueHead( "unbound test-condition" ), args[0] );
      if ( !tv->IsNil() ) return Eval( args[1], env, false );
      if ( args.size() == 3 ) return Eval( args[2], env, false );
      return NULL;
    } // if

    if ( name == "and" || name == "or" ) {
      if ( args.size() < 2 ) throw ErrName( "incorrect number of arguments", name );
      Node *v = NULL;
      for ( size_t i = 0 ; i < args.size() ; i++ ) {
        v = Eval( args[i], env, false );
        if ( !HasValue( v ) ) throw Err( NoValueHead( "unbound condition" ), args[i] );
        if ( name == "and" && v->IsNil() ) return v;
        if ( name == "or" && !v->IsNil() ) return v;
      } // for

      return v;
    } // if

    // begin
    if ( args.size() < 1 ) throw ErrName( "incorrect number of arguments", "begin" );
    return EvalBody( args, 0, env );
  } // EvalSpecial()

  Node *EvalDefine( Node *e, vector<Node *> &args, Environment *env ) {
    if ( args.size() == 2 && IsUserSymbol( args[0] ) ) {
      Node *v = Eval( args[1], env, false );
      if ( !HasValue( v ) ) throw Err( "no return value", args[1] );
      string sym = ( ( SymbolNode * ) args[0] )->mName;
      mGlobal->Define( sym, v );
      if ( mVerbose ) mOut += sym + " defined\n";
      return new VoidNode();
    } // if

    vector<string> names;
    if ( args.size() >= 2 && args[0]->IsCons() && SymbolListOk( args[0], names ) ) {
      string fname = names[0];
      vector<string> params( names.begin() + 1, names.end() );
      vector<Node *> body( args.begin() + 1, args.end() );
      mGlobal->Define( fname, new LambdaProc( fname, params, body, env, false ) );
      if ( mVerbose ) mOut += fname + " defined\n";
      return new VoidNode();
    } // if

    throw Err( "DEFINE format", e );
  } // EvalDefine()
};

// ============================================================================
// Interpreter (REPL)
// ============================================================================

class Interpreter {
public:
  explicit Interpreter( const string &input )
    : mScanner( input ), mParser( mScanner ), mEvaluator( mParser, mOut ) {}

  void Run() {
    mScanner.SkipFirstLine();
    mOut += "Welcome to OurScheme!\n";
    bool eof = false;
    while ( true ) {
      mOut += "\n> ";
      Node *expr;
      try {
        expr = mParser.ReadSExp();
      } // try
      catch ( SyntaxError &e ) {
        mOut += e.mMessage;
        Flush();
        continue;
      } // catch
      catch ( EofSignal & ) {
        eof = true;
        break;
      } // catch

#if PROJECT == 1
      if ( IsExitForm( expr ) ) break;
      mOut += Printer::Pretty( expr );
#else
      try {
        Node *r = mEvaluator.EvalTop( expr );
        if ( r == NULL ) mOut += "ERROR (no return value) : " + Printer::Pretty( expr );
        else if ( Evaluator::HasValue( r ) ) mOut += Printer::Pretty( r );
      } // try
      catch ( SchemeError &e ) {
        mOut += e.mMessage;
      } // catch
      catch ( ExitSignal & ) {
        break;
      } // catch
      catch ( EofSignal & ) {
        eof = true;
        break;
      } // catch
#endif
      Flush();
    } // while

    if ( eof ) mOut += "ERROR (no more input) : END-OF-FILE encountered";
    mOut += "\nThanks for using OurScheme!";
    Flush();
  } // Run()

private:
  string mOut;
  Scanner mScanner;
  Parser mParser;
  Evaluator mEvaluator;

  void Flush() {
    fwrite( mOut.data(), 1, mOut.size(), stdout );
    mOut.clear();
  } // Flush()

  static bool IsExitForm( Node *n ) {
    if ( !n->IsCons() ) return false;
    ConsNode *c = ( ConsNode * ) n;
    return c->mCar->Is( K_SYMBOL ) && ( ( SymbolNode * ) c->mCar )->mName == "exit" && c->mCdr->IsNil();
  } // IsExitForm()
};

int main() {
  string input( ( istreambuf_iterator<char>( cin ) ), istreambuf_iterator<char>() );
  Interpreter interp( input );
  interp.Run();
  return 0;
} // main()
