#define PROJECT 2
// OurC interpreter. PROJECT 1 : the calculator of Project 1.
//                   PROJECT 2 : syntax checker / pretty printer.
//                   PROJECT 3, 4 : full interpreter.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <iostream>
#include <sstream>

using namespace std;

// ============================================================================
// Shared input source
// ============================================================================

class InputSource {
public:
  string mBuf;

  void LoadAll() {
    string all;
    char chunk[65536];
    size_t n;
    while ((n = fread(chunk, 1, sizeof(chunk), stdin)) > 0) all.append(chunk, n);
    mBuf.reserve(all.size());
    for (size_t i = 0; i < all.size(); i++)
      if (all[i] != '\r') mBuf += all[i];
    // skip the test number line
    size_t nl = mBuf.find('\n');
    if (nl == string::npos) mBuf = "";
    else mBuf = mBuf.substr(nl + 1);
  }
};

// ============================================================================
// Project 1 : calculator
// ============================================================================

class CalcError {
public:
  string mMsg;
  bool mSkipLine;
  CalcError(const string &m, bool skip) : mMsg(m), mSkipLine(skip) {}
};

class CalcQuit {};

enum CalcTokType { CT_ID, CT_NUM, CT_OP, CT_ERR, CT_EOF };

class CalcToken {
public:
  CalcTokType mType;
  string mText;
  CalcToken() : mType(CT_EOF) {}
  CalcToken(CalcTokType t, const string &s) : mType(t), mText(s) {}
  bool Is(const char *s) const { return mType == CT_OP && mText == s; }
};

class CalcLexer {
public:
  CalcLexer(const string &buf) : mBuf(buf), mPos(0), mHasPeek(false) {}

  CalcToken Peek() {
    if (!mHasPeek) {
      size_t p = mPos;
      mPeek = Scan(p);
      mPeekEnd = p;
      mHasPeek = true;
    }
    return mPeek;
  }

  CalcToken Next() {
    Peek();
    mHasPeek = false;
    mPos = mPeekEnd;
    return mPeek;
  }

  void SkipLine() {
    mHasPeek = false;
    // the erroneous token has been peeked : skip from its start
    while (mPos < mBuf.size() && mBuf[mPos] != '\n') mPos++;
    if (mPos < mBuf.size()) mPos++;
  }

  // position the cursor at the start of the peeked (erroneous) token
  void MoveToPeekStart() {
    if (mHasPeek) {
      mPos = mPeekStart;
      mHasPeek = false;
    }
  }

private:
  const string &mBuf;
  size_t mPos;
  bool mHasPeek;
  CalcToken mPeek;
  size_t mPeekEnd, mPeekStart;

  CalcToken Scan(size_t &p) {
    while (true) {
      while (p < mBuf.size() && isspace((unsigned char)mBuf[p])) p++;
      if (p + 1 < mBuf.size() && mBuf[p] == '/' && mBuf[p + 1] == '/') {
        while (p < mBuf.size() && mBuf[p] != '\n') p++;
        continue;
      }
      break;
    }
    mPeekStart = p;
    if (p >= mBuf.size()) return CalcToken(CT_EOF, "");
    char c = mBuf[p];
    if (isalpha((unsigned char)c)) {
      size_t s = p;
      while (p < mBuf.size() && (isalnum((unsigned char)mBuf[p]) || mBuf[p] == '_')) p++;
      return CalcToken(CT_ID, mBuf.substr(s, p - s));
    }
    if (isdigit((unsigned char)c) || (c == '.' && p + 1 < mBuf.size() && isdigit((unsigned char)mBuf[p + 1]))) {
      size_t s = p;
      bool dot = false;
      while (p < mBuf.size() && (isdigit((unsigned char)mBuf[p]) || (mBuf[p] == '.' && !dot))) {
        if (mBuf[p] == '.') dot = true;
        p++;
      }
      return CalcToken(CT_NUM, mBuf.substr(s, p - s));
    }
    const char *two[] = {":=", "<>", "<=", ">=", NULL};
    for (int i = 0; two[i]; i++)
      if (mBuf.compare(p, 2, two[i]) == 0) {
        p += 2;
        return CalcToken(CT_OP, two[i]);
      }
    if (strchr("+-*/()=<>;", c)) {
      p++;
      return CalcToken(CT_OP, string(1, c));
    }
    p++;
    return CalcToken(CT_ERR, string(1, c));
  }
};

class CalcValue {
public:
  bool mIsFloat;
  bool mIsBool;
  double mNum;
  bool mBool;
  CalcValue() : mIsFloat(false), mIsBool(false), mNum(0), mBool(false) {}
  static CalcValue Number(double d, bool isFloat) {
    CalcValue v;
    v.mNum = d;
    v.mIsFloat = isFloat;
    return v;
  }
  static CalcValue Boolean(bool b) {
    CalcValue v;
    v.mIsBool = true;
    v.mBool = b;
    return v;
  }
  string ToString() const {
    char buf[128];
    if (mIsBool) return mBool ? "true" : "false";
    if (mIsFloat) sprintf(buf, "%1.3f", mNum + (mNum >= 0 ? 1e-9 : -1e-9));
    else sprintf(buf, "%.0f", mNum);
    return buf;
  }
};

class Calculator {
public:
  Calculator(const string &buf) : mLex(buf), mDivZero(false) {}

  void Run() {
    printf("Program starts...\n");
    while (true) {
      printf("> ");
      try {
        string out = Command();
        printf("%s\n", out.c_str());
      } catch (CalcQuit &) {
        printf("Program exits...\n");
        return;
      } catch (CalcError &e) {
        printf("%s\n", e.mMsg.c_str());
        if (e.mSkipLine) mLex.SkipLine();
      }
    }
  }

private:
  CalcLexer mLex;
  map<string, CalcValue> mVars;
  bool mDivZero;

  class Ctx {
  public:
    int mDepth;
    bool mBoolAllowed;
    Ctx(int d, bool b) : mDepth(d), mBoolAllowed(b) {}
  };

  static bool IsBoolOp(const CalcToken &t) {
    return t.Is("=") || t.Is("<>") || t.Is("<") || t.Is(">") || t.Is("<=") || t.Is(">=");
  }

  CalcError Unexpected(const CalcToken &t) {
    mLex.MoveToPeekStart();
    if (t.mType == CT_ERR) return CalcError("Unrecognized token with first char : '" + t.mText + "'", true);
    if (t.mType == CT_EOF) throw CalcQuit();
    return CalcError("Unexpected token : '" + t.mText + "'", true);
  }

  bool InFollow(const CalcToken &t, const Ctx &c) {
    if (t.Is("+") || t.Is("-") || t.Is("*") || t.Is("/")) return true;
    if (c.mDepth > 0) return t.Is(")");
    if (t.Is(";")) return true;
    if (c.mBoolAllowed && IsBoolOp(t)) return true;
    return false;
  }

  CalcValue LookupChecked(const string &name, const Ctx &c) {
    CalcToken nx = mLex.Peek();
    if (nx.mType == CT_ERR) throw Unexpected(nx);
    if (!InFollow(nx, c)) throw Unexpected(nx);
    map<string, CalcValue>::iterator it = mVars.find(name);
    if (it == mVars.end()) {
      throw CalcError("Undefined identifier : '" + name + "'", true);
    }
    return it->second;
  }

  string Command() {
    mDivZero = false;
    CalcToken t = mLex.Peek();
    if (t.mType == CT_ID && t.mText == "quit") {
      mLex.Next();
      throw CalcQuit();
    }
    if (t.mType == CT_ID) {
      mLex.Next();
      CalcToken nx = mLex.Peek();
      if (nx.Is(":=")) {
        mLex.Next();
        Ctx c(0, false);
        CalcValue v = ArithExp(c);
        Expect(";");
        if (mDivZero) return "Error";
        mVars[t.mText] = v;
        return v.ToString();
      }
      Ctx c(0, true);
      CalcValue first = LookupChecked(t.mText, c);
      CalcValue v = TermRest(first, c);
      v = ArithRest(v, c);
      return FinishBool(v, c);
    }
    Ctx c(0, true);
    CalcValue v = ArithExp(c);
    return FinishBool(v, c);
  }

  string FinishBool(CalcValue v, Ctx &c) {
    CalcToken t = mLex.Peek();
    CalcValue result = v;
    if (IsBoolOp(t)) {
      mLex.Next();
      c.mBoolAllowed = false;
      CalcValue r = ArithExp(c);
      result = CalcValue::Boolean(Compare(t.mText, v, r));
    }
    Expect(";");
    if (mDivZero) return "Error";
    return result.ToString();
  }

  bool Compare(const string &op, const CalcValue &a, const CalcValue &b) {
    double d = a.mNum - b.mNum;
    const double tol = 0.0001;
    if (op == "=") return fabs(d) <= tol;
    if (op == "<>") return fabs(d) > tol;
    if (op == ">") return d > tol;
    if (op == "<") return d < -tol;
    if (op == ">=") return d >= -tol;
    return d <= tol;
  }

  void Expect(const char *s) {
    CalcToken t = mLex.Peek();
    if (!t.Is(s)) throw Unexpected(t);
    mLex.Next();
  }

  CalcValue ArithExp(Ctx &c) {
    CalcValue v = Term(c);
    return ArithRest(v, c);
  }

  CalcValue ArithRest(CalcValue v, Ctx &c) {
    while (true) {
      CalcToken t = mLex.Peek();
      if (t.Is("+") || t.Is("-")) {
        mLex.Next();
        CalcValue r = Term(c);
        v = Arith(t.mText[0], v, r);
      } else return v;
    }
  }

  CalcValue Term(Ctx &c) {
    CalcValue v = Factor(c);
    return TermRest(v, c);
  }

  CalcValue TermRest(CalcValue v, Ctx &c) {
    while (true) {
      CalcToken t = mLex.Peek();
      if (t.Is("*") || t.Is("/")) {
        mLex.Next();
        CalcValue r = Factor(c);
        v = Arith(t.mText[0], v, r);
      } else return v;
    }
  }

  CalcValue Arith(char op, const CalcValue &a, const CalcValue &b) {
    bool isFloat = a.mIsFloat || b.mIsFloat;
    if (op == '+') return CalcValue::Number(a.mNum + b.mNum, isFloat);
    if (op == '-') return CalcValue::Number(a.mNum - b.mNum, isFloat);
    if (op == '*') return CalcValue::Number(a.mNum * b.mNum, isFloat);
    if (b.mNum == 0) {
      mDivZero = true;
      return CalcValue::Number(0, isFloat);
    }
    if (!isFloat) {
      long long x = (long long)a.mNum, y = (long long)b.mNum;
      if (x % y == 0) return CalcValue::Number((double)(x / y), false);
      return CalcValue::Number(a.mNum / b.mNum, true);
    }
    return CalcValue::Number(a.mNum / b.mNum, true);
  }

  CalcValue NumberOf(const string &s) {
    bool isFloat = s.find('.') != string::npos;
    return CalcValue::Number(atof(s.c_str()), isFloat);
  }

  CalcValue Factor(Ctx &c) {
    CalcToken t = mLex.Peek();
    if (t.mType == CT_ID) {
      mLex.Next();
      return LookupChecked(t.mText, c);
    }
    if (t.mType == CT_NUM) {
      mLex.Next();
      return NumberOf(t.mText);
    }
    if (t.Is("+") || t.Is("-")) {
      mLex.Next();
      CalcToken n = mLex.Peek();
      if (n.mType != CT_NUM) throw Unexpected(n);
      mLex.Next();
      CalcValue v = NumberOf(n.mText);
      if (t.Is("-")) v.mNum = -v.mNum;
      return v;
    }
    if (t.Is("(")) {
      mLex.Next();
      Ctx inner(c.mDepth + 1, false);
      CalcValue v = ArithExp(inner);
      Expect(")");
      return v;
    }
    throw Unexpected(t);
  }
};

// ============================================================================
// Projects 2-4 : OurC
// ============================================================================

enum TokType { TK_ID, TK_INT, TK_FLOAT, TK_CHAR, TK_STRING, TK_BOOL, TK_OP, TK_KW, TK_ERR, TK_EOF };

class Token {
public:
  TokType mType;
  string mText;
  int mLine;
  size_t mStart, mEnd;
  Token() : mType(TK_EOF), mLine(0), mStart(0), mEnd(0) {}
  bool Is(const char *s) const { return (mType == TK_OP || mType == TK_KW) && mText == s; }
  bool IsConstant() const {
    return mType == TK_INT || mType == TK_FLOAT || mType == TK_CHAR || mType == TK_STRING || mType == TK_BOOL;
  }
  bool IsTypeSpec() const {
    return mType == TK_KW && (mText == "int" || mText == "float" || mText == "char" || mText == "string" ||
                              mText == "bool");
  }
};

class SyntaxError {
public:
  enum Kind { UNRECOGNIZED, UNEXPECTED, UNDEFINED };
  Kind mKind;
  string mText;
  Token mTok;
  SyntaxError(Kind k, const Token &t, const string &text) : mKind(k), mText(text), mTok(t) {}
};

class Lexer {
public:
  Lexer(const string &buf) : mBuf(buf), mPos(0), mLine(1), mBaseLine(1), mHasPeek(false), mRecorder(NULL) {}

  const Token &Peek() {
    if (!mHasPeek) {
      mPeek = Scan(mPos, mLine);
      mHasPeek = true;
    }
    return mPeek;
  }

  Token Next() {
    Peek();
    mHasPeek = false;
    mPos = mPeek.mEnd;
    mLine = mPeek.mLine;
    if (mRecorder) mRecorder->push_back(mPeek);
    return mPeek;
  }

  bool AtEof() { return Peek().mType == TK_EOF; }

  void StartInput() { mBaseLine = mLine; }

  int RelLine(const Token &t) const { return t.mLine - mBaseLine + 1; }

  // after a successful input : if the rest of the line is blank or comment, skip it
  void FinishInput() {
    if (mHasPeek && mPeek.mLine > mLine) {
      // a look-ahead token (e.g. checking for 'else') already went to a later line
      size_t s = mPeek.mStart;
      while (s > 0 && mBuf[s - 1] != '\n') s--;
      mPos = s;
      mLine = mPeek.mLine;
      mHasPeek = false;
      return;
    }
    mHasPeek = false;
    size_t p = mPos;
    while (p < mBuf.size() && (mBuf[p] == ' ' || mBuf[p] == '\t')) p++;
    bool restEmpty = p >= mBuf.size() || mBuf[p] == '\n' || (mBuf[p] == '/' && p + 1 < mBuf.size() && mBuf[p + 1] == '/');
    if (restEmpty) {
      while (p < mBuf.size() && mBuf[p] != '\n') p++;
      if (p < mBuf.size()) {
        p++;
        mLine++;
      }
      mPos = p;
    }
  }

  void SkipLineOf(const Token &t) {
    mHasPeek = false;
    size_t p = t.mStart;
    while (p < mBuf.size() && mBuf[p] != '\n') p++;
    mLine = t.mLine;
    if (p < mBuf.size()) {
      p++;
      mLine++;
    }
    mPos = p;
  }

  void SetRecorder(vector<Token> *r) { mRecorder = r; }

private:
  const string &mBuf;
  size_t mPos;
  int mLine;
  int mBaseLine;
  bool mHasPeek;
  Token mPeek;
  vector<Token> *mRecorder;

  static bool IsKeyword(const string &s) {
    static const char *kws[] = {"int", "float", "char", "bool", "string", "void", "if", "else", "while", "do", "return", NULL};
    for (int i = 0; kws[i]; i++)
      if (s == kws[i]) return true;
    return false;
  }

  Token Make(TokType t, size_t s, size_t e, int line) {
    Token k;
    k.mType = t;
    k.mText = mBuf.substr(s, e - s);
    k.mStart = s;
    k.mEnd = e;
    k.mLine = line;
    return k;
  }

  Token Scan(size_t p, int line) {
    while (true) {
      while (p < mBuf.size() && isspace((unsigned char)mBuf[p])) {
        if (mBuf[p] == '\n') line++;
        p++;
      }
      if (p + 1 < mBuf.size() && mBuf[p] == '/' && mBuf[p + 1] == '/') {
        while (p < mBuf.size() && mBuf[p] != '\n') p++;
        continue;
      }
      break;
    }
    if (p >= mBuf.size()) return Make(TK_EOF, p, p, line);
    char c = mBuf[p];
    size_t s = p;
    if (isalpha((unsigned char)c)) {
      while (p < mBuf.size() && (isalnum((unsigned char)mBuf[p]) || mBuf[p] == '_')) p++;
      Token t = Make(TK_ID, s, p, line);
      if (t.mText == "true" || t.mText == "false") t.mType = TK_BOOL;
      else if (IsKeyword(t.mText)) t.mType = TK_KW;
      return t;
    }
    if (isdigit((unsigned char)c) || (c == '.' && p + 1 < mBuf.size() && isdigit((unsigned char)mBuf[p + 1]))) {
      bool dot = false;
      while (p < mBuf.size() && (isdigit((unsigned char)mBuf[p]) || (mBuf[p] == '.' && !dot))) {
        if (mBuf[p] == '.') dot = true;
        p++;
      }
      return Make(dot ? TK_FLOAT : TK_INT, s, p, line);
    }
    if (c == '"') {
      p++;
      while (p < mBuf.size() && mBuf[p] != '"' && mBuf[p] != '\n') {
        if (mBuf[p] == '\\' && p + 1 < mBuf.size() && mBuf[p + 1] != '\n') p++;
        p++;
      }
      if (p < mBuf.size() && mBuf[p] == '"') return Make(TK_STRING, s, p + 1, line);
      return Make(TK_ERR, s, s + 1, line);
    }
    if (c == '\'') {
      p++;
      if (p < mBuf.size() && mBuf[p] == '\\') p++;
      if (p < mBuf.size() && mBuf[p] != '\n') p++;
      if (p < mBuf.size() && mBuf[p] == '\'') return Make(TK_CHAR, s, p + 1, line);
      return Make(TK_ERR, s, s + 1, line);
    }
    static const char *ops2[] = {">=", "<=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ">>", "<<", NULL};
    for (int i = 0; ops2[i]; i++)
      if (mBuf.compare(p, 2, ops2[i]) == 0) return Make(TK_OP, s, p + 2, line);
    if (strchr("()[]{}+-*/%^><&|=!;,?:", c)) return Make(TK_OP, s, p + 1, line);
    return Make(TK_ERR, s, s + 1, line);
  }
};

// ---------------------------------------------------------------------------
// Values and variables
// ---------------------------------------------------------------------------

enum VType { VT_INT, VT_FLOAT, VT_CHAR, VT_BOOL, VT_STRING, VT_VOID };

class Value {
public:
  VType mType;
  int mInt;
  double mFloat;
  char mChar;
  bool mBool;
  string mStr;

  Value() : mType(VT_VOID), mInt(0), mFloat(0), mChar(0), mBool(false) {}
  static Value Int(int i) { Value v; v.mType = VT_INT; v.mInt = i; return v; }
  static Value Float(double f) { Value v; v.mType = VT_FLOAT; v.mFloat = f; return v; }
  static Value Char(char c) { Value v; v.mType = VT_CHAR; v.mChar = c; return v; }
  static Value Bool(bool b) { Value v; v.mType = VT_BOOL; v.mBool = b; return v; }
  static Value Str(const string &s) { Value v; v.mType = VT_STRING; v.mStr = s; return v; }

  static Value Default(VType t) {
    Value v;
    v.mType = t;
    return v;
  }

  static VType TypeOf(const string &name) {
    if (name == "int") return VT_INT;
    if (name == "float") return VT_FLOAT;
    if (name == "char") return VT_CHAR;
    if (name == "bool") return VT_BOOL;
    if (name == "string") return VT_STRING;
    return VT_VOID;
  }

  bool IsNumeric() const { return mType == VT_INT || mType == VT_FLOAT || mType == VT_CHAR; }

  double AsDouble() const {
    if (mType == VT_INT) return mInt;
    if (mType == VT_FLOAT) return mFloat;
    if (mType == VT_CHAR) return mChar;
    if (mType == VT_BOOL) return mBool ? 1 : 0;
    return atof(mStr.c_str());
  }

  int AsInt() const {
    if (mType == VT_INT) return mInt;
    if (mType == VT_FLOAT) return (int)mFloat;
    if (mType == VT_CHAR) return mChar;
    if (mType == VT_BOOL) return mBool ? 1 : 0;
    return atoi(mStr.c_str());
  }

  bool AsBool() const {
    if (mType == VT_BOOL) return mBool;
    if (mType == VT_STRING) return !mStr.empty();
    return AsDouble() != 0;
  }

  static string FormatFloat(double f) {
    char buf[64];
    sprintf(buf, "%.3f", f + (f >= 0 ? 1e-9 : -1e-9));
    return buf;
  }

  string ToString() const {
    char buf[64];
    switch (mType) {
    case VT_INT: sprintf(buf, "%d", mInt); return buf;
    case VT_FLOAT: return FormatFloat(mFloat);
    case VT_CHAR: return string(1, mChar);
    case VT_BOOL: return mBool ? "true" : "false";
    case VT_STRING: return mStr;
    default: return "";
    }
  }

  Value CoerceTo(VType t) const {
    if (t == mType || t == VT_VOID) return *this;
    switch (t) {
    case VT_INT: return Int(AsInt());
    case VT_FLOAT: return Float(AsDouble());
    case VT_CHAR: return Char((char)AsInt());
    case VT_BOOL: return Bool(AsBool());
    case VT_STRING: return Str(ToString());
    default: return *this;
    }
  }
};

class Variable {
public:
  VType mType;
  bool mIsArray;
  int mSize;
  Value *mData;
  vector<Value> mOwn;

  Variable(VType t, bool isArray, int size) : mType(t), mIsArray(isArray), mSize(size) {
    mOwn.assign(isArray ? size : 1, Value::Default(t));
    mData = &mOwn[0];
  }
  // alias of existing storage
  Variable(VType t, bool isArray, int size, Value *data) : mType(t), mIsArray(isArray), mSize(size), mData(data) {}
};

class Environment {
public:
  Environment(Environment *parent) : mParent(parent) {}
  ~Environment() {
    for (map<string, Variable *>::iterator it = mVars.begin(); it != mVars.end(); ++it) delete it->second;
  }

  Variable *Lookup(const string &name) {
    for (Environment *e = this; e; e = e->mParent) {
      map<string, Variable *>::iterator it = e->mVars.find(name);
      if (it != e->mVars.end()) return it->second;
    }
    return NULL;
  }

  void Define(const string &name, Variable *v) {
    map<string, Variable *>::iterator it = mVars.find(name);
    if (it != mVars.end()) delete it->second;
    mVars[name] = v;
  }

  bool Has(const string &name) const { return mVars.find(name) != mVars.end(); }
  Environment *Parent() const { return mParent; }
  map<string, Variable *> &Vars() { return mVars; }

private:
  Environment *mParent;
  map<string, Variable *> mVars;
};

class Interpreter;

class RuntimeError {
public:
  string mMsg;
  RuntimeError(const string &m) : mMsg(m) {}
};

class DoneSignal {};

class ReturnSignal {
public:
  Value mValue;
  ReturnSignal(const Value &v) : mValue(v) {}
};

// ---------------------------------------------------------------------------
// AST : expressions
// ---------------------------------------------------------------------------

class Expr {
public:
  virtual ~Expr() {}
  virtual Value Eval(Interpreter &in) = 0;
  virtual Value *LRef(Interpreter &in) { (void)in; throw RuntimeError("not an lvalue"); }
  virtual bool IsCout() const { return false; }
  virtual bool IsCoutChain() const { return false; }
  virtual Variable *ArrayVar(Interpreter &in) { (void)in; return NULL; }
};

class ConstExpr : public Expr {
public:
  Value mValue;
  ConstExpr(const Value &v) : mValue(v) {}
  Value Eval(Interpreter &in) { (void)in; return mValue; }
};

class VarExpr : public Expr {
public:
  string mName;
  VarExpr(const string &n) : mName(n) {}
  Value Eval(Interpreter &in);
  Value *LRef(Interpreter &in);
  bool IsCout() const { return mName == "cout"; }
  bool IsCoutChain() const { return IsCout(); }
  Variable *ArrayVar(Interpreter &in);
};

class IndexExpr : public Expr {
public:
  string mName;
  Expr *mIndex;
  IndexExpr(const string &n, Expr *i) : mName(n), mIndex(i) {}
  Value Eval(Interpreter &in) { return *LRef(in); }
  Value *LRef(Interpreter &in);
};

class CallExpr : public Expr {
public:
  string mName;
  vector<Expr *> mArgs;
  CallExpr(const string &n) : mName(n) {}
  Value Eval(Interpreter &in);
};

class UnaryExpr : public Expr {
public:
  string mOp;
  Expr *mOperand;
  UnaryExpr(const string &op, Expr *e) : mOp(op), mOperand(e) {}
  Value Eval(Interpreter &in) {
    Value v = mOperand->Eval(in);
    if (mOp == "!") return Value::Bool(!v.AsBool());
    if (mOp == "-") {
      if (v.mType == VT_FLOAT) return Value::Float(-v.mFloat);
      return Value::Int(-v.AsInt());
    }
    return v;
  }
};

class IncDecExpr : public Expr {
public:
  bool mPrefix;
  bool mInc;
  Expr *mTarget;
  IncDecExpr(bool prefix, bool inc, Expr *t) : mPrefix(prefix), mInc(inc), mTarget(t) {}
  Value Eval(Interpreter &in) {
    Value *p = mTarget->LRef(in);
    Value old = *p;
    if (p->mType == VT_FLOAT) p->mFloat += mInc ? 1 : -1;
    else if (p->mType == VT_CHAR) p->mChar += mInc ? 1 : -1;
    else p->mInt += mInc ? 1 : -1;
    return mPrefix ? *p : old;
  }
};

class BinaryExpr : public Expr {
public:
  string mOp;
  Expr *mLeft, *mRight;
  BinaryExpr(const string &op, Expr *l, Expr *r) : mOp(op), mLeft(l), mRight(r) {}
  bool IsCoutChain() const { return mOp == "<<" && mLeft->IsCoutChain(); }
  Value Eval(Interpreter &in);
  static Value Apply(const string &op, const Value &a, const Value &b);
};

class AssignExpr : public Expr {
public:
  string mOp;
  Expr *mTarget, *mValue;
  AssignExpr(const string &op, Expr *t, Expr *v) : mOp(op), mTarget(t), mValue(v) {}
  Value Eval(Interpreter &in) {
    Value v = mValue->Eval(in);
    Value *p = mTarget->LRef(in);
    if (mOp != "=") v = BinaryExpr::Apply(mOp.substr(0, 1), *p, v);
    *p = v.CoerceTo(p->mType);
    return *p;
  }
};

class CondExpr : public Expr {
public:
  Expr *mCond, *mThen, *mElse;
  CondExpr(Expr *c, Expr *t, Expr *e) : mCond(c), mThen(t), mElse(e) {}
  Value Eval(Interpreter &in) {
    if (mCond->Eval(in).AsBool()) return mThen->Eval(in);
    return mElse->Eval(in);
  }
};

class CommaExpr : public Expr {
public:
  vector<Expr *> mList;
  Value Eval(Interpreter &in) {
    Value v;
    for (size_t i = 0; i < mList.size(); i++) v = mList[i]->Eval(in);
    return v;
  }
};

// ---------------------------------------------------------------------------
// AST : statements
// ---------------------------------------------------------------------------

class Stmt {
public:
  virtual ~Stmt() {}
  virtual void Exec(Interpreter &in) = 0;
  virtual Expr *AsExpr() { return NULL; }
};

class Declarator {
public:
  string mName;
  bool mIsArray;
  int mSize;
  string mSizeText;
  Declarator() : mIsArray(false), mSize(0) {}
};

class DeclStmt : public Stmt {
public:
  string mTypeName;
  vector<Declarator> mDecls;
  void Exec(Interpreter &in);
};

class ExprStmt : public Stmt {
public:
  Expr *mExpr;
  ExprStmt(Expr *e) : mExpr(e) {}
  void Exec(Interpreter &in) { mExpr->Eval(in); }
  Expr *AsExpr() { return mExpr; }
};

class EmptyStmt : public Stmt {
public:
  void Exec(Interpreter &in) { (void)in; }
};

class ReturnStmt : public Stmt {
public:
  Expr *mExpr;
  ReturnStmt(Expr *e) : mExpr(e) {}
  void Exec(Interpreter &in) {
    Value v;
    if (mExpr) v = mExpr->Eval(in);
    throw ReturnSignal(v);
  }
};

class CompoundStmt : public Stmt {
public:
  vector<Stmt *> mList;
  void Exec(Interpreter &in);
};

class IfStmt : public Stmt {
public:
  Expr *mCond;
  Stmt *mThen, *mElse;
  IfStmt(Expr *c, Stmt *t, Stmt *e) : mCond(c), mThen(t), mElse(e) {}
  void Exec(Interpreter &in) {
    if (mCond->Eval(in).AsBool()) mThen->Exec(in);
    else if (mElse) mElse->Exec(in);
  }
};

class WhileStmt : public Stmt {
public:
  Expr *mCond;
  Stmt *mBody;
  WhileStmt(Expr *c, Stmt *b) : mCond(c), mBody(b) {}
  void Exec(Interpreter &in) {
    while (mCond->Eval(in).AsBool()) mBody->Exec(in);
  }
};

class DoWhileStmt : public Stmt {
public:
  Stmt *mBody;
  Expr *mCond;
  DoWhileStmt(Stmt *b, Expr *c) : mBody(b), mCond(c) {}
  void Exec(Interpreter &in) {
    do {
      mBody->Exec(in);
    } while (mCond->Eval(in).AsBool());
  }
};

class Param {
public:
  string mTypeName;
  bool mIsRef;
  string mName;
  bool mIsArray;
  int mSize;
  Param() : mIsRef(false), mIsArray(false), mSize(0) {}
};

class FunctionDef {
public:
  string mRetType;
  string mName;
  vector<Param> mParams;
  CompoundStmt *mBody;
  vector<Token> mTokens;
  FunctionDef() : mBody(NULL) {}
};

// ---------------------------------------------------------------------------
// Pretty printer
// ---------------------------------------------------------------------------

class PrettyPrinter {
public:
  static string Print(const vector<Token> &toks) {
    string out;
    int indent = 0;
    bool lineStart = true;
    for (size_t i = 0; i < toks.size(); i++) {
      const Token &t = toks[i];
      if (t.Is("}")) {
        indent--;
        if (!lineStart) {
          out += "\n";
          lineStart = true;
        }
      }
      if (lineStart) {
        out += string(indent * 2, ' ');
        lineStart = false;
      } else if (NeedSpace(toks[i - 1], t)) out += " ";
      out += t.mText;
      if (t.Is("{")) {
        indent++;
        out += "\n";
        lineStart = true;
      } else if (t.Is(";") || t.Is("}")) {
        out += "\n";
        lineStart = true;
      }
    }
    return out;
  }

private:
  static bool NeedSpace(const Token &prev, const Token &t) {
    if (prev.mType == TK_ID && (t.Is("(") || t.Is("["))) return false;
    if ((prev.mType == TK_ID || prev.Is("]")) && (t.Is("++") || t.Is("--"))) return false;
    if (prev.Is("(") && t.Is(")")) return false;
    if (t.Is(",")) return false;
    return true;
  }
};

// ---------------------------------------------------------------------------
// Parser
// ---------------------------------------------------------------------------

class Parser {
public:
  Parser(Lexer &lex, Interpreter &in) : mLex(lex), mIn(in), mCurFunc(NULL) {}

  // returns NULL for definitions handled internally
  void ParseUserInput();

private:
  Lexer &mLex;
  Interpreter &mIn;
  vector<set<string> > mScopes;
  const string *mCurFunc;

  SyntaxError Error(const Token &t) {
    if (t.mType == TK_ERR) return SyntaxError(SyntaxError::UNRECOGNIZED, t, t.mText);
    return SyntaxError(SyntaxError::UNEXPECTED, t, t.mText);
  }

  Token Expect(const char *s) {
    const Token &t = mLex.Peek();
    if (!t.Is(s)) throw Error(t);
    return mLex.Next();
  }

  Token ExpectId() {
    const Token &t = mLex.Peek();
    if (t.mType != TK_ID) throw Error(t);
    return mLex.Next();
  }

  bool VarDefined(const string &name);
  bool FuncDefined(const string &name);

  // after an identifier has been consumed : check whether it has been defined
  void CheckId(const Token &id) {
    const Token &nx = mLex.Peek();
    if (nx.mType == TK_ERR) throw Error(nx);
    bool isCall = nx.Is("(");
    bool ok = isCall ? FuncDefined(id.mText) : VarDefined(id.mText);
    if (!ok) throw SyntaxError(SyntaxError::UNDEFINED, id, id.mText);
  }

  static int Prec(const Token &t) {
    if (t.mType != TK_OP) return -1;
    const string &s = t.mText;
    if (s == "||") return 1;
    if (s == "&&") return 2;
    if (s == "|") return 3;
    if (s == "^") return 4;
    if (s == "&") return 5;
    if (s == "==" || s == "!=") return 6;
    if (s == "<" || s == ">" || s == "<=" || s == ">=") return 7;
    if (s == "<<" || s == ">>") return 8;
    if (s == "+" || s == "-") return 9;
    if (s == "*" || s == "/" || s == "%") return 10;
    return -1;
  }

  static bool IsAssignOp(const Token &t) {
    return t.Is("=") || t.Is("+=") || t.Is("-=") || t.Is("*=") || t.Is("/=") || t.Is("%=");
  }

  static bool IsSign(const Token &t) { return t.Is("+") || t.Is("-") || t.Is("!"); }

  Value ConstValue(const Token &t);

public:
  Expr *Expression() {
    Expr *first = BasicExpression();
    if (!mLex.Peek().Is(",")) return first;
    CommaExpr *c = new CommaExpr();
    c->mList.push_back(first);
    while (mLex.Peek().Is(",")) {
      mLex.Next();
      c->mList.push_back(BasicExpression());
    }
    return c;
  }

  Expr *BasicExpression() {
    const Token &t = mLex.Peek();
    if (t.mType == TK_ID) {
      Token id = mLex.Next();
      CheckId(id);
      return RestOfIdStarted(id);
    }
    if (t.Is("++") || t.Is("--")) {
      Token op = mLex.Next();
      Token id = ExpectId();
      CheckId(id);
      Expr *target = new VarExpr(id.mText);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = Expression();
        Expect("]");
        target = new IndexExpr(id.mText, idx);
      }
      Expr *e = new IncDecExpr(true, op.Is("++"), target);
      return Romce(e);
    }
    if (IsSign(t)) {
      Expr *e = SignedUnary();
      return Romce(e);
    }
    if (t.IsConstant()) {
      Token c = mLex.Next();
      return Romce(new ConstExpr(ConstValue(c)));
    }
    if (t.Is("(")) {
      mLex.Next();
      Expr *e = Expression();
      Expect(")");
      return Romce(e);
    }
    throw Error(t);
  }

  Expr *RestOfIdStarted(const Token &id) {
    if (mLex.Peek().Is("(")) {
      Expr *call = CallRest(id);
      return Romce(call);
    }
    Expr *target = new VarExpr(id.mText);
    if (mLex.Peek().Is("[")) {
      mLex.Next();
      Expr *idx = Expression();
      Expect("]");
      target = new IndexExpr(id.mText, idx);
    }
    const Token &t = mLex.Peek();
    if (IsAssignOp(t)) {
      Token op = mLex.Next();
      Expr *rhs = BasicExpression();
      return new AssignExpr(op.mText, target, rhs);
    }
    if (t.Is("++") || t.Is("--")) {
      Token op = mLex.Next();
      target = new IncDecExpr(false, op.Is("++"), target);
    }
    return Romce(target);
  }

  Expr *CallRest(const Token &id) {
    Expect("(");
    CallExpr *c = new CallExpr(id.mText);
    if (!mLex.Peek().Is(")")) {
      c->mArgs.push_back(BasicExpression());
      while (mLex.Peek().Is(",")) {
        mLex.Next();
        c->mArgs.push_back(BasicExpression());
      }
    }
    Expect(")");
    return c;
  }

  Expr *Romce(Expr *left) {
    Expr *e = Climb(left, 1);
    if (mLex.Peek().Is("?")) {
      mLex.Next();
      Expr *t = BasicExpression();
      Expect(":");
      Expr *f = BasicExpression();
      return new CondExpr(e, t, f);
    }
    return e;
  }

  Expr *Climb(Expr *lhs, int minPrec) {
    while (Prec(mLex.Peek()) >= minPrec) {
      Token op = mLex.Next();
      int p = Prec(op);
      Expr *rhs = UnaryExp();
      while (Prec(mLex.Peek()) > p) rhs = Climb(rhs, p + 1);
      lhs = new BinaryExpr(op.mText, lhs, rhs);
    }
    return lhs;
  }

  Expr *UnaryExp() {
    const Token &t = mLex.Peek();
    if (IsSign(t)) return SignedUnary();
    if (t.Is("++") || t.Is("--")) {
      Token op = mLex.Next();
      Token id = ExpectId();
      CheckId(id);
      Expr *target = new VarExpr(id.mText);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = Expression();
        Expect("]");
        target = new IndexExpr(id.mText, idx);
      }
      return new IncDecExpr(true, op.Is("++"), target);
    }
    if (t.mType == TK_ID) {
      Token id = mLex.Next();
      CheckId(id);
      if (mLex.Peek().Is("(")) return CallRest(id);
      Expr *target = new VarExpr(id.mText);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = Expression();
        Expect("]");
        target = new IndexExpr(id.mText, idx);
      }
      if (mLex.Peek().Is("++") || mLex.Peek().Is("--")) {
        Token op = mLex.Next();
        target = new IncDecExpr(false, op.Is("++"), target);
      }
      return target;
    }
    return Primary();
  }

  Expr *Primary() {
    const Token &t = mLex.Peek();
    if (t.IsConstant()) {
      Token c = mLex.Next();
      return new ConstExpr(ConstValue(c));
    }
    if (t.Is("(")) {
      mLex.Next();
      Expr *e = Expression();
      Expect(")");
      return e;
    }
    throw Error(t);
  }

  Expr *SignedUnary() {
    vector<string> signs;
    while (IsSign(mLex.Peek())) signs.push_back(mLex.Next().mText);
    Expr *e;
    const Token &t = mLex.Peek();
    if (t.mType == TK_ID) {
      Token id = mLex.Next();
      CheckId(id);
      if (mLex.Peek().Is("(")) e = CallRest(id);
      else if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = Expression();
        Expect("]");
        e = new IndexExpr(id.mText, idx);
      } else e = new VarExpr(id.mText);
    } else e = Primary();
    for (int i = (int)signs.size() - 1; i >= 0; i--) e = new UnaryExpr(signs[i], e);
    return e;
  }

  // ---- statements ----

  Stmt *Statement() {
    const Token &t = mLex.Peek();
    if (t.Is(";")) {
      mLex.Next();
      return new EmptyStmt();
    }
    if (t.Is("return")) {
      mLex.Next();
      Expr *e = NULL;
      if (!mLex.Peek().Is(";")) e = Expression();
      Expect(";");
      return new ReturnStmt(e);
    }
    if (t.Is("{")) return Compound();
    if (t.Is("if")) {
      mLex.Next();
      Expect("(");
      Expr *c = Expression();
      Expect(")");
      Stmt *th = Statement();
      Stmt *el = NULL;
      if (mLex.Peek().mType == TK_ERR) throw Error(mLex.Peek());
      if (mLex.Peek().Is("else")) {
        mLex.Next();
        el = Statement();
      }
      return new IfStmt(c, th, el);
    }
    if (t.Is("while")) {
      mLex.Next();
      Expect("(");
      Expr *c = Expression();
      Expect(")");
      Stmt *b = Statement();
      return new WhileStmt(c, b);
    }
    if (t.Is("do")) {
      mLex.Next();
      Stmt *b = Statement();
      Expect("while");
      Expect("(");
      Expr *c = Expression();
      Expect(")");
      Expect(";");
      return new DoWhileStmt(b, c);
    }
    Expr *e = Expression();
    Expect(";");
    return new ExprStmt(e);
  }

  CompoundStmt *Compound() {
    Expect("{");
    mScopes.push_back(set<string>());
    CompoundStmt *c = new CompoundStmt();
    while (!mLex.Peek().Is("}")) {
      if (mLex.Peek().IsTypeSpec()) c->mList.push_back(Declaration());
      else c->mList.push_back(Statement());
    }
    Expect("}");
    mScopes.pop_back();
    return c;
  }

  DeclStmt *Declaration() {
    Token type = mLex.Next();
    Token id = ExpectId();
    DeclStmt *d = new DeclStmt();
    d->mTypeName = type.mText;
    RestOfDeclarators(d, id);
    return d;
  }

  void AddDeclarator(DeclStmt *d, const Token &id) {
    Declarator dc;
    dc.mName = id.mText;
    if (mLex.Peek().Is("[")) {
      mLex.Next();
      const Token &c = mLex.Peek();
      if (c.mType != TK_INT) throw Error(c);
      Token num = mLex.Next();
      Expect("]");
      dc.mIsArray = true;
      dc.mSize = atoi(num.mText.c_str());
      dc.mSizeText = num.mText;
    }
    d->mDecls.push_back(dc);
    if (!mScopes.empty()) mScopes.back().insert(id.mText);
  }

  void RestOfDeclarators(DeclStmt *d, const Token &firstId) {
    AddDeclarator(d, firstId);
    while (mLex.Peek().Is(",")) {
      mLex.Next();
      Token id = ExpectId();
      AddDeclarator(d, id);
    }
    Expect(";");
  }

  FunctionDef *FunctionRest(const string &retType, const Token &id) {
    FunctionDef *f = new FunctionDef();
    f->mRetType = retType;
    f->mName = id.mText;
    Expect("(");
    mScopes.push_back(set<string>());
    if (mLex.Peek().Is("void")) mLex.Next();
    else if (mLex.Peek().IsTypeSpec()) {
      while (true) {
        const Token &tt = mLex.Peek();
        if (!tt.IsTypeSpec()) throw Error(tt);
        Param p;
        p.mTypeName = mLex.Next().mText;
        if (mLex.Peek().Is("&")) {
          mLex.Next();
          p.mIsRef = true;
        }
        p.mName = ExpectId().mText;
        if (mLex.Peek().Is("[")) {
          mLex.Next();
          const Token &c = mLex.Peek();
          if (c.mType != TK_INT) throw Error(c);
          p.mSize = atoi(mLex.Next().mText.c_str());
          p.mIsArray = true;
          Expect("]");
        }
        mScopes.back().insert(p.mName);
        f->mParams.push_back(p);
        if (!mLex.Peek().Is(",")) break;
        mLex.Next();
      }
    }
    Expect(")");
    mCurFunc = &f->mName;
    f->mBody = Compound();
    mCurFunc = NULL;
    mScopes.pop_back();
    return f;
  }

  friend class Interpreter;
};

// ---------------------------------------------------------------------------
// Interpreter
// ---------------------------------------------------------------------------

class Interpreter {
public:
  Interpreter(const string &buf) : mLex(buf), mParser(mLex, *this), mGlobal(NULL), mEnv(NULL) {
    mGlobal = new Environment(NULL);
    mEnv = mGlobal;
  }

  void Run() {
    printf("Our-C running ...\n");
    while (true) {
      printf("> ");
      mLex.StartInput();
      if (mLex.AtEof()) {
        break;
      }
      try {
        ParseAndRun();
      } catch (SyntaxError &e) {
        PrintSyntaxError(e);
        mLex.SetRecorder(NULL);
        mParser.mScopes.clear();
        mParser.mCurFunc = NULL;
        mLex.SkipLineOf(e.mTok);
      } catch (DoneSignal &) {
        printf("Our-C exited ...\n");
        return;
      }
    }
  }

  // ---- services for the parser ----
  bool GlobalVarDefined(const string &name) { return name == "cin" || name == "cout" || mGlobal->Has(name); }

  bool FuncDefined(const string &name) {
    return IsSystemFunc(name) || mFuncs.find(name) != mFuncs.end();
  }

  static bool IsSystemFunc(const string &name) {
    return name == "ListAllVariables" || name == "ListAllFunctions" || name == "ListVariable" ||
           name == "ListFunction" || name == "Done";
  }

  // ---- services for the evaluator ----
  Variable *LookupVar(const string &name) {
    Variable *v = mEnv->Lookup(name);
    if (!v) throw RuntimeError("undefined " + name);
    return v;
  }

  void Print(const string &s) { fputs(s.c_str(), stdout); }

  void DeclareLocal(DeclStmt *d) {
    VType t = Value::TypeOf(d->mTypeName);
    for (size_t i = 0; i < d->mDecls.size(); i++)
      mEnv->Define(d->mDecls[i].mName, new Variable(t, d->mDecls[i].mIsArray, d->mDecls[i].mSize));
  }

  Value CallFunction(CallExpr *c) {
    const string &name = c->mName;
    if (IsSystemFunc(name)) return CallSystem(c);
    map<string, FunctionDef *>::iterator it = mFuncs.find(name);
    if (it == mFuncs.end()) throw RuntimeError("undefined function " + name);
    FunctionDef *f = it->second;
    Environment *callEnv = new Environment(mGlobal);
    for (size_t i = 0; i < f->mParams.size() && i < c->mArgs.size(); i++) {
      Param &p = f->mParams[i];
      VType t = Value::TypeOf(p.mTypeName);
      Expr *arg = c->mArgs[i];
      if (p.mIsArray) {
        Variable *av = arg->ArrayVar(*this);
        if (!av) throw RuntimeError("array expected");
        callEnv->Define(p.mName, new Variable(av->mType, true, av->mSize, av->mData));
      } else if (p.mIsRef) {
        Value *ref = arg->LRef(*this);
        callEnv->Define(p.mName, new Variable(t, false, 1, ref));
      } else {
        Value v = arg->Eval(*this).CoerceTo(t);
        Variable *nv = new Variable(t, false, 1);
        nv->mData[0] = v;
        callEnv->Define(p.mName, nv);
      }
    }
    Environment *saved = mEnv;
    mEnv = callEnv;
    Value result;
    try {
      ExecBlockInCurrentEnv(f->mBody);
    } catch (ReturnSignal &r) {
      result = r.mValue;
    } catch (...) {
      mEnv = saved;
      delete callEnv;
      throw;
    }
    mEnv = saved;
    delete callEnv;
    VType rt = Value::TypeOf(f->mRetType);
    if (rt == VT_VOID) return Value();
    return result.CoerceTo(rt);
  }

  void ExecBlockInCurrentEnv(CompoundStmt *c) {
    for (size_t i = 0; i < c->mList.size(); i++) c->mList[i]->Exec(*this);
  }

  // registered by the parser
  map<string, FunctionDef *> mFuncs;
  map<string, DeclStmt *> mVarDecls;

private:
  Lexer mLex;
  Parser mParser;
  Environment *mGlobal;
  Environment *mEnv;

  void PrintSyntaxError(const SyntaxError &e) {
    int line = mLex.RelLine(e.mTok);
#if PROJECT >= 3
    const char *sep = " ";
#else
    const char *sep = " : ";
#endif
    if (e.mKind == SyntaxError::UNRECOGNIZED)
      printf("Line %d : unrecognized token with first char%s'%s'\n", line, sep, e.mText.c_str());
    else if (e.mKind == SyntaxError::UNEXPECTED)
      printf("Line %d : unexpected token%s'%s'\n", line, sep, e.mText.c_str());
    else printf("Line %d : undefined identifier%s'%s'\n", line, sep, e.mText.c_str());
  }

  void ParseAndRun() {
    const Token &t = mLex.Peek();
    if (t.Is("void") || t.IsTypeSpec()) {
      vector<Token> rec;
      mLex.SetRecorder(&rec);
      Token type = mLex.Next();
      Token id = mParser.ExpectId();
      if (type.Is("void") || mLex.Peek().Is("(")) {
        if (!mLex.Peek().Is("(")) throw mParser.Error(mLex.Peek());
        FunctionDef *f = mParser.FunctionRest(type.mText, id);
        mLex.SetRecorder(NULL);
        f->mTokens = rec;
        bool existed = mFuncs.find(f->mName) != mFuncs.end();
        mFuncs[f->mName] = f;
        printf("%s of %s() entered ...\n", existed ? "New definition" : "Definition", f->mName.c_str());
        mLex.FinishInput();
        return;
      }
      DeclStmt *d = new DeclStmt();
      d->mTypeName = type.mText;
      mParser.RestOfDeclarators(d, id);
      mLex.SetRecorder(NULL);
      VType vt = Value::TypeOf(d->mTypeName);
      for (size_t i = 0; i < d->mDecls.size(); i++) {
        const Declarator &dc = d->mDecls[i];
        bool existed = mGlobal->Has(dc.mName);
        mGlobal->Define(dc.mName, new Variable(vt, dc.mIsArray, dc.mSize));
        DeclStmt *single = new DeclStmt();
        single->mTypeName = d->mTypeName;
        single->mDecls.push_back(dc);
        mVarDecls[dc.mName] = single;
        printf("%s of %s entered ...\n", existed ? "New definition" : "Definition", dc.mName.c_str());
      }
      mLex.FinishInput();
      return;
    }
    Stmt *s = mParser.Statement();
    mLex.FinishInput();
    ExecuteTop(s);
    printf("Statement executed ...\n");
  }

  void ExecuteTop(Stmt *s) {
#if PROJECT == 2
    Expr *e = s->AsExpr();
    CallExpr *c = dynamic_cast<CallExpr *>(e);
    if (c && IsSystemFunc(c->mName)) {
      try {
        c->Eval(*this);
      } catch (RuntimeError &) {
      }
    }
#else
    Environment *saved = mEnv;
    try {
      s->Exec(*this);
    } catch (RuntimeError &) {
    } catch (ReturnSignal &) {
    }
    mEnv = saved;
#endif
  }

  Value CallSystem(CallExpr *c) {
    const string &name = c->mName;
    if (name == "Done") throw DoneSignal();
    if (name == "ListAllVariables") {
      map<string, Variable *> &vars = mGlobal->Vars();
      for (map<string, Variable *>::iterator it = vars.begin(); it != vars.end(); ++it)
        printf("%s\n", it->first.c_str());
    } else if (name == "ListAllFunctions") {
      for (map<string, FunctionDef *>::iterator it = mFuncs.begin(); it != mFuncs.end(); ++it)
        printf("%s()\n", it->first.c_str());
    } else if (name == "ListVariable") {
      string n = c->mArgs.empty() ? "" : c->mArgs[0]->Eval(*this).ToString();
      map<string, DeclStmt *>::iterator it = mVarDecls.find(n);
      if (it != mVarDecls.end()) {
        const Declarator &dc = it->second->mDecls[0];
        if (dc.mIsArray) printf("%s %s[ %s ] ;\n", it->second->mTypeName.c_str(), dc.mName.c_str(), dc.mSizeText.c_str());
        else printf("%s %s ;\n", it->second->mTypeName.c_str(), dc.mName.c_str());
      }
    } else if (name == "ListFunction") {
      string n = c->mArgs.empty() ? "" : c->mArgs[0]->Eval(*this).ToString();
      map<string, FunctionDef *>::iterator it = mFuncs.find(n);
      if (it != mFuncs.end()) fputs(PrettyPrinter::Print(it->second->mTokens).c_str(), stdout);
    }
    return Value();
  }

  friend class CompoundStmt;
  friend class Parser;

public:
  void EnterBlock() { mEnv = new Environment(mEnv); }
  void LeaveBlock() {
    Environment *e = mEnv;
    mEnv = e->Parent();
    delete e;
  }
};

// ---- out-of-line definitions ----

bool Parser::VarDefined(const string &name) {
  for (size_t i = 0; i < mScopes.size(); i++)
    if (mScopes[i].count(name)) return true;
  return mIn.GlobalVarDefined(name);
}

bool Parser::FuncDefined(const string &name) {
  if (mCurFunc && *mCurFunc == name) return true;
  return mIn.FuncDefined(name);
}

Value Parser::ConstValue(const Token &t) {
  switch (t.mType) {
  case TK_INT: return Value::Int(atoi(t.mText.c_str()));
  case TK_FLOAT: return Value::Float(atof(t.mText.c_str()));
  case TK_BOOL: return Value::Bool(t.mText == "true");
  case TK_CHAR: {
    string body = t.mText.substr(1, t.mText.size() - 2);
    char c = body.empty() ? 0 : body[0];
    if (body.size() >= 2 && body[0] == '\\') {
      switch (body[1]) {
      case 'n': c = '\n'; break;
      case 't': c = '\t'; break;
      case '0': c = '\0'; break;
      default: c = body[1];
      }
    }
    return Value::Char(c);
  }
  case TK_STRING: {
    string body = t.mText.substr(1, t.mText.size() - 2), out;
    for (size_t i = 0; i < body.size(); i++) {
      if (body[i] == '\\' && i + 1 < body.size()) {
        i++;
        switch (body[i]) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case '0': out += '\0'; break;
        default: out += body[i];
        }
      } else out += body[i];
    }
    return Value::Str(out);
  }
  default: return Value();
  }
}

Value VarExpr::Eval(Interpreter &in) {
  if (mName == "cout" || mName == "cin") return Value();
  Variable *v = in.LookupVar(mName);
  return v->mData[0];
}

Value *VarExpr::LRef(Interpreter &in) {
  Variable *v = in.LookupVar(mName);
  return &v->mData[0];
}

Variable *VarExpr::ArrayVar(Interpreter &in) { return in.LookupVar(mName); }

Value *IndexExpr::LRef(Interpreter &in) {
  int i = mIndex->Eval(in).AsInt();
  Variable *v = in.LookupVar(mName);
  if (i < 0 || i >= v->mSize) throw RuntimeError("index out of range");
  return &v->mData[i];
}

Value CallExpr::Eval(Interpreter &in) { return in.CallFunction(this); }

Value BinaryExpr::Eval(Interpreter &in) {
  if (mOp == "<<" && mLeft->IsCoutChain()) {
    mLeft->Eval(in);
    Value v = mRight->Eval(in);
    in.Print(v.ToString());
    return v;
  }
  if (mOp == "&&") {
    if (!mLeft->Eval(in).AsBool()) return Value::Bool(false);
    return Value::Bool(mRight->Eval(in).AsBool());
  }
  if (mOp == "||") {
    if (mLeft->Eval(in).AsBool()) return Value::Bool(true);
    return Value::Bool(mRight->Eval(in).AsBool());
  }
  Value a = mLeft->Eval(in);
  Value b = mRight->Eval(in);
  return Apply(mOp, a, b);
}

Value BinaryExpr::Apply(const string &op, const Value &a, const Value &b) {
  bool anyFloat = a.mType == VT_FLOAT || b.mType == VT_FLOAT;
  if (op == "+") {
    if (a.mType == VT_STRING || b.mType == VT_STRING) return Value::Str(a.ToString() + b.ToString());
    if (anyFloat) return Value::Float(a.AsDouble() + b.AsDouble());
    return Value::Int(a.AsInt() + b.AsInt());
  }
  if (op == "-") {
    if (anyFloat) return Value::Float(a.AsDouble() - b.AsDouble());
    return Value::Int(a.AsInt() - b.AsInt());
  }
  if (op == "*") {
    if (anyFloat) return Value::Float(a.AsDouble() * b.AsDouble());
    return Value::Int(a.AsInt() * b.AsInt());
  }
  if (op == "/") {
    if (anyFloat) return Value::Float(a.AsDouble() / b.AsDouble());
    if (b.AsInt() == 0) throw RuntimeError("division by zero");
    return Value::Int(a.AsInt() / b.AsInt());
  }
  if (op == "%") {
    if (b.AsInt() == 0) throw RuntimeError("division by zero");
    return Value::Int(a.AsInt() % b.AsInt());
  }
  if (op == "<<") return Value::Int(a.AsInt() << b.AsInt());
  if (op == ">>") return Value::Int(a.AsInt() >> b.AsInt());
  if (op == "&") return Value::Int(a.AsInt() & b.AsInt());
  if (op == "|") return Value::Int(a.AsInt() | b.AsInt());
  if (op == "^") return Value::Int(a.AsInt() ^ b.AsInt());
  if (op == "==" || op == "!=") {
    bool eq;
    if (a.mType == VT_STRING || b.mType == VT_STRING) eq = a.ToString() == b.ToString();
    else if (a.mType == VT_BOOL || b.mType == VT_BOOL) eq = a.AsBool() == b.AsBool();
    else eq = a.AsDouble() == b.AsDouble();
    return Value::Bool(op == "==" ? eq : !eq);
  }
  if (a.mType == VT_STRING && b.mType == VT_STRING) {
    int c = a.mStr.compare(b.mStr);
    if (op == "<") return Value::Bool(c < 0);
    if (op == ">") return Value::Bool(c > 0);
    if (op == "<=") return Value::Bool(c <= 0);
    return Value::Bool(c >= 0);
  }
  double x = a.AsDouble(), y = b.AsDouble();
  if (op == "<") return Value::Bool(x < y);
  if (op == ">") return Value::Bool(x > y);
  if (op == "<=") return Value::Bool(x <= y);
  return Value::Bool(x >= y);
}

void DeclStmt::Exec(Interpreter &in) { in.DeclareLocal(this); }

void CompoundStmt::Exec(Interpreter &in) {
  in.EnterBlock();
  try {
    for (size_t i = 0; i < mList.size(); i++) mList[i]->Exec(in);
  } catch (...) {
    in.LeaveBlock();
    throw;
  }
  in.LeaveBlock();
}

// ============================================================================

int main() {
  InputSource src;
  src.LoadAll();
#if PROJECT == 1
  Calculator calc(src.mBuf);
  calc.Run();
#else
  Interpreter in(src.mBuf);
  in.Run();
#endif
  return 0;
}
