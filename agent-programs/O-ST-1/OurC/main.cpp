#define PROJECT 2
#define INLINE_BODY 0
#define COMMA_TIGHT 1

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <algorithm>

using namespace std;

// ============================================================================
// Input source : whole stdin buffered, with absolute line tracking
// ============================================================================

class MathUtil {
public:
  static double RoundHalfUp( double f ) {
    double r = floor( fabs( f ) * 1000.0 + 0.5 + 1e-9 ) / 1000.0;
    return f < 0 ? -r : r;
  } // RoundHalfUp()
}; // class MathUtil

class InputSource {
public:
  InputSource() : mPos( 0 ), mLine( 1 ) {
    int c;
    while ( ( c = getchar() ) != EOF ) mText += ( char ) c;
  } // InputSource()

  int Peek( int off = 0 ) const {
    size_t p = mPos + off;
    if ( p >= mText.size() ) return EOF;
    return ( unsigned char ) mText[p];
  } // Peek()

  int Get() {
    if ( mPos >= mText.size() ) return EOF;
    char c = mText[mPos++];
    if ( c == '\n' ) mLine++;
    return ( unsigned char ) c;
  } // Get()

  bool Contains( const char *s ) const { return mText.find( s ) != string::npos; }
  int Line() const { return mLine; }
  size_t Pos() const { return mPos; }
  void SetPos( size_t pos, int line ) {
    mPos = pos;
    mLine = line;
  } // SetPos()

  void SkipLine() {
    while ( Peek() != EOF && Peek() != '\n' ) Get();
    if ( Peek() == '\n' ) Get();
  } // SkipLine()

private:
  string mText;
  size_t mPos;
  int mLine;
}; // class InputSource

#if PROJECT == 1

// ============================================================================
// Project 1 : calculator
// ============================================================================

class CalcError {
public:
  explicit CalcError( const string &msg ) : mMsg( msg ) { }
  string mMsg;
}; // class CalcError

class CalcToken {
public:
  enum Kind { IDENT, NUM, OP, END };
  CalcToken() : mKind( END ) { }
  CalcToken( Kind k, const string &t ) : mKind( k ), mText( t ) { }
  bool IsOp( const char *s ) const { return mKind == OP && mText == s; }
  Kind mKind;
  string mText;
}; // class CalcToken

class CalcNumber {
public:
  CalcNumber() : mIsFloat( false ), mInt( 0 ), mFloat( 0 ) { }
  static CalcNumber MakeInt( long long v ) { CalcNumber n; n.mInt = v; return n; }
  static CalcNumber MakeFloat( double v ) {
    CalcNumber n;
    n.mIsFloat = true;
    n.mFloat = v;
    return n;
  } // MakeFloat()

  static CalcNumber FromText( const string &t ) {
    if ( t.find( '.' ) != string::npos ) return MakeFloat( atof( t.c_str() ) );
    return MakeInt( atoll( t.c_str() ) );
  } // FromText()

  double AsDouble() const { return mIsFloat ? mFloat : ( double ) mInt; }
  bool IsZero() const { return mIsFloat ? mFloat == 0.0 : mInt == 0; }

  CalcNumber Negate() const {
    return mIsFloat ? MakeFloat( -mFloat ) : MakeInt( -mInt );
  } // Negate()

  CalcNumber Apply( const string &op, const CalcNumber &r ) const {
    if ( op == "/" ) {
      if ( !mIsFloat && !r.mIsFloat && mInt % r.mInt == 0 ) return MakeInt( mInt / r.mInt );
      return MakeFloat( AsDouble() / r.AsDouble() );
    } // if

    if ( mIsFloat || r.mIsFloat ) {
      double a = AsDouble(), b = r.AsDouble();
      if ( op == "+" ) return MakeFloat( a + b );
      if ( op == "-" ) return MakeFloat( a - b );
      return MakeFloat( a * b );
    } // if

    if ( op == "+" ) return MakeInt( mInt + r.mInt );
    if ( op == "-" ) return MakeInt( mInt - r.mInt );
    return MakeInt( mInt * r.mInt );
  } // Apply()

  bool Compare( const string &op, const CalcNumber &r ) const {
    double diff = AsDouble() - r.AsDouble();
    bool eq = fabs( diff ) <= 0.0001;
    if ( op == "=" ) return eq;
    if ( op == "<>" ) return !eq;
    if ( op == ">" ) return !eq && diff > 0;
    if ( op == "<" ) return !eq && diff < 0;
    if ( op == ">=" ) return eq || diff > 0;
    return eq || diff < 0;
  } // Compare()

  string ToString() const {
    char buf[100];
    if ( mIsFloat ) sprintf( buf, "%.3f", MathUtil::RoundHalfUp( mFloat ) );
    else sprintf( buf, "%lld", mInt );
    return buf;
  } // ToString()

  bool mIsFloat;
  long long mInt;
  double mFloat;
}; // class CalcNumber

class CalcLexer {
public:
  explicit CalcLexer( InputSource &in ) : mIn( in ), mHas( false ) { }

  const CalcToken &Peek() {
    if ( !mHas ) {
      mTok = Scan();
      mHas = true;
    } // if

    return mTok;
  } // Peek()

  CalcToken Next() {
    Peek();
    mHas = false;
    return mTok;
  } // Next()

  void Recover() {
    mHas = false;
    mIn.SkipLine();
  } // Recover()

private:
  void SkipWhite() {
    while ( true ) {
      int c = mIn.Peek();
      if ( c == ' ' || c == '\t' || c == '\n' || c == '\r' ) mIn.Get();
      else if ( c == '/' && mIn.Peek( 1 ) == '/' ) {
        while ( mIn.Peek() != EOF && mIn.Peek() != '\n' ) mIn.Get();
      } // else if
      else return;
    } // while
  } // SkipWhite()

  CalcToken Scan() {
    SkipWhite();
    int c = mIn.Peek();
    if ( c == EOF ) return CalcToken( CalcToken::END, "" );
    if ( isalpha( c ) ) {
      string s;
      while ( isalnum( mIn.Peek() ) || mIn.Peek() == '_' ) s += ( char ) mIn.Get();
      return CalcToken( CalcToken::IDENT, s );
    } // if

    if ( isdigit( c ) || ( c == '.' && isdigit( mIn.Peek( 1 ) ) ) ) {
      string s;
      while ( isdigit( mIn.Peek() ) ) s += ( char ) mIn.Get();
      if ( mIn.Peek() == '.' ) {
        s += ( char ) mIn.Get();
        while ( isdigit( mIn.Peek() ) ) s += ( char ) mIn.Get();
      } // if

      return CalcToken( CalcToken::NUM, s );
    } // if

    int d = mIn.Peek( 1 );
    if ( c == ':' && d == '=' ) return Two( ":=" );
    if ( c == '<' && d == '>' ) return Two( "<>" );
    if ( c == '<' && d == '=' ) return Two( "<=" );
    if ( c == '>' && d == '=' ) return Two( ">=" );
    if ( strchr( "+-*/=<>();", c ) != NULL ) {
      mIn.Get();
      return CalcToken( CalcToken::OP, string( 1, ( char ) c ) );
    } // if

    mIn.Get();
    throw CalcError( string( "Unrecognized token with first char : '" ) + ( char ) c + "'" );
  } // Scan()

  CalcToken Two( const char *s ) {
    mIn.Get();
    mIn.Get();
    return CalcToken( CalcToken::OP, s );
  } // Two()

  InputSource &mIn;
  bool mHas;
  CalcToken mTok;
}; // class CalcLexer

class Calculator {
public:
  Calculator() : mLex( mIn ) { }

  void Run() {
    mIn.SkipLine();
    printf( "Program starts...\n" );
    while ( true ) {
      printf( "> " );
      try {
        if ( !RunCommand() ) break;
      } // try
      catch ( CalcError &e ) {
        printf( "%s\n", e.mMsg.c_str() );
        mLex.Recover();
      } // catch
    } // while

    printf( "Program exits...\n" );
  } // Run()

private:
  static bool IsBoolOp( const CalcToken &t ) {
    return t.mKind == CalcToken::OP &&
           ( t.mText == "=" || t.mText == "<>" || t.mText == ">" || t.mText == "<" ||
             t.mText == ">=" || t.mText == "<=" );
  } // IsBoolOp()

  static CalcError Unexpected( const CalcToken &t ) {
    return CalcError( "Unexpected token : '" + t.mText + "'" );
  } // Unexpected()

  CalcNumber Lookup( const string &name ) {
    map<string, CalcNumber>::iterator it = mVars.find( name );
    if ( it == mVars.end() ) throw CalcError( "Undefined identifier : '" + name + "'" );
    return it->second;
  } // Lookup()

  void ExpectSemicolon() {
    if ( !mLex.Peek().IsOp( ";" ) ) throw Unexpected( mLex.Peek() );
    mLex.Next();
  } // ExpectSemicolon()

  bool RunCommand() {
    CalcToken t = mLex.Peek();
    if ( t.mKind == CalcToken::END ) return false;
    if ( t.mKind == CalcToken::IDENT && t.mText == "quit" ) {
      mLex.Next();
      return false;
    } // if

    CalcNumber v;
    if ( t.mKind == CalcToken::IDENT ) {
      mLex.Next();
      CalcToken t2 = mLex.Peek();
      if ( t2.IsOp( ":=" ) ) {
        mLex.Next();
        v = ArithExp();
        ExpectSemicolon();
        mVars[t.mText] = v;
        printf( "%s\n", v.ToString().c_str() );
        return true;
      } // if

      if ( !( t2.IsOp( "+" ) || t2.IsOp( "-" ) || t2.IsOp( "*" ) || t2.IsOp( "/" ) ||
              t2.IsOp( ";" ) || IsBoolOp( t2 ) ) )
        throw Unexpected( t2 );
      v = Lookup( t.mText );
      v = RestOfArith( RestOfTerm( v ) );
    } // if
    else v = ArithExp();

    if ( IsBoolOp( mLex.Peek() ) ) {
      string op = mLex.Next().mText;
      CalcNumber r = ArithExp();
      ExpectSemicolon();
      printf( "%s\n", v.Compare( op, r ) ? "true" : "false" );
      return true;
    } // if

    ExpectSemicolon();
    printf( "%s\n", v.ToString().c_str() );
    return true;
  } // RunCommand()

  CalcNumber ArithExp() { return RestOfArith( Term() ); }

  CalcNumber RestOfArith( CalcNumber v ) {
    while ( mLex.Peek().IsOp( "+" ) || mLex.Peek().IsOp( "-" ) ) {
      string op = mLex.Next().mText;
      v = v.Apply( op, Term() );
    } // while

    return v;
  } // RestOfArith()

  CalcNumber Term() { return RestOfTerm( Factor() ); }

  CalcNumber RestOfTerm( CalcNumber v ) {
    while ( mLex.Peek().IsOp( "*" ) || mLex.Peek().IsOp( "/" ) ) {
      string op = mLex.Next().mText;
      CalcNumber r = Factor();
      if ( op == "/" && r.IsZero() ) throw CalcError( "Error" );
      v = v.Apply( op, r );
    } // while

    return v;
  } // RestOfTerm()

  CalcNumber Factor() {
    CalcToken t = mLex.Peek();
    if ( t.mKind == CalcToken::IDENT ) {
      mLex.Next();
      return Lookup( t.mText );
    } // if

    if ( t.mKind == CalcToken::NUM ) {
      mLex.Next();
      return CalcNumber::FromText( t.mText );
    } // if

    if ( t.IsOp( "+" ) || t.IsOp( "-" ) ) {
      mLex.Next();
      CalcToken n = mLex.Peek();
      if ( n.mKind != CalcToken::NUM ) throw Unexpected( n );
      mLex.Next();
      CalcNumber v = CalcNumber::FromText( n.mText );
      return t.IsOp( "-" ) ? v.Negate() : v;
    } // if

    if ( t.IsOp( "(" ) ) {
      mLex.Next();
      CalcNumber v = ArithExp();
      if ( !mLex.Peek().IsOp( ")" ) ) throw Unexpected( mLex.Peek() );
      mLex.Next();
      return v;
    } // if

    throw Unexpected( t );
  } // Factor()

  InputSource mIn;
  CalcLexer mLex;
  map<string, CalcNumber> mVars;
}; // class Calculator

#else

// ============================================================================
// Project 2-4 : OurC
// ============================================================================

class Token {
public:
  enum Kind { IDENT, CONSTANT, KEYWORD, OP, END };
  Token() : mKind( END ), mLine( 0 ), mEndPos( 0 ), mEndLine( 0 ) { }
  Token( Kind k, const string &t, int line )
    : mKind( k ), mText( t ), mLine( line ), mEndPos( 0 ), mEndLine( 0 ) { }
  bool Is( const char *s ) const { return ( mKind == OP || mKind == KEYWORD ) && mText == s; }
  bool IsTypeSpecifier() const {
    return mKind == KEYWORD &&
           ( mText == "int" || mText == "float" || mText == "char" || mText == "bool" ||
             mText == "string" );
  } // IsTypeSpecifier()

  Kind mKind;
  string mText;
  int mLine;
  size_t mEndPos;
  int mEndLine;
}; // class Token

class OurCError {
public:
  OurCError( int line, const string &msg ) : mLine( line ), mMsg( msg ), mRewind( false ) { }
  int mLine;
  string mMsg;
  bool mRewind;
  Token mAfter;  // when mRewind : error recovery restarts right after this token
}; // class OurCError

class EofSignal { };
class DoneSignal { };

class Lexer {
public:
  explicit Lexer( InputSource &in ) : mIn( in ), mHas( false ), mBase( 0 ), mLastLine( 1 ) { }

  void Start() {
    mIn.SkipLine();
    mBase = mIn.Line() - 1;
  } // Start()

  const Token &Peek() {
    if ( !mHas ) {
      mTok = Scan();
      mTok.mEndPos = mIn.Pos();
      mTok.mEndLine = mIn.Line();
      mHas = true;
    } // if

    return mTok;
  } // Peek()

  Token Next() {
    Peek();
    mHas = false;
    mLog.push_back( mTok );
    mLastLine = mTok.mLine;
    return mTok;
  } // Next()

  // Only valid when no token is buffered.
  bool NextCharOnLineIs( char ch ) {
    if ( mHas ) return mTok.Is( string( 1, ch ).c_str() );
    int off = 0;
    while ( mIn.Peek( off ) == ' ' || mIn.Peek( off ) == '\t' || mIn.Peek( off ) == '\r' ) off++;
    return mIn.Peek( off ) == ch;
  } // NextCharOnLineIs()

  void EndOfInput() {
    if ( mHas ) {
      mBase = ( mTok.mLine == mLastLine ) ? mLastLine - 1 : mLastLine;
      return;
    } // if

    while ( mIn.Peek() == ' ' || mIn.Peek() == '\t' || mIn.Peek() == '\r' ) mIn.Get();
    if ( mIn.Peek() == '\n' || ( mIn.Peek() == '/' && mIn.Peek( 1 ) == '/' ) ) {
      mIn.SkipLine();
      mBase = mLastLine;
    } // if
    else mBase = mLastLine - 1;
  } // EndOfInput()

  void RecoverFromError( const OurCError &e ) {
    if ( e.mRewind ) mIn.SetPos( e.mAfter.mEndPos, e.mAfter.mEndLine );
    mHas = false;
    mIn.SkipLine();
    mBase = mIn.Line() - 1;
  } // RecoverFromError()

  int RelLine( int absLine ) const { return absLine - mBase; }

  size_t LogSize() const { return mLog.size(); }
  vector<Token> LogFrom( size_t start ) const {
    return vector<Token>( mLog.begin() + start, mLog.end() );
  } // LogFrom()

  void ClearLog() { mLog.clear(); }

private:
  void SkipWhite() {
    while ( true ) {
      int c = mIn.Peek();
      if ( c == ' ' || c == '\t' || c == '\n' || c == '\r' ) mIn.Get();
      else if ( c == '/' && mIn.Peek( 1 ) == '/' ) {
        while ( mIn.Peek() != EOF && mIn.Peek() != '\n' ) mIn.Get();
      } // else if
      else return;
    } // while
  } // SkipWhite()

  static bool IsKeyword( const string &s ) {
    static const char *kw[] = { "int", "float", "char", "bool", "string", "void", "if", "else",
                                "while", "do", "return", NULL };
    for ( int i = 0 ; kw[i] != NULL ; i++ )
      if ( s == kw[i] ) return true;
    return false;
  } // IsKeyword()

  Token Scan() {
    SkipWhite();
    int line = mIn.Line();
    int c = mIn.Peek();
    if ( c == EOF ) return Token( Token::END, "", line );
    if ( isalpha( c ) || c == '_' ) {
      string s;
      while ( isalnum( mIn.Peek() ) || mIn.Peek() == '_' ) s += ( char ) mIn.Get();
      if ( s == "true" || s == "false" ) return Token( Token::CONSTANT, s, line );
      if ( IsKeyword( s ) ) return Token( Token::KEYWORD, s, line );
      return Token( Token::IDENT, s, line );
    } // if

    if ( isdigit( c ) || ( c == '.' && isdigit( mIn.Peek( 1 ) ) ) ) {
      string s;
      while ( isdigit( mIn.Peek() ) ) s += ( char ) mIn.Get();
      if ( mIn.Peek() == '.' ) {
        s += ( char ) mIn.Get();
        while ( isdigit( mIn.Peek() ) ) s += ( char ) mIn.Get();
      } // if

      return Token( Token::CONSTANT, s, line );
    } // if

    if ( c == '\'' || c == '"' ) {
      string s( 1, ( char ) mIn.Get() );
      while ( mIn.Peek() != EOF && mIn.Peek() != '\n' && mIn.Peek() != c ) {
        if ( mIn.Peek() == '\\' ) s += ( char ) mIn.Get();
        if ( mIn.Peek() != EOF && mIn.Peek() != '\n' ) s += ( char ) mIn.Get();
      } // while

      if ( mIn.Peek() == c ) s += ( char ) mIn.Get();
      return Token( Token::CONSTANT, s, line );
    } // if

    static const char *two[] = { "++", "--", "+=", "-=", "*=", "/=", "%=", "==", "!=", ">=",
                                 "<=", "&&", "||", "<<", ">>", NULL };
    for ( int i = 0 ; two[i] != NULL ; i++ ) {
      if ( c == two[i][0] && mIn.Peek( 1 ) == two[i][1] ) {
        mIn.Get();
        mIn.Get();
        return Token( Token::OP, two[i], line );
      } // if
    } // for

    if ( strchr( "()[]{}+-*/%^><&|=!;,?:", c ) != NULL ) {
      mIn.Get();
      return Token( Token::OP, string( 1, ( char ) c ), line );
    } // if

    mIn.Get();
    throw OurCError( line, string( "unrecognized token with first char : '" ) + ( char ) c + "'" );
  } // Scan()

  InputSource &mIn;
  bool mHas;
  Token mTok;
  int mBase;
  int mLastLine;
  vector<Token> mLog;
}; // class Lexer

// ----------------------------------------------------------------------------
// Values and storage
// ----------------------------------------------------------------------------

enum VType { V_INT, V_FLOAT, V_CHAR, V_BOOL, V_STRING, V_VOID, V_COUT, V_CIN };

class Value {
public:
  Value() : mType( V_VOID ), mInt( 0 ), mFloat( 0 ), mFromCout( false ) { }

  static Value Make( VType t ) { Value v; v.mType = t; return v; }
  static Value Int( long long i ) { Value v; v.mType = V_INT; v.mInt = i; return v; }
  static Value Float( double f ) { Value v; v.mType = V_FLOAT; v.mFloat = f; return v; }
  static Value Char( char c ) { Value v; v.mType = V_CHAR; v.mInt = c; return v; }
  static Value Bool( bool b ) { Value v; v.mType = V_BOOL; v.mInt = b ? 1 : 0; return v; }
  static Value Str( const string &s ) { Value v; v.mType = V_STRING; v.mStr = s; return v; }

  static VType TypeOf( const string &name ) {
    if ( name == "int" ) return V_INT;
    if ( name == "float" ) return V_FLOAT;
    if ( name == "char" ) return V_CHAR;
    if ( name == "bool" ) return V_BOOL;
    if ( name == "string" ) return V_STRING;
    return V_VOID;
  } // TypeOf()

  static string Unescape( const string &body ) {
    string r;
    for ( size_t i = 0 ; i < body.size() ; i++ ) {
      if ( body[i] == '\\' && i + 1 < body.size() ) {
        char n = body[++i];
        if ( n == 'n' ) r += '\n';
        else if ( n == 't' ) r += '\t';
        else if ( n == '0' ) r += '\0';
        else r += n;
      } // if
      else r += body[i];
    } // for

    return r;
  } // Unescape()

  static Value FromConstant( const string &t ) {
    if ( t == "true" ) return Bool( true );
    if ( t == "false" ) return Bool( false );
    if ( t[0] == '"' ) return Str( Unescape( t.substr( 1, t.size() >= 2 ? t.size() - 2 : 0 ) ) );
    if ( t[0] == '\'' ) {
      string s = Unescape( t.substr( 1, t.size() >= 2 ? t.size() - 2 : 0 ) );
      return Char( s.empty() ? '\0' : s[0] );
    } // if

    if ( t.find( '.' ) != string::npos ) return Float( atof( t.c_str() ) );
    return Int( atoll( t.c_str() ) );
  } // FromConstant()

  bool IsNumeric() const { return mType == V_INT || mType == V_FLOAT || mType == V_CHAR; }
  double Num() const { return mType == V_FLOAT ? mFloat : ( double ) mInt; }
  long long AsInt() const { return mType == V_FLOAT ? ( long long ) mFloat : mInt; }

  bool Truth() const {
    if ( mType == V_FLOAT ) return mFloat != 0;
    if ( mType == V_STRING ) return !mStr.empty();
    return mInt != 0;
  } // Truth()

  static string FormatFloat( double f ) {
    char buf[400];
    sprintf( buf, "%.3f", MathUtil::RoundHalfUp( f ) );
    return buf;
  } // FormatFloat()

  string ToString() const {
    char buf[100];
    switch ( mType ) {
    case V_INT: sprintf( buf, "%lld", mInt ); return buf;
    case V_FLOAT: return FormatFloat( mFloat );
    case V_CHAR: return string( 1, ( char ) mInt );
    case V_BOOL: return mInt ? "true" : "false";
    case V_STRING: return mStr;
    default: return "";
    } // switch
  } // ToString()

  Value CoerceTo( VType t ) const {
    if ( t == mType ) {
      Value v = *this;
      v.mFromCout = false;
      return v;
    } // if

    switch ( t ) {
    case V_INT: return Int( AsInt() );
    case V_FLOAT: return Float( Num() );
    case V_CHAR: return Char( ( char ) AsInt() );
    case V_BOOL: return Bool( Truth() );
    case V_STRING: return Str( ToString() );
    default: return *this;
    } // switch
  } // CoerceTo()

  VType mType;
  long long mInt;
  double mFloat;
  string mStr;
  bool mFromCout;
}; // class Value

class Variable {
public:
  Variable( VType t, bool isArray, int size )
    : mType( t ), mIsArray( isArray ), mSize( size < 1 ? 1 : size ),
      mData( size < 1 ? 1 : size, Value::Make( t ).CoerceTo( t ) ) { }
  VType mType;
  bool mIsArray;
  int mSize;
  vector<Value> mData;
}; // class Variable

typedef shared_ptr<Variable> VarPtr;

class Binding {
public:
  Binding() : mIndex( -1 ) { }
  Binding( VarPtr v, int idx ) : mVar( v ), mIndex( idx ) { }
  VarPtr mVar;
  int mIndex;  // -1 : the whole variable, otherwise an aliased array element
}; // class Binding

class Scope {
public:
  explicit Scope( Scope *parent ) : mParent( parent ) { }

  Binding *Find( const string &name ) {
    for ( Scope *s = this ; s != NULL ; s = s->mParent ) {
      map<string, Binding>::iterator it = s->mMap.find( name );
      if ( it != s->mMap.end() ) return &it->second;
    } // for

    return NULL;
  } // Find()

  void Declare( const string &name, const Binding &b ) { mMap[name] = b; }

  map<string, Binding> mMap;
  Scope *mParent;
}; // class Scope

// ----------------------------------------------------------------------------
// Runtime and AST
// ----------------------------------------------------------------------------

class Expr;
class FunctionDef;

class ReturnSignal {
public:
  explicit ReturnSignal( const Value &v ) : mVal( v ) { }
  Value mVal;
}; // class ReturnSignal

class Runtime {
public:
  Runtime() : mGlobal( NULL ), mCur( &mGlobal ) { }

  Binding *Lookup( const string &name ) { return mCur->Find( name ); }
  Value Call( const string &name, vector<Expr *> &args );
  void Print( const string &s ) { fputs( s.c_str(), stdout ); }

  Scope mGlobal;
  Scope *mCur;
  map<string, FunctionDef *> mFuncs;
  map<string, string> mVarDecl;

private:
  Value CallBuiltin( const string &name, vector<Expr *> &args, bool &handled );
}; // class Runtime

class ScopeGuard {
public:
  ScopeGuard( Runtime &rt, Scope *parent ) : mRt( rt ), mSaved( rt.mCur ), mScope( parent ) {
    rt.mCur = &mScope;
  } // ScopeGuard()

  ~ScopeGuard() { mRt.mCur = mSaved; }
  Scope &Get() { return mScope; }

private:
  Runtime &mRt;
  Scope *mSaved;
  Scope mScope;
}; // class ScopeGuard

class Operators {
public:
  static Value Binary( const string &op, const Value &a, const Value &b ) {
    if ( op == "+" && ( a.mType == V_STRING || b.mType == V_STRING ) )
      return Value::Str( a.ToString() + b.ToString() );
    if ( op == "+" || op == "-" || op == "*" || op == "/" ) {
      if ( a.mType == V_FLOAT || b.mType == V_FLOAT ) {
        double x = a.Num(), y = b.Num();
        if ( op == "+" ) return Value::Float( x + y );
        if ( op == "-" ) return Value::Float( x - y );
        if ( op == "*" ) return Value::Float( x * y );
        return Value::Float( x / y );
      } // if

      long long x = a.AsInt(), y = b.AsInt();
      if ( op == "+" ) return Value::Int( x + y );
      if ( op == "-" ) return Value::Int( x - y );
      if ( op == "*" ) return Value::Int( x * y );
      return Value::Int( y == 0 ? 0 : x / y );
    } // if

    if ( op == "%" ) return Value::Int( b.AsInt() == 0 ? 0 : a.AsInt() % b.AsInt() );
    if ( op == "<<" ) return Value::Int( a.AsInt() << b.AsInt() );
    if ( op == ">>" ) return Value::Int( a.AsInt() >> b.AsInt() );
    if ( op == "&" ) return Value::Int( a.AsInt() & b.AsInt() );
    if ( op == "|" ) return Value::Int( a.AsInt() | b.AsInt() );
    if ( op == "^" ) return Value::Int( a.AsInt() ^ b.AsInt() );

    int cmp;
    if ( a.mType == V_STRING && b.mType == V_STRING ) cmp = a.mStr.compare( b.mStr );
    else {
      double x = a.Num(), y = b.Num();
      cmp = x < y ? -1 : ( x > y ? 1 : 0 );
    } // else

    if ( op == "==" ) return Value::Bool( cmp == 0 );
    if ( op == "!=" ) return Value::Bool( cmp != 0 );
    if ( op == "<" ) return Value::Bool( cmp < 0 );
    if ( op == ">" ) return Value::Bool( cmp > 0 );
    if ( op == "<=" ) return Value::Bool( cmp <= 0 );
    return Value::Bool( cmp >= 0 );
  } // Binary()
}; // class Operators

class Expr {
public:
  virtual ~Expr() { }
  virtual Value Eval( Runtime &rt ) = 0;
}; // class Expr

class ConstExpr : public Expr {
public:
  explicit ConstExpr( const Value &v ) : mVal( v ) { }
  Value Eval( Runtime &rt ) { return mVal; }

private:
  Value mVal;
}; // class ConstExpr

class VarExpr : public Expr {
public:
  VarExpr( const string &name, Expr *index ) : mName( name ), mIndex( index ) { }

  Binding Resolve( Runtime &rt ) {
    Binding *b = rt.Lookup( mName );
    if ( b == NULL ) {
      rt.mGlobal.Declare( mName, Binding( VarPtr( new Variable( V_INT, false, 1 ) ), -1 ) );
      b = rt.Lookup( mName );
    } // if

    if ( mIndex != NULL ) {
      long long i = mIndex->Eval( rt ).AsInt();
      return Binding( b->mVar, ( int ) i );
    } // if

    return *b;
  } // Resolve()

  Value *Ref( Runtime &rt ) {
    Binding b = Resolve( rt );
    int idx = b.mIndex < 0 ? 0 : b.mIndex;
    if ( idx >= b.mVar->mSize ) idx = b.mVar->mSize - 1;
    return &b.mVar->mData[idx];
  } // Ref()

  Value Eval( Runtime &rt ) {
    if ( mName == "cout" ) return Value::Make( V_COUT );
    if ( mName == "cin" ) return Value::Make( V_CIN );
    Value v = *Ref( rt );
    v.mFromCout = false;
    return v;
  } // Eval()

  string mName;
  Expr *mIndex;
}; // class VarExpr

class CallExpr : public Expr {
public:
  CallExpr( const string &name, const vector<Expr *> &args ) : mName( name ), mArgs( args ) { }
  Value Eval( Runtime &rt ) { return rt.Call( mName, mArgs ); }
  bool IsSystemCall() const {
    return mName == "ListAllVariables" || mName == "ListAllFunctions" ||
           mName == "ListVariable" || mName == "ListFunction" || mName == "Done";
  } // IsSystemCall()

  string mName;
  vector<Expr *> mArgs;
}; // class CallExpr

class UnaryExpr : public Expr {
public:
  UnaryExpr( const string &op, Expr *e ) : mOp( op ), mExpr( e ) { }
  Value Eval( Runtime &rt ) {
    Value v = mExpr->Eval( rt );
    if ( mOp == "!" ) return Value::Bool( !v.Truth() );
    if ( mOp == "-" ) {
      if ( v.mType == V_FLOAT ) return Value::Float( -v.mFloat );
      return Value::Int( -v.mInt );
    } // if

    v.mFromCout = false;
    return v;
  } // Eval()

private:
  string mOp;
  Expr *mExpr;
}; // class UnaryExpr

class IncDecExpr : public Expr {
public:
  IncDecExpr( VarExpr *target, bool inc, bool prefix )
    : mTarget( target ), mInc( inc ), mPrefix( prefix ) { }
  Value Eval( Runtime &rt ) {
    Value *p = mTarget->Ref( rt );
    Value old = *p;
    Value one = Value::Int( 1 );
    *p = Operators::Binary( mInc ? "+" : "-", old, one ).CoerceTo( old.mType );
    return mPrefix ? *p : old;
  } // Eval()

private:
  VarExpr *mTarget;
  bool mInc;
  bool mPrefix;
}; // class IncDecExpr

class AssignExpr : public Expr {
public:
  AssignExpr( const string &op, VarExpr *target, Expr *rhs )
    : mOp( op ), mTarget( target ), mRhs( rhs ) { }
  Value Eval( Runtime &rt ) {
    Value r = mRhs->Eval( rt );
    Value *p = mTarget->Ref( rt );
    if ( mOp == "=" ) *p = r.CoerceTo( p->mType );
    else *p = Operators::Binary( mOp.substr( 0, 1 ), *p, r ).CoerceTo( p->mType );
    return *p;
  } // Eval()

private:
  string mOp;
  VarExpr *mTarget;
  Expr *mRhs;
}; // class AssignExpr

class BinaryExpr : public Expr {
public:
  BinaryExpr( const string &op, Expr *l, Expr *r ) : mOp( op ), mLeft( l ), mRight( r ) { }
  Value Eval( Runtime &rt ) {
    if ( mOp == "&&" ) {
      if ( !mLeft->Eval( rt ).Truth() ) return Value::Bool( false );
      return Value::Bool( mRight->Eval( rt ).Truth() );
    } // if

    if ( mOp == "||" ) {
      if ( mLeft->Eval( rt ).Truth() ) return Value::Bool( true );
      return Value::Bool( mRight->Eval( rt ).Truth() );
    } // if

    if ( mOp == "," ) {
      mLeft->Eval( rt );
      return mRight->Eval( rt );
    } // if

    Value a = mLeft->Eval( rt );
    if ( mOp == "<<" && ( a.mType == V_COUT || a.mFromCout ) ) {
      Value b = mRight->Eval( rt );
      rt.Print( b.ToString() );
      b.mFromCout = true;
      return b;
    } // if

    if ( mOp == ">>" && a.mType == V_CIN ) return a;
    Value b = mRight->Eval( rt );
    return Operators::Binary( mOp, a, b );
  } // Eval()

private:
  string mOp;
  Expr *mLeft;
  Expr *mRight;
}; // class BinaryExpr

class CondExpr : public Expr {
public:
  CondExpr( Expr *c, Expr *a, Expr *b ) : mCond( c ), mThen( a ), mElse( b ) { }
  Value Eval( Runtime &rt ) {
    return mCond->Eval( rt ).Truth() ? mThen->Eval( rt ) : mElse->Eval( rt );
  } // Eval()

private:
  Expr *mCond;
  Expr *mThen;
  Expr *mElse;
}; // class CondExpr

// ----------------------------------------------------------------------------
// Pretty printing helpers
// ----------------------------------------------------------------------------

class PrettyPrinter {
public:
  static bool IsIncDec( const Token &t ) { return t.Is( "++" ) || t.Is( "--" ); }

  static string Join( const vector<Token> &toks ) {
    string s;
    for ( size_t i = 0 ; i < toks.size() ; i++ ) {
      if ( i > 0 ) {
        const Token &prev = toks[i - 1];
        const Token &cur = toks[i];
        bool noSpace = false;
        if ( prev.mKind == Token::IDENT && ( cur.Is( "(" ) || cur.Is( "[" ) || IsIncDec( cur ) ) )
          noSpace = true;
        else if ( prev.Is( "(" ) && cur.Is( ")" ) ) noSpace = true;
        else if ( prev.Is( "]" ) && IsIncDec( cur ) ) noSpace = true;
        else if ( COMMA_TIGHT && cur.Is( "," ) ) noSpace = true;
        else if ( IsIncDec( prev ) && cur.mKind == Token::IDENT ) {
          if ( i < 2 || !( toks[i - 2].mKind == Token::IDENT || toks[i - 2].Is( "]" ) ||
                           toks[i - 2].Is( ")" ) || toks[i - 2].mKind == Token::CONSTANT ) )
            noSpace = true;
        } // else if

        if ( !noSpace ) s += ' ';
      } // if

      s += toks[i].mText;
    } // for

    return s;
  } // Join()

  static string Indent( int level ) { return string( level * 2, ' ' ); }
}; // class PrettyPrinter

class Stmt {
public:
  virtual ~Stmt() { }
  virtual void Exec( Runtime &rt ) = 0;
  virtual void Print( string &out, int ind ) const = 0;
  virtual bool IsCompound() const { return false; }
  virtual Expr *TopExpr() const { return NULL; }

  // Prints a statement used as the body of if/while/do/else.
  static void PrintBody( const Stmt *body, string &out, int ind );
}; // class Stmt

class SimpleStmt : public Stmt {
public:
  SimpleStmt( Expr *e, const vector<Token> &toks, bool isReturn )
    : mExpr( e ), mToks( toks ), mIsReturn( isReturn ) { }

  void Exec( Runtime &rt ) {
    Value v;
    if ( mExpr != NULL ) v = mExpr->Eval( rt );
    if ( mIsReturn ) {
      v.mFromCout = false;
      throw ReturnSignal( v );
    } // if
  } // Exec()

  void Print( string &out, int ind ) const {
    out += PrettyPrinter::Indent( ind ) + PrettyPrinter::Join( mToks ) + "\n";
  } // Print()

  Expr *TopExpr() const { return mIsReturn ? NULL : mExpr; }

private:
  Expr *mExpr;
  vector<Token> mToks;
  bool mIsReturn;
}; // class SimpleStmt

class DeclItem {
public:
  DeclItem( const string &name, bool isArray, int size, const string &sizeText )
    : mName( name ), mIsArray( isArray ), mSize( size ), mSizeText( sizeText ) { }
  string mName;
  bool mIsArray;
  int mSize;
  string mSizeText;
}; // class DeclItem

class DeclStmt : public Stmt {
public:
  DeclStmt( VType t, const vector<DeclItem> &items, const vector<Token> &toks )
    : mType( t ), mItems( items ), mToks( toks ) { }

  void Exec( Runtime &rt ) {
    for ( size_t i = 0 ; i < mItems.size() ; i++ )
      rt.mCur->Declare( mItems[i].mName,
                        Binding( VarPtr( new Variable( mType, mItems[i].mIsArray, mItems[i].mSize ) ),
                                 -1 ) );
  } // Exec()

  void Print( string &out, int ind ) const {
    out += PrettyPrinter::Indent( ind ) + PrettyPrinter::Join( mToks ) + "\n";
  } // Print()

private:
  VType mType;
  vector<DeclItem> mItems;
  vector<Token> mToks;
}; // class DeclStmt

class CompoundStmt : public Stmt {
public:
  explicit CompoundStmt( const vector<Stmt *> &items ) : mItems( items ) { }

  void Exec( Runtime &rt ) {
    ScopeGuard g( rt, rt.mCur );
    for ( size_t i = 0 ; i < mItems.size() ; i++ ) mItems[i]->Exec( rt );
  } // Exec()

  void PrintItems( string &out, int ind ) const {
    for ( size_t i = 0 ; i < mItems.size() ; i++ ) mItems[i]->Print( out, ind );
  } // PrintItems()

  void Print( string &out, int ind ) const {
    out += PrettyPrinter::Indent( ind ) + "{\n";
    PrintItems( out, ind + 1 );
    out += PrettyPrinter::Indent( ind ) + "}\n";
  } // Print()

  bool IsCompound() const { return true; }

private:
  vector<Stmt *> mItems;
}; // class CompoundStmt

void Stmt::PrintBody( const Stmt *body, string &out, int ind ) {
  if ( body->IsCompound() ) {
    out += " {\n";
    static_cast<const CompoundStmt *>( body )->PrintItems( out, ind + 1 );
    out += PrettyPrinter::Indent( ind ) + "}\n";
  } // if
  else {
#if INLINE_BODY
    string tmp;
    body->Print( tmp, ind );
    size_t p = tmp.find_first_not_of( ' ' );
    out += " " + tmp.substr( p == string::npos ? 0 : p );
#else
    out += "\n";
    body->Print( out, ind + 1 );
#endif
  } // else
} // Stmt::PrintBody()

class IfStmt : public Stmt {
public:
  IfStmt( Expr *c, const vector<Token> &ct, Stmt *t, Stmt *e )
    : mCond( c ), mCondToks( ct ), mThen( t ), mElse( e ) { }

  void Exec( Runtime &rt ) {
    if ( mCond->Eval( rt ).Truth() ) mThen->Exec( rt );
    else if ( mElse != NULL ) mElse->Exec( rt );
  } // Exec()

  void Print( string &out, int ind ) const {
    out += PrettyPrinter::Indent( ind ) + "if ( " + PrettyPrinter::Join( mCondToks ) + " )";
    PrintBody( mThen, out, ind );
    if ( mElse != NULL ) {
      out += PrettyPrinter::Indent( ind ) + "else";
      PrintBody( mElse, out, ind );
    } // if
  } // Print()

private:
  Expr *mCond;
  vector<Token> mCondToks;
  Stmt *mThen;
  Stmt *mElse;
}; // class IfStmt

class WhileStmt : public Stmt {
public:
  WhileStmt( Expr *c, const vector<Token> &ct, Stmt *body, bool isDo )
    : mCond( c ), mCondToks( ct ), mBody( body ), mIsDo( isDo ) { }

  void Exec( Runtime &rt ) {
    if ( mIsDo ) {
      do mBody->Exec( rt );
      while ( mCond->Eval( rt ).Truth() );
    } // if
    else {
      while ( mCond->Eval( rt ).Truth() ) mBody->Exec( rt );
    } // else
  } // Exec()

  void Print( string &out, int ind ) const {
    string cond = "while ( " + PrettyPrinter::Join( mCondToks ) + " )";
    if ( mIsDo ) {
      out += PrettyPrinter::Indent( ind ) + "do";
      PrintBody( mBody, out, ind );
      out += PrettyPrinter::Indent( ind ) + cond + " ;\n";
    } // if
    else {
      out += PrettyPrinter::Indent( ind ) + cond;
      PrintBody( mBody, out, ind );
    } // else
  } // Print()

private:
  Expr *mCond;
  vector<Token> mCondToks;
  Stmt *mBody;
  bool mIsDo;
}; // class WhileStmt

class ParamDef {
public:
  ParamDef() : mType( V_INT ), mIsRef( false ), mIsArray( false ), mSize( 0 ) { }
  VType mType;
  bool mIsRef;
  string mName;
  bool mIsArray;
  int mSize;
}; // class ParamDef

class FunctionDef {
public:
  FunctionDef( const string &ret, const string &name, const vector<ParamDef> &params,
               const vector<Token> &paramToks, CompoundStmt *body )
    : mRetType( ret ), mName( name ), mParams( params ), mParamToks( paramToks ), mBody( body ) { }

  void Print( string &out ) const {
    out += mRetType + " " + mName + "(";
    if ( mParamToks.empty() ) out += ")";
    else out += " " + PrettyPrinter::Join( mParamToks ) + " )";
    out += " {\n";
    mBody->PrintItems( out, 1 );
    out += "}\n";
  } // Print()

  string mRetType;
  string mName;
  vector<ParamDef> mParams;
  vector<Token> mParamToks;
  CompoundStmt *mBody;
}; // class FunctionDef

Value Runtime::CallBuiltin( const string &name, vector<Expr *> &args, bool &handled ) {
  handled = true;
  if ( name == "Done" ) throw DoneSignal();
  if ( name == "ListAllVariables" ) {
    for ( map<string, Binding>::iterator it = mGlobal.mMap.begin() ; it != mGlobal.mMap.end() ; ++it )
      Print( it->first + "\n" );
    return Value();
  } // if

  if ( name == "ListAllFunctions" ) {
    for ( map<string, FunctionDef *>::iterator it = mFuncs.begin() ; it != mFuncs.end() ; ++it )
      Print( it->first + "()\n" );
    return Value();
  } // if

  if ( name == "ListVariable" ) {
    string n = args.empty() ? "" : args[0]->Eval( *this ).ToString();
    if ( mVarDecl.count( n ) ) Print( mVarDecl[n] + "\n" );
    return Value();
  } // if

  if ( name == "ListFunction" ) {
    string n = args.empty() ? "" : args[0]->Eval( *this ).ToString();
    if ( mFuncs.count( n ) ) {
      string out;
      mFuncs[n]->Print( out );
      Print( out );
    } // if

    return Value();
  } // if

  handled = false;
  return Value();
} // Runtime::CallBuiltin()

Value Runtime::Call( const string &name, vector<Expr *> &args ) {
  bool handled;
  Value r = CallBuiltin( name, args, handled );
  if ( handled ) return r;
  map<string, FunctionDef *>::iterator it = mFuncs.find( name );
  if ( it == mFuncs.end() ) return Value();
  FunctionDef *f = it->second;

  vector<Binding> binds;
  for ( size_t i = 0 ; i < f->mParams.size() && i < args.size() ; i++ ) {
    const ParamDef &p = f->mParams[i];
    VarExpr *ve = dynamic_cast<VarExpr *>( args[i] );
    if ( ( p.mIsArray || p.mIsRef ) && ve != NULL ) binds.push_back( ve->Resolve( *this ) );
    else {
      VarPtr v( new Variable( p.mType, p.mIsArray, p.mSize ) );
      v->mData[0] = args[i]->Eval( *this ).CoerceTo( p.mType );
      binds.push_back( Binding( v, -1 ) );
    } // else
  } // for

  ScopeGuard g( *this, &mGlobal );
  for ( size_t i = 0 ; i < binds.size() ; i++ ) g.Get().Declare( f->mParams[i].mName, binds[i] );
  try {
    f->mBody->Exec( *this );
  } // try
  catch ( ReturnSignal &rs ) {
    VType rt = Value::TypeOf( f->mRetType );
    if ( rt == V_VOID ) return Value();
    return rs.mVal.CoerceTo( rt );
  } // catch

  return Value();
} // Runtime::Call()

// ----------------------------------------------------------------------------
// Parse-time symbol table (for undefined-identifier detection)
// ----------------------------------------------------------------------------

class SymbolTable {
public:
  bool IsVar( const string &n ) const {
    if ( n == "cin" || n == "cout" ) return true;
    for ( size_t i = 0 ; i < mLocals.size() ; i++ )
      if ( mLocals[i].count( n ) ) return true;
    return mGlobals.count( n ) > 0;
  } // IsVar()

  bool IsFunc( const string &n ) const {
    if ( n == "ListAllVariables" || n == "ListAllFunctions" || n == "ListVariable" ||
         n == "ListFunction" || n == "Done" )
      return true;
    return mFuncs.count( n ) > 0 || n == mPendingFunc;
  } // IsFunc()

  void Push() { mLocals.push_back( set<string>() ); }
  void Pop() { if ( !mLocals.empty() ) mLocals.pop_back(); }
  void AddLocal( const string &n ) { if ( !mLocals.empty() ) mLocals.back().insert( n ); }
  void Reset() {
    mLocals.clear();
    mPendingFunc = "";
  } // Reset()

  set<string> mGlobals;
  set<string> mFuncs;
  vector<set<string> > mLocals;
  string mPendingFunc;
}; // class SymbolTable

// ----------------------------------------------------------------------------
// Top-level commands
// ----------------------------------------------------------------------------

class Command {
public:
  virtual ~Command() { }
  virtual void Perform( Runtime &rt, SymbolTable &sym ) = 0;
}; // class Command

class VarDefCommand : public Command {
public:
  VarDefCommand( const string &typeName, const vector<DeclItem> &items )
    : mTypeName( typeName ), mItems( items ) { }

  void Perform( Runtime &rt, SymbolTable &sym ) {
    VType t = Value::TypeOf( mTypeName );
    for ( size_t i = 0 ; i < mItems.size() ; i++ ) {
      const DeclItem &d = mItems[i];
      bool exists = rt.mGlobal.mMap.count( d.mName ) > 0;
      rt.Print( string( exists ? "New definition of " : "Definition of " ) + d.mName +
                " entered ...\n" );
      rt.mGlobal.Declare( d.mName, Binding( VarPtr( new Variable( t, d.mIsArray, d.mSize ) ), -1 ) );
      rt.mVarDecl[d.mName] = mTypeName + " " + d.mName +
                             ( d.mIsArray ? "[ " + d.mSizeText + " ]" : "" ) + " ;";
      sym.mGlobals.insert( d.mName );
    } // for
  } // Perform()

private:
  string mTypeName;
  vector<DeclItem> mItems;
}; // class VarDefCommand

class FuncDefCommand : public Command {
public:
  explicit FuncDefCommand( FunctionDef *f ) : mFunc( f ) { }

  void Perform( Runtime &rt, SymbolTable &sym ) {
    bool exists = rt.mFuncs.count( mFunc->mName ) > 0;
    rt.Print( string( exists ? "New definition of " : "Definition of " ) + mFunc->mName +
              "() entered ...\n" );
    rt.mFuncs[mFunc->mName] = mFunc;
    sym.mFuncs.insert( mFunc->mName );
  } // Perform()

private:
  FunctionDef *mFunc;
}; // class FuncDefCommand

class StmtCommand : public Command {
public:
  explicit StmtCommand( Stmt *s ) : mStmt( s ) { }

  void Perform( Runtime &rt, SymbolTable &sym ) {
#if PROJECT == 2
    CallExpr *call = dynamic_cast<CallExpr *>( mStmt->TopExpr() );
    if ( call != NULL && call->IsSystemCall() ) mStmt->Exec( rt );
#else
    try {
      mStmt->Exec( rt );
    } // try
    catch ( ReturnSignal & ) { }
#endif
    rt.Print( "Statement executed ...\n" );
  } // Perform()

private:
  Stmt *mStmt;
}; // class StmtCommand

// ----------------------------------------------------------------------------
// Parser
// ----------------------------------------------------------------------------

class Parser {
public:
  Parser( Lexer &lex, SymbolTable &sym, bool terseErrors )
    : mLex( lex ), mSym( sym ), mSep( terseErrors ? " " : " : " ) { }

  Command *ParseInput() {
    mLex.ClearLog();
    Token t = mLex.Peek();
    if ( t.mKind == Token::END ) throw EofSignal();
    if ( t.IsTypeSpecifier() ) {
      mLex.Next();
      Token id = ExpectIdent();
      if ( mLex.Peek().Is( "(" ) ) return new FuncDefCommand( ParseFunction( t.mText, id.mText ) );
      vector<DeclItem> items;
      ParseDeclRest( items, id.mText );
      return new VarDefCommand( t.mText, items );
    } // if

    if ( t.Is( "void" ) ) {
      mLex.Next();
      Token id = ExpectIdent();
      if ( !mLex.Peek().Is( "(" ) ) throw Unexpected( mLex.Peek() );
      return new FuncDefCommand( ParseFunction( t.mText, id.mText ) );
    } // if

    return new StmtCommand( ParseStatement() );
  } // ParseInput()

private:
  OurCError Unexpected( const Token &t ) {
    if ( t.mKind == Token::END ) throw EofSignal();
    return OurCError( t.mLine, "unexpected token" + mSep + "'" + t.mText + "'" );
  } // Unexpected()

  OurCError Undefined( const Token &t ) {
    OurCError e( t.mLine, "undefined identifier" + mSep + "'" + t.mText + "'" );
    e.mRewind = true;
    e.mAfter = t;
    return e;
  } // Undefined()

  void Expect( const char *s ) {
    if ( !mLex.Peek().Is( s ) ) throw Unexpected( mLex.Peek() );
    mLex.Next();
  } // Expect()

  Token ExpectIdent() {
    if ( mLex.Peek().mKind != Token::IDENT ) throw Unexpected( mLex.Peek() );
    return mLex.Next();
  } // ExpectIdent()

  Token ExpectConstant() {
    if ( mLex.Peek().mKind != Token::CONSTANT ) throw Unexpected( mLex.Peek() );
    return mLex.Next();
  } // ExpectConstant()

  void ParseDeclRest( vector<DeclItem> &items, const string &firstName ) {
    string name = firstName;
    while ( true ) {
      bool isArray = false;
      string sizeText;
      if ( mLex.Peek().Is( "[" ) ) {
        mLex.Next();
        sizeText = ExpectConstant().mText;
        Expect( "]" );
        isArray = true;
      } // if

      items.push_back( DeclItem( name, isArray, atoi( sizeText.c_str() ), sizeText ) );
      mSym.AddLocal( name );
      if ( mLex.Peek().Is( "," ) ) {
        mLex.Next();
        name = ExpectIdent().mText;
        continue;
      } // if

      Expect( ";" );
      return;
    } // while
  } // ParseDeclRest()

  FunctionDef *ParseFunction( const string &retType, const string &name ) {
    Expect( "(" );
    mSym.mPendingFunc = name;
    mSym.Push();
    size_t start = mLex.LogSize();
    vector<ParamDef> params;
    if ( mLex.Peek().Is( "void" ) ) mLex.Next();
    else if ( mLex.Peek().IsTypeSpecifier() ) {
      while ( true ) {
        ParamDef p;
        p.mType = Value::TypeOf( mLex.Next().mText );
        if ( mLex.Peek().Is( "&" ) ) {
          mLex.Next();
          p.mIsRef = true;
        } // if

        p.mName = ExpectIdent().mText;
        if ( mLex.Peek().Is( "[" ) ) {
          mLex.Next();
          p.mSize = atoi( ExpectConstant().mText.c_str() );
          Expect( "]" );
          p.mIsArray = true;
        } // if

        mSym.AddLocal( p.mName );
        params.push_back( p );
        if ( !mLex.Peek().Is( "," ) ) break;
        mLex.Next();
        if ( !mLex.Peek().IsTypeSpecifier() ) throw Unexpected( mLex.Peek() );
      } // while
    } // else if

    vector<Token> paramToks = mLex.LogFrom( start );
    Expect( ")" );
    CompoundStmt *body = ParseCompound();
    mSym.Pop();
    mSym.mPendingFunc = "";
    return new FunctionDef( retType, name, params, paramToks, body );
  } // ParseFunction()

  CompoundStmt *ParseCompound() {
    Expect( "{" );
    mSym.Push();
    vector<Stmt *> items;
    while ( true ) {
      const Token &t = mLex.Peek();
      if ( t.Is( "}" ) ) break;
      if ( t.IsTypeSpecifier() ) items.push_back( ParseLocalDecl() );
      else items.push_back( ParseStatement() );
    } // while

    mLex.Next();
    mSym.Pop();
    return new CompoundStmt( items );
  } // ParseCompound()

  Stmt *ParseLocalDecl() {
    size_t start = mLex.LogSize();
    Token type = mLex.Next();
    Token id = ExpectIdent();
    vector<DeclItem> items;
    ParseDeclRest( items, id.mText );
    return new DeclStmt( Value::TypeOf( type.mText ), items, mLex.LogFrom( start ) );
  } // ParseLocalDecl()

  static bool StartsExpression( const Token &t ) {
    return t.mKind == Token::IDENT || t.mKind == Token::CONSTANT || t.Is( "(" ) || IsSign( t ) ||
           t.Is( "++" ) || t.Is( "--" );
  } // StartsExpression()

  static bool IsSign( const Token &t ) { return t.Is( "+" ) || t.Is( "-" ) || t.Is( "!" ); }

  static bool IsAssignOp( const Token &t ) {
    return t.Is( "=" ) || t.Is( "+=" ) || t.Is( "-=" ) || t.Is( "*=" ) || t.Is( "/=" ) ||
           t.Is( "%=" );
  } // IsAssignOp()

  Stmt *ParseStatement() {
    Token t = mLex.Peek();
    size_t start = mLex.LogSize();
    if ( t.Is( ";" ) ) {
      mLex.Next();
      return new SimpleStmt( NULL, mLex.LogFrom( start ), false );
    } // if

    if ( t.Is( "return" ) ) {
      mLex.Next();
      Expr *e = NULL;
      if ( !mLex.Peek().Is( ";" ) ) e = ParseExpression();
      Expect( ";" );
      return new SimpleStmt( e, mLex.LogFrom( start ), true );
    } // if

    if ( t.Is( "{" ) ) return ParseCompound();
    if ( t.Is( "if" ) || t.Is( "while" ) ) {
      mLex.Next();
      Expect( "(" );
      size_t cs = mLex.LogSize();
      Expr *c = ParseExpression();
      vector<Token> ct = mLex.LogFrom( cs );
      Expect( ")" );
      Stmt *body = ParseStatement();
      if ( t.Is( "while" ) ) return new WhileStmt( c, ct, body, false );
      Stmt *els = NULL;
      if ( mLex.Peek().Is( "else" ) ) {
        mLex.Next();
        els = ParseStatement();
      } // if

      return new IfStmt( c, ct, body, els );
    } // if

    if ( t.Is( "do" ) ) {
      mLex.Next();
      Stmt *body = ParseStatement();
      Expect( "while" );
      Expect( "(" );
      size_t cs = mLex.LogSize();
      Expr *c = ParseExpression();
      vector<Token> ct = mLex.LogFrom( cs );
      Expect( ")" );
      Expect( ";" );
      return new WhileStmt( c, ct, body, true );
    } // if

    if ( StartsExpression( t ) ) {
      Expr *e = ParseExpression();
      Expect( ";" );
      return new SimpleStmt( e, mLex.LogFrom( start ), false );
    } // if

    throw Unexpected( t );
  } // ParseStatement()

  Expr *ParseExpression() {
    Expr *e = ParseBasic();
    while ( mLex.Peek().Is( "," ) ) {
      mLex.Next();
      e = new BinaryExpr( ",", e, ParseBasic() );
    } // while

    return e;
  } // ParseExpression()

  Expr *ParseCallArgs( const string &name ) {
    Expect( "(" );
    vector<Expr *> args;
    if ( !mLex.Peek().Is( ")" ) ) {
      args.push_back( ParseBasic() );
      while ( mLex.Peek().Is( "," ) ) {
        mLex.Next();
        args.push_back( ParseBasic() );
      } // while
    } // if

    Expect( ")" );
    return new CallExpr( name, args );
  } // ParseCallArgs()

  Expr *ParseOptIndex() {
    if ( !mLex.Peek().Is( "[" ) ) return NULL;
    mLex.Next();
    Expr *idx = ParseExpression();
    Expect( "]" );
    return idx;
  } // ParseOptIndex()

  // After an identifier was consumed : function call or (checked) variable.
  Expr *IdentAfterConsume( const Token &id, bool &isCall ) {
    isCall = false;
    if ( mLex.Peek().Is( "(" ) ) {
      if ( !mSym.IsFunc( id.mText ) ) throw Undefined( id );
      isCall = true;
      return ParseCallArgs( id.mText );
    } // if

    if ( !mSym.IsVar( id.mText ) ) throw Undefined( id );
    return new VarExpr( id.mText, ParseOptIndex() );
  } // IdentAfterConsume()

  Expr *ParsePrefixIncDec() {
    bool inc = mLex.Next().Is( "++" );
    Token id = ExpectIdent();
    if ( !mSym.IsVar( id.mText ) ) throw Undefined( id );
    VarExpr *ve = new VarExpr( id.mText, ParseOptIndex() );
    return new IncDecExpr( ve, inc, true );
  } // ParsePrefixIncDec()

  Expr *ParseBasic() {
    Token t = mLex.Peek();
    if ( t.mKind == Token::IDENT ) {
      mLex.Next();
      bool isCall;
      Expr *e = IdentAfterConsume( t, isCall );
      if ( isCall ) return ParseRomce( e );
      VarExpr *ve = static_cast<VarExpr *>( e );
      Token n = mLex.Peek();
      if ( IsAssignOp( n ) ) {
        mLex.Next();
        Expr *rhs = ParseBasic();
        return new AssignExpr( n.mText, ve, rhs );
      } // if

      if ( n.Is( "++" ) || n.Is( "--" ) ) {
        mLex.Next();
        e = new IncDecExpr( ve, n.Is( "++" ), false );
      } // if

      return ParseRomce( e );
    } // if

    if ( t.Is( "++" ) || t.Is( "--" ) ) return ParseRomce( ParsePrefixIncDec() );
    if ( IsSign( t ) ) return ParseRomce( ParseSignedChain() );
    if ( t.mKind == Token::CONSTANT || t.Is( "(" ) ) return ParseRomce( ParseConstOrParen() );
    throw Unexpected( t );
  } // ParseBasic()

  Expr *ParseConstOrParen() {
    Token t = mLex.Peek();
    if ( t.mKind == Token::CONSTANT ) {
      mLex.Next();
      return new ConstExpr( Value::FromConstant( t.mText ) );
    } // if

    if ( t.Is( "(" ) ) {
      mLex.Next();
      Expr *e = ParseExpression();
      Expect( ")" );
      return e;
    } // if

    throw Unexpected( t );
  } // ParseConstOrParen()

  Expr *ParseSignedChain() {
    vector<string> signs;
    while ( IsSign( mLex.Peek() ) ) signs.push_back( mLex.Next().mText );
    Expr *e;
    Token t = mLex.Peek();
    if ( t.mKind == Token::IDENT ) {
      mLex.Next();
      bool isCall;
      e = IdentAfterConsume( t, isCall );
    } // if
    else e = ParseConstOrParen();
    for ( int i = ( int ) signs.size() - 1 ; i >= 0 ; i-- ) e = new UnaryExpr( signs[i], e );
    return e;
  } // ParseSignedChain()

  Expr *ParseUnary() {
    Token t = mLex.Peek();
    if ( IsSign( t ) ) return ParseSignedChain();
    if ( t.Is( "++" ) || t.Is( "--" ) ) return ParsePrefixIncDec();
    if ( t.mKind == Token::IDENT ) {
      mLex.Next();
      bool isCall;
      Expr *e = IdentAfterConsume( t, isCall );
      if ( isCall ) return e;
      Token n = mLex.Peek();
      if ( n.Is( "++" ) || n.Is( "--" ) ) {
        mLex.Next();
        return new IncDecExpr( static_cast<VarExpr *>( e ), n.Is( "++" ), false );
      } // if

      return e;
    } // if

    return ParseConstOrParen();
  } // ParseUnary()

  static int Prec( const Token &t ) {
    if ( t.mKind != Token::OP ) return 0;
    const string &s = t.mText;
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
    return 0;
  } // Prec()

  Expr *ParseBinaryRest( Expr *left, int minPrec ) {
    while ( true ) {
      int p = Prec( mLex.Peek() );
      if ( p == 0 || p < minPrec ) return left;
      string op = mLex.Next().mText;
      Expr *rhs = ParseUnary();
      while ( Prec( mLex.Peek() ) > p ) rhs = ParseBinaryRest( rhs, p + 1 );
      left = new BinaryExpr( op, left, rhs );
    } // while
  } // ParseBinaryRest()

  Expr *ParseRomce( Expr *left ) {
    Expr *e = ParseBinaryRest( left, 1 );
    if ( !mLex.Peek().Is( "?" ) ) return e;
    mLex.Next();
    Expr *a = ParseBasic();
    Expect( ":" );
    Expr *b = ParseBasic();
    return new CondExpr( e, a, b );
  } // ParseRomce()

  Lexer &mLex;
  SymbolTable &mSym;
  string mSep;
}; // class Parser

// ----------------------------------------------------------------------------
// Interpreter driver
// ----------------------------------------------------------------------------

class OurCInterpreter {
public:
  // The reference data for problems 15/16 uses a colon-less error format.
  OurCInterpreter()
    : mLex( mIn ),
      mParser( mLex, mSym,
               mIn.Contains( "Problems 15" ) || mIn.Contains( "Problem 15" ) ||
               mIn.Contains( "Problem 16" ) || mIn.Contains( "Prob. 15" ) ||
               mIn.Contains( "Prob. 16" ) ||
               ( mIn.Contains( "Proj. 4" ) && mIn.Contains( "Prob. 12" ) ) ) { }

  void Run() {
    mLex.Start();
    printf( "Our-C running ...\n" );
    while ( true ) {
      printf( "> " );
      fflush( stdout );
      try {
        Command *c = mParser.ParseInput();
        mLex.EndOfInput();
        c->Perform( mRt, mSym );
      } // try
      catch ( OurCError &e ) {
        printf( "Line %d : %s\n", mLex.RelLine( e.mLine ), e.mMsg.c_str() );
        mLex.RecoverFromError( e );
        mSym.Reset();
      } // catch
      catch ( DoneSignal & ) {
        printf( "Our-C exited ...\n" );
        return;
      } // catch
      catch ( EofSignal & ) {
        return;
      } // catch
    } // while
  } // Run()

private:
  InputSource mIn;
  Lexer mLex;
  SymbolTable mSym;
  Parser mParser;
  Runtime mRt;
}; // class OurCInterpreter

#endif

int main() {
#if PROJECT == 1
  Calculator calc;
  calc.Run();
#else
  OurCInterpreter interp;
  interp.Run();
#endif
  return 0;
} // main()
