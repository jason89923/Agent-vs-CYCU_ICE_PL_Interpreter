// OurC interpreter (Project 1 : calculator ; Project 2 : syntax checker / pretty printer ;
// Project 3 : interpreter without function calls ; Project 4 : with function calls)
#define PROJECT 3
// only Project 2 test data reports errors with the ':' separator
#if PROJECT == 2
#define C_SEP ": "
#else
#define C_SEP ""
#endif

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
using namespace std;

// ============================================================ input / tokens

class InputSource {
public:
  InputSource() : mPos(0), mLine(1) {}

  void LoadAll() {
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0) mText.append(buf, n);
  }

  int Peek(int ahead = 0) const {
    size_t p = mPos + ahead;
    return p < mText.size() ? (unsigned char) mText[p] : -1;
  }

  int Get() {
    int c = Peek();
    if (c == -1) return -1;
    mPos++;
    if (c == '\n') mLine++;
    return c;
  }

  int Line() const { return mLine; }

  void SkipLine() {
    while (true) {
      int c = Get();
      if (c == -1 || c == '\n') return;
    }
  }

private:
  string mText;
  size_t mPos;
  int mLine;
};

enum TokenKind { TK_EOF, TK_ID, TK_KEYWORD, TK_INT, TK_FLOAT, TK_CHAR, TK_STRING, TK_BOOL, TK_OP };

class Token {
public:
  Token() : mKind(TK_EOF), mLine(0) {}
  Token(TokenKind k, const string &t, int line) : mKind(k), mText(t), mLine(line) {}

  bool Is(const char *s) const { return (mKind == TK_OP || mKind == TK_KEYWORD) && mText == s; }
  bool IsConstant() const {
    return mKind == TK_INT || mKind == TK_FLOAT || mKind == TK_CHAR || mKind == TK_STRING || mKind == TK_BOOL;
  }
  bool IsTypeSpecifier() const {
    return mKind == TK_KEYWORD &&
           (mText == "int" || mText == "char" || mText == "float" || mText == "string" || mText == "bool");
  }

  TokenKind mKind;
  string mText;
  int mLine;
};

// ============================================================ errors / signals

class InterpError {
public:
  InterpError(int line) : mLine(line) {}
  virtual ~InterpError() {}
  int Line() const { return mLine; }
  virtual string CalcMessage() const = 0;    // Project 1 style
  virtual string CMessage() const = 0;       // Project 2-4 style (without the line prefix)
private:
  int mLine;
};

class LexicalError : public InterpError {
public:
  LexicalError(char c, int line) : InterpError(line), mChar(c) {}
  string CalcMessage() const { return string("Unrecognized token with first char : '") + mChar + "'"; }
  string CMessage() const { return string("unrecognized token with first char ") + C_SEP + "'" + mChar + "'"; }
private:
  char mChar;
};

class SyntaxError : public InterpError {
public:
  SyntaxError(const Token &t) : InterpError(t.mLine), mText(t.mText) {}
  string CalcMessage() const { return "Unexpected token : '" + mText + "'"; }
  string CMessage() const { return string("unexpected token ") + C_SEP + "'" + mText + "'"; }
private:
  string mText;
};

class SemanticError : public InterpError {
public:
  SemanticError(const string &name, int line) : InterpError(line), mName(name) {}
  string CalcMessage() const { return "Undefined identifier : '" + mName + "'"; }
  string CMessage() const { return string("undefined identifier ") + C_SEP + "'" + mName + "'"; }
private:
  string mName;
};

class CalcRuntimeError : public InterpError {
public:
  CalcRuntimeError() : InterpError(0) {}
  string CalcMessage() const { return "Error"; }
  string CMessage() const { return "Error"; }
};

class EofSignal {};
class DoneSignal {};

// ============================================================ scanners

class BaseScanner {
public:
  BaseScanner(InputSource &in) : mIn(in), mHasPeek(false), mBase(1) {}
  virtual ~BaseScanner() {}

  const Token &Peek() {
    if (!mHasPeek) {
      mPeek = Scan();
      mHasPeek = true;
    }
    return mPeek;
  }

  Token Next() {
    Peek();
    mHasPeek = false;
    return mPeek;
  }

  // drop the rest of the current line (after an error)
  void DiscardLine() {
    if (!(mHasPeek && mPeek.mKind == TK_EOF)) mIn.SkipLine();
    mHasPeek = false;
  }

  // after a complete input : if the rest of the line is blank (or a comment), consume it
  void FinishInput() {
    if (mHasPeek) return;
    while (mIn.Peek() == ' ' || mIn.Peek() == '\t' || mIn.Peek() == '\r') mIn.Get();
    if (mIn.Peek() == '\n') mIn.Get();
    else if (mIn.Peek() == '/' && mIn.Peek(1) == '/') mIn.SkipLine();
  }

  void StartInput() { mBase = mHasPeek ? mPeek.mLine : mIn.Line(); }
  int RelLine(int absLine) const { return absLine - mBase + 1; }

  void SkipFirstLine() { mIn.SkipLine(); }

protected:
  virtual Token ScanToken(int line) = 0;

  InputSource &mIn;

  static bool IsLetter(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
  static bool IsDigit(int c) { return c >= '0' && c <= '9'; }

  string ReadIdent() {
    string s;
    while (IsLetter(mIn.Peek()) || IsDigit(mIn.Peek()) || mIn.Peek() == '_') s += (char) mIn.Get();
    return s;
  }

  bool StartsNumber() const { return IsDigit(mIn.Peek()) || (mIn.Peek() == '.' && IsDigit(mIn.Peek(1))); }

  Token ReadNumber(int line) {
    string s;
    bool isFloat = false;
    while (IsDigit(mIn.Peek())) s += (char) mIn.Get();
    if (mIn.Peek() == '.') {
      isFloat = true;
      s += (char) mIn.Get();
      while (IsDigit(mIn.Peek())) s += (char) mIn.Get();
    }
    return Token(isFloat ? TK_FLOAT : TK_INT, s, line);
  }

private:
  void SkipWhite() {
    while (true) {
      int c = mIn.Peek();
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') mIn.Get();
      else if (c == '/' && mIn.Peek(1) == '/') mIn.SkipLine();
      else return;
    }
  }

  Token Scan() {
    SkipWhite();
    int line = mIn.Line();
    if (mIn.Peek() == -1) return Token(TK_EOF, "", line);
    return ScanToken(line);
  }

  bool mHasPeek;
  Token mPeek;
  int mBase;
};

class CalcScanner : public BaseScanner {
public:
  CalcScanner(InputSource &in) : BaseScanner(in) {}
protected:
  Token ScanToken(int line) {
    int c = mIn.Peek();
    if (IsLetter(c)) return Token(TK_ID, ReadIdent(), line);
    if (StartsNumber()) return ReadNumber(line);
    int d = mIn.Peek(1);
    if ((c == ':' && d == '=') || (c == '<' && d == '>') || (c == '>' && d == '=') || (c == '<' && d == '=')) {
      mIn.Get();
      mIn.Get();
      return Token(TK_OP, string(1, (char) c) + (char) d, line);
    }
    if (string("+-*/()=<>;").find((char) c) != string::npos) {
      mIn.Get();
      return Token(TK_OP, string(1, (char) c), line);
    }
    throw LexicalError((char) c, line);
  }
};

class CScanner : public BaseScanner {
public:
  CScanner(InputSource &in) : BaseScanner(in) {}
protected:
  Token ScanToken(int line) {
    int c = mIn.Peek();
    if (IsLetter(c)) {
      string s = ReadIdent();
      if (s == "true" || s == "false") return Token(TK_BOOL, s, line);
      static const char *kw[] = {"int", "float", "char", "bool", "string", "void", "if", "else",
                                 "while", "do", "return", NULL};
      for (int i = 0; kw[i]; i++)
        if (s == kw[i]) return Token(TK_KEYWORD, s, line);
      return Token(TK_ID, s, line);
    }
    if (StartsNumber()) return ReadNumber(line);
    if (c == '\'' || c == '"') return ReadQuoted(line);
    int d = mIn.Peek(1);
    static const char *two[] = {"++", "--", "+=", "-=", "*=", "/=", "%=", ">=", "<=", "==", "!=",
                                "&&", "||", ">>", "<<", NULL};
    for (int i = 0; two[i]; i++)
      if (two[i][0] == c && two[i][1] == d) {
        mIn.Get();
        mIn.Get();
        return Token(TK_OP, two[i], line);
      }
    if (string("+-*/%^><=!&|;,?:()[]{}").find((char) c) != string::npos) {
      mIn.Get();
      return Token(TK_OP, string(1, (char) c), line);
    }
    throw LexicalError((char) c, line);
  }

private:
  Token ReadQuoted(int line) {
    int q = mIn.Get();
    string s(1, (char) q);
    while (true) {
      int c = mIn.Peek();
      if (c == -1 || c == '\n') break;
      s += (char) mIn.Get();
      if (c == '\\' && mIn.Peek() != -1 && mIn.Peek() != '\n') s += (char) mIn.Get();
      else if (c == q) break;
    }
    return Token(q == '\'' ? TK_CHAR : TK_STRING, s, line);
  }
};

// ============================================================ values

enum VType { VT_INT, VT_FLOAT, VT_CHAR, VT_BOOL, VT_STRING, VT_VOID };

class Value {
public:
  Value() : mType(VT_VOID), mInt(0), mFloat(0), mBool(false), mChar(0) {}

  static Value Int(int v) { Value r; r.mType = VT_INT; r.mInt = v; return r; }
  static Value Float(double v) { Value r; r.mType = VT_FLOAT; r.mFloat = v; return r; }
  static Value Bool(bool v) { Value r; r.mType = VT_BOOL; r.mBool = v; return r; }
  static Value Char(char v) { Value r; r.mType = VT_CHAR; r.mChar = v; return r; }
  static Value Str(const string &v) { Value r; r.mType = VT_STRING; r.mStr = v; return r; }

  static Value Default(VType t) {
    switch (t) {
      case VT_INT: return Int(0);
      case VT_FLOAT: return Float(0);
      case VT_CHAR: return Char(0);
      case VT_BOOL: return Bool(false);
      case VT_STRING: return Str("");
      default: return Value();
    }
  }

  static VType TypeOf(const string &name) {
    if (name == "int") return VT_INT;
    if (name == "float") return VT_FLOAT;
    if (name == "char") return VT_CHAR;
    if (name == "bool") return VT_BOOL;
    if (name == "string") return VT_STRING;
    return VT_VOID;
  }

  static string FormatFloat(double d) {
    char buf[64];
    sprintf(buf, "%.3f", d);
    return buf;
  }

  bool IsNumber() const { return mType == VT_INT || mType == VT_FLOAT; }
  double Num() const {
    if (mType == VT_FLOAT) return mFloat;
    if (mType == VT_CHAR) return mChar;
    if (mType == VT_BOOL) return mBool ? 1 : 0;
    return mInt;
  }
  int IntVal() const {
    if (mType == VT_FLOAT) return (int) mFloat;
    if (mType == VT_CHAR) return mChar;
    if (mType == VT_BOOL) return mBool ? 1 : 0;
    return mInt;
  }
  bool Truth() const {
    if (mType == VT_BOOL) return mBool;
    if (mType == VT_STRING) return !mStr.empty();
    return Num() != 0;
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

  Value ConvertTo(VType t) const {
    if (t == mType || t == VT_VOID || mType == VT_VOID) return *this;
    switch (t) {
      case VT_INT: return Int(IntVal());
      case VT_FLOAT: return Float(Num());
      case VT_CHAR: return Char(mType == VT_STRING ? (mStr.empty() ? 0 : mStr[0]) : (char) IntVal());
      case VT_BOOL: return Bool(Truth());
      case VT_STRING: return Str(ToString());
      default: return *this;
    }
  }

  VType mType;
  int mInt;
  double mFloat;
  bool mBool;
  char mChar;
  string mStr;
};

// ============================================================ Project 1 : calculator

class CalcInterpreter {
public:
  CalcInterpreter(InputSource &in, string &out) : mSc(in), mOut(out), mPendingActive(false) {}

  void Run() {
    mSc.SkipFirstLine();
    mOut += "Program starts...\n";
    while (true) {
      mOut += "> ";
      mPendingActive = false;
      try {
        if (!Command()) break;
      } catch (InterpError &e) {
        mOut += e.CalcMessage() + "\n";
        mSc.DiscardLine();
      }
    }
    mOut += "Program exits...\n";
  }

private:
  // checks the identifier read just before, once the following token is accepted
  void FirePending() {
    if (mPendingActive) {
      mPendingActive = false;
      throw SemanticError(mPendingName, mPendingLine);
    }
  }

  Token Consume() {
    mSc.Peek();
    FirePending();
    return mSc.Next();
  }

  void Expect(const char *op) {
    if (!mSc.Peek().Is(op)) throw SyntaxError(mSc.Peek());
    Consume();
  }

  Value UseIdent(const Token &id) {
    map<string, Value>::iterator it = mVars.find(id.mText);
    if (it != mVars.end()) return it->second;
    mPendingActive = true;
    mPendingName = id.mText;
    mPendingLine = id.mLine;
    return Value::Int(1);
  }

  bool Command() {
    Token t = mSc.Peek();
    if (t.mKind == TK_EOF) return false;
    if (t.mKind == TK_ID && t.mText == "quit") {
      mSc.Next();
      return false;
    }
    Value v;
    if (t.mKind == TK_ID) {
      Consume();
      if (mSc.Peek().Is(":=")) {
        Consume();
        v = ArithExp();
        Expect(";");
        mVars[t.mText] = v;
        Print(v);
        return true;
      }
      Value first = UseIdent(t);
      v = ArithRest(TermRest(first));
    } else {
      v = ArithExp();
    }
    v = MaybeBoolean(v);
    Expect(";");
    Print(v);
    return true;
  }

  void Print(const Value &v) { mOut += v.ToString() + "\n"; }

  static bool IsRelOp(const Token &t) {
    return t.Is("=") || t.Is("<>") || t.Is(">") || t.Is("<") || t.Is(">=") || t.Is("<=");
  }

  Value MaybeBoolean(const Value &left) {
    if (!IsRelOp(mSc.Peek())) return left;
    string op = Consume().mText;
    Value right = ArithExp();
    double a = left.Num(), b = right.Num();
    bool eq = fabs(a - b) <= 0.0001;
    bool r;
    if (op == "=") r = eq;
    else if (op == "<>") r = !eq;
    else if (op == ">") r = !eq && a > b;
    else if (op == "<") r = !eq && a < b;
    else if (op == ">=") r = eq || a > b;
    else r = eq || a < b;
    return Value::Bool(r);
  }

  Value ArithExp() { return ArithRest(Term()); }

  Value ArithRest(Value v) {
    while (mSc.Peek().Is("+") || mSc.Peek().Is("-")) {
      string op = Consume().mText;
      Value r = Term();
      v = Arith(op, v, r);
    }
    return v;
  }

  Value Term() { return TermRest(Factor()); }

  Value TermRest(Value v) {
    while (mSc.Peek().Is("*") || mSc.Peek().Is("/")) {
      string op = Consume().mText;
      Value r = Factor();
      v = Arith(op, v, r);
    }
    return v;
  }

  Value Arith(const string &op, const Value &a, const Value &b) {
    bool isInt = a.mType == VT_INT && b.mType == VT_INT;
    if (op == "/") {
      if (b.Num() == 0) throw CalcRuntimeError();
      if (isInt && a.mInt % b.mInt == 0) return Value::Int(a.mInt / b.mInt);
      return Value::Float(a.Num() / b.Num());
    }
    if (isInt) {
      if (op == "+") return Value::Int(a.mInt + b.mInt);
      if (op == "-") return Value::Int(a.mInt - b.mInt);
      return Value::Int(a.mInt * b.mInt);
    }
    if (op == "+") return Value::Float(a.Num() + b.Num());
    if (op == "-") return Value::Float(a.Num() - b.Num());
    return Value::Float(a.Num() * b.Num());
  }

  static Value NumValue(const Token &t, bool negative) {
    if (t.mKind == TK_INT) {
      int v = atoi(t.mText.c_str());
      return Value::Int(negative ? -v : v);
    }
    double d = atof(t.mText.c_str());
    return Value::Float(negative ? -d : d);
  }

  Value Factor() {
    Token t = mSc.Peek();
    if (t.mKind == TK_ID) {
      Consume();
      return UseIdent(t);
    }
    if (t.mKind == TK_INT || t.mKind == TK_FLOAT) {
      Consume();
      return NumValue(t, false);
    }
    if (t.Is("+") || t.Is("-")) {
      Consume();
      Token n = mSc.Peek();
      if (n.mKind != TK_INT && n.mKind != TK_FLOAT) throw SyntaxError(n);
      Consume();
      return NumValue(n, t.Is("-"));
    }
    if (t.Is("(")) {
      Consume();
      Value v = ArithExp();
      Expect(")");
      return v;
    }
    throw SyntaxError(t);
  }

  CalcScanner mSc;
  string &mOut;
  map<string, Value> mVars;
  bool mPendingActive;
  string mPendingName;
  int mPendingLine;
};

// ============================================================ Projects 2-4 : runtime storage

class ExecError {
public:
  ExecError(const string &m) : mMsg(m) {}
  string mMsg;
};

class ReturnSignal {
public:
  ReturnSignal(const Value &v) : mValue(v) {}
  Value mValue;
};

class Variable {
public:
  Variable(VType t, int arraySize)
      : mType(t), mIsArray(arraySize >= 0), mSize(arraySize < 0 ? 1 : (arraySize == 0 ? 1 : arraySize)) {
    mStorage.assign(mSize, Value::Default(t));
    mCells = &mStorage[0];
  }
  // alias (reference) to cells owned by another variable
  Variable(VType t, bool isArray, int size, Value *cells) : mType(t), mIsArray(isArray), mSize(size), mCells(cells) {}

  Value &At(int i) {
    if (i < 0 || i >= mSize) throw ExecError("index out of range");
    return mCells[i];
  }

  VType mType;
  bool mIsArray;
  int mSize;
  Value *mCells;
  vector<Value> mStorage;
};

class Env {
public:
  Env(Env *parent) : mParent(parent) {}
  ~Env() {
    for (map<string, Variable *>::iterator it = mVars.begin(); it != mVars.end(); ++it) delete it->second;
  }

  Variable *Find(const string &name) {
    for (Env *e = this; e != NULL; e = e->mParent) {
      map<string, Variable *>::iterator it = e->mVars.find(name);
      if (it != e->mVars.end()) return it->second;
    }
    return NULL;
  }

  bool HasLocal(const string &name) const { return mVars.count(name) > 0; }

  void Define(const string &name, Variable *v) {
    map<string, Variable *>::iterator it = mVars.find(name);
    if (it != mVars.end()) delete it->second;
    mVars[name] = v;
  }

  const map<string, Variable *> &Vars() const { return mVars; }

private:
  map<string, Variable *> mVars;
  Env *mParent;
};

class Expr;
class FuncDef;

class Runtime {
public:
  Runtime(string &out) : mOut(out), mGlobal(new Env(NULL)) { mCurrent = mGlobal; }

  string &Out() { return mOut; }
  Env *Current() { return mCurrent; }
  void SetCurrent(Env *e) { mCurrent = e; }
  Env *Global() { return mGlobal; }

  Variable *Lookup(const string &name) {
    Variable *v = mCurrent->Find(name);
    if (v == NULL) throw ExecError("undefined variable " + name);
    return v;
  }

  bool HasGlobalVar(const string &name) const { return mGlobal->HasLocal(name); }
  bool HasFunction(const string &name) const { return mFuncs.count(name) > 0 || IsBuiltin(name); }

  static bool IsBuiltin(const string &name) {
    return name == "ListAllVariables" || name == "ListAllFunctions" || name == "ListVariable" ||
           name == "ListFunction" || name == "Done";
  }

  bool DefineGlobal(const string &name, const string &type, int size, const string &declText) {
    bool existed = HasGlobalVar(name);
    mGlobal->Define(name, new Variable(Value::TypeOf(type), size));
    mDeclText[name] = declText;
    return existed;
  }

  bool DefineFunction(FuncDef *f);
  Value CallFunction(const string &name, const vector<Expr *> &args);

private:
  void PrintFunction(const string &name);

  string &mOut;
  Env *mGlobal;
  Env *mCurrent;
  map<string, FuncDef *> mFuncs;
  map<string, string> mDeclText;
};

// ============================================================ expressions

class Operators {
public:
  static Value Arith(const string &op, const Value &a, const Value &b) {
    if (op == "+" && (a.mType == VT_STRING || b.mType == VT_STRING || (a.mType == VT_CHAR && b.mType == VT_CHAR)))
      return Value::Str(a.ToString() + b.ToString());
    bool isInt = (a.mType != VT_FLOAT && b.mType != VT_FLOAT);
    if (op == "%" || op == "<<" || op == ">>" || op == "&" || op == "|" || op == "^") {
      int x = a.IntVal(), y = b.IntVal();
      if (op == "%") {
        if (y == 0) throw ExecError("division by zero");
        return Value::Int(x % y);
      }
      if (op == "<<") return Value::Int(x << y);
      if (op == ">>") return Value::Int(x >> y);
      if (op == "&") return Value::Int(x & y);
      if (op == "|") return Value::Int(x | y);
      return Value::Int(x ^ y);
    }
    if (isInt) {
      int x = a.IntVal(), y = b.IntVal();
      if (op == "+") return Value::Int(x + y);
      if (op == "-") return Value::Int(x - y);
      if (op == "*") return Value::Int(x * y);
      if (y == 0) throw ExecError("division by zero");
      return Value::Int(x / y);
    }
    double x = a.Num(), y = b.Num();
    if (op == "+") return Value::Float(x + y);
    if (op == "-") return Value::Float(x - y);
    if (op == "*") return Value::Float(x * y);
    if (y == 0) throw ExecError("division by zero");
    return Value::Float(x / y);
  }

  static Value Compare(const string &op, const Value &a, const Value &b) {
    int cmp;
    if (a.mType == VT_STRING || b.mType == VT_STRING) {
      string x = a.ToString(), y = b.ToString();
      cmp = x < y ? -1 : (x > y ? 1 : 0);
    } else if (a.mType == VT_FLOAT || b.mType == VT_FLOAT) {
      double x = a.Num(), y = b.Num();
      cmp = fabs(x - y) < 0.0001 ? 0 : (x < y ? -1 : 1);
    } else {
      int x = a.IntVal(), y = b.IntVal();
      cmp = x < y ? -1 : (x > y ? 1 : 0);
    }
    if (op == "==") return Value::Bool(cmp == 0);
    if (op == "!=") return Value::Bool(cmp != 0);
    if (op == "<") return Value::Bool(cmp < 0);
    if (op == ">") return Value::Bool(cmp > 0);
    if (op == "<=") return Value::Bool(cmp <= 0);
    return Value::Bool(cmp >= 0);
  }
};

class Expr {
public:
  virtual ~Expr() {}
  virtual string Text() const = 0;
  virtual Value Eval(Runtime &rt) = 0;
  virtual bool IsCoutVar() const { return false; }
  virtual bool IsCoutChain() const { return false; }
};

class ConstExpr : public Expr {
public:
  ConstExpr(const Token &t) : mText(t.mText) {
    switch (t.mKind) {
      case TK_INT: mValue = Value::Int(atoi(t.mText.c_str())); break;
      case TK_FLOAT: mValue = Value::Float(atof(t.mText.c_str())); break;
      case TK_BOOL: mValue = Value::Bool(t.mText == "true"); break;
      case TK_CHAR: {
        string s = Unescape(t.mText);
        mValue = Value::Char(s.empty() ? 0 : s[0]);
        break;
      }
      default: mValue = Value::Str(Unescape(t.mText)); break;
    }
  }

  string Text() const { return mText; }
  Value Eval(Runtime &) { return mValue; }

private:
  static string Unescape(const string &quoted) {
    string s;
    size_t end = quoted.size();
    if (end >= 2 && quoted[end - 1] == quoted[0]) end--;
    for (size_t i = 1; i < end; i++) {
      char c = quoted[i];
      if (c == '\\' && i + 1 < end) {
        char d = quoted[++i];
        if (d == 'n') s += '\n';
        else if (d == 't') s += '\t';
        else if (d == '0') s += '\0';
        else s += d;
      } else {
        s += c;
      }
    }
    return s;
  }

  string mText;
  Value mValue;
};

class VarExpr : public Expr {
public:
  VarExpr(const string &name, Expr *index) : mName(name), mIndex(index) {}

  string Text() const { return mIndex ? mName + "[ " + mIndex->Text() + " ]" : mName; }
  bool IsCoutVar() const { return mName == "cout" && mIndex == NULL; }

  Value Eval(Runtime &rt) {
    if (mName == "cout" || mName == "cin") return Value();
    return *Ref(rt);
  }

  Value *Ref(Runtime &rt) {
    Variable *v = rt.Lookup(mName);
    if (mIndex) return &v->At(mIndex->Eval(rt).IntVal());
    return &v->mCells[0];
  }

  Variable *GetVariable(Runtime &rt) { return rt.Lookup(mName); }
  Expr *Index() const { return mIndex; }
  const string &Name() const { return mName; }

private:
  string mName;
  Expr *mIndex;
};

class CallExpr : public Expr {
public:
  CallExpr(const string &name, const vector<Expr *> &args) : mName(name), mArgs(args) {}

  string Text() const {
    if (mArgs.empty()) return mName + "()";
    string s = mName + "( ";
    for (size_t i = 0; i < mArgs.size(); i++) {
      if (i) s += ", ";
      s += mArgs[i]->Text();
    }
    return s + " )";
  }

  Value Eval(Runtime &rt) { return rt.CallFunction(mName, mArgs); }
  bool IsBuiltinCall() const { return Runtime::IsBuiltin(mName); }

private:
  string mName;
  vector<Expr *> mArgs;
};

class ParenExpr : public Expr {
public:
  ParenExpr(Expr *e) : mInner(e) {}
  string Text() const { return "( " + mInner->Text() + " )"; }
  Value Eval(Runtime &rt) { return mInner->Eval(rt); }
private:
  Expr *mInner;
};

class UnaryExpr : public Expr {
public:
  UnaryExpr(const string &op, Expr *e) : mOp(op), mOperand(e) {}
  string Text() const { return mOp + mOperand->Text(); }
  Value Eval(Runtime &rt) {
    Value v = mOperand->Eval(rt);
    if (mOp == "!") return Value::Bool(!v.Truth());
    if (mOp == "+") return v;
    if (v.mType == VT_FLOAT) return Value::Float(-v.mFloat);
    return Value::Int(-v.IntVal());
  }
private:
  string mOp;
  Expr *mOperand;
};

class IncDecExpr : public Expr {
public:
  IncDecExpr(const string &op, VarExpr *target, bool prefix) : mOp(op), mTarget(target), mPrefix(prefix) {}
  string Text() const { return mPrefix ? mOp + mTarget->Text() : mTarget->Text() + mOp; }
  Value Eval(Runtime &rt) {
    Value *p = mTarget->Ref(rt);
    Value old = *p;
    int delta = mOp == "++" ? 1 : -1;
    if (p->mType == VT_FLOAT) p->mFloat += delta;
    else if (p->mType == VT_CHAR) p->mChar += delta;
    else p->mInt += delta;
    return mPrefix ? *p : old;
  }
private:
  string mOp;
  VarExpr *mTarget;
  bool mPrefix;
};

class BinaryExpr : public Expr {
public:
  BinaryExpr(const string &op, Expr *l, Expr *r) : mOp(op), mLeft(l), mRight(r) {
    mIsCout = op == "<<" && (l->IsCoutVar() || l->IsCoutChain());
  }

  string Text() const { return mLeft->Text() + " " + mOp + " " + mRight->Text(); }
  bool IsCoutChain() const { return mIsCout; }

  Value Eval(Runtime &rt) {
    if (mIsCout) {
      mLeft->Eval(rt);
      Value v = mRight->Eval(rt);
      rt.Out() += v.ToString();
      return v;
    }
    if (mOp == "&&") {
      if (!mLeft->Eval(rt).Truth()) return Value::Bool(false);
      return Value::Bool(mRight->Eval(rt).Truth());
    }
    if (mOp == "||") {
      if (mLeft->Eval(rt).Truth()) return Value::Bool(true);
      return Value::Bool(mRight->Eval(rt).Truth());
    }
    Value a = mLeft->Eval(rt);
    Value b = mRight->Eval(rt);
    if (mOp == "==" || mOp == "!=" || mOp == "<" || mOp == ">" || mOp == "<=" || mOp == ">=")
      return Operators::Compare(mOp, a, b);
    return Operators::Arith(mOp, a, b);
  }

private:
  string mOp;
  Expr *mLeft;
  Expr *mRight;
  bool mIsCout;
};

class AssignExpr : public Expr {
public:
  AssignExpr(const string &op, VarExpr *target, Expr *rhs) : mOp(op), mTarget(target), mRhs(rhs) {}
  string Text() const { return mTarget->Text() + " " + mOp + " " + mRhs->Text(); }
  Value Eval(Runtime &rt) {
    Value v = mRhs->Eval(rt);
    Value *p = mTarget->Ref(rt);
    if (mOp != "=") v = Operators::Arith(mOp.substr(0, 1), *p, v);
    *p = v.ConvertTo(p->mType);
    return *p;
  }
private:
  string mOp;
  VarExpr *mTarget;
  Expr *mRhs;
};

class CondExpr : public Expr {
public:
  CondExpr(Expr *c, Expr *a, Expr *b) : mCond(c), mThen(a), mElse(b) {}
  string Text() const { return mCond->Text() + " ? " + mThen->Text() + " : " + mElse->Text(); }
  Value Eval(Runtime &rt) { return mCond->Eval(rt).Truth() ? mThen->Eval(rt) : mElse->Eval(rt); }
private:
  Expr *mCond;
  Expr *mThen;
  Expr *mElse;
};

class CommaExpr : public Expr {
public:
  CommaExpr(const vector<Expr *> &items) : mItems(items) {}
  string Text() const {
    string s;
    for (size_t i = 0; i < mItems.size(); i++) {
      if (i) s += ", ";
      s += mItems[i]->Text();
    }
    return s;
  }
  Value Eval(Runtime &rt) {
    Value v;
    for (size_t i = 0; i < mItems.size(); i++) v = mItems[i]->Eval(rt);
    return v;
  }
private:
  vector<Expr *> mItems;
};

// ============================================================ statements

class Stmt {
public:
  virtual ~Stmt() {}
  virtual void Print(string &out, int indent) const = 0;
  virtual void Exec(Runtime &rt) = 0;
  virtual bool IsCompound() const { return false; }
  // prints only the inner lines of a compound statement (no braces)
  virtual void PrintItems(string &, int) const {}

  static string Spaces(int n) { return string(n, ' '); }

  // prints "header" followed by a controlled statement
  static void PrintControlled(string &out, int indent, const string &header, const Stmt *body) {
    if (body->IsCompound()) {
      out += Spaces(indent) + header + " {\n";
      body->PrintItems(out, indent + 2);
      out += Spaces(indent) + "}\n";
    } else {
      out += Spaces(indent) + header + "\n";
      body->Print(out, indent + 2);
    }
  }
};

class NullStmt : public Stmt {
public:
  void Print(string &out, int indent) const { out += Spaces(indent) + ";\n"; }
  void Exec(Runtime &) {}
};

class ExprStmt : public Stmt {
public:
  ExprStmt(Expr *e) : mExpr(e) {}
  void Print(string &out, int indent) const { out += Spaces(indent) + mExpr->Text() + " ;\n"; }
  void Exec(Runtime &rt) { mExpr->Eval(rt); }
  Expr *GetExpr() const { return mExpr; }
private:
  Expr *mExpr;
};

class ReturnStmt : public Stmt {
public:
  ReturnStmt(Expr *e) : mExpr(e) {}
  void Print(string &out, int indent) const {
    out += Spaces(indent) + "return" + (mExpr ? " " + mExpr->Text() : string("")) + " ;\n";
  }
  void Exec(Runtime &rt) { throw ReturnSignal(mExpr ? mExpr->Eval(rt) : Value()); }
private:
  Expr *mExpr;
};

class Declarator {
public:
  Declarator() : mSize(-1) {}
  string Text() const { return mSize >= 0 ? mName + "[ " + mSizeText + " ]" : mName; }
  string mName;
  string mSizeText;
  int mSize;
};

class DeclStmt : public Stmt {
public:
  DeclStmt(const string &type, const vector<Declarator> &decls) : mType(type), mDecls(decls) {}
  void Print(string &out, int indent) const {
    string s = Spaces(indent) + mType + " ";
    for (size_t i = 0; i < mDecls.size(); i++) {
      if (i) s += ", ";
      s += mDecls[i].Text();
    }
    out += s + " ;\n";
  }
  void Exec(Runtime &rt) {
    for (size_t i = 0; i < mDecls.size(); i++)
      rt.Current()->Define(mDecls[i].mName, new Variable(Value::TypeOf(mType), mDecls[i].mSize));
  }
private:
  string mType;
  vector<Declarator> mDecls;
};

class CompoundStmt : public Stmt {
public:
  CompoundStmt(const vector<Stmt *> &items) : mItems(items) {}
  bool IsCompound() const { return true; }
  void Print(string &out, int indent) const {
    out += Spaces(indent) + "{\n";
    PrintItems(out, indent + 2);
    out += Spaces(indent) + "}\n";
  }
  void PrintItems(string &out, int indent) const {
    for (size_t i = 0; i < mItems.size(); i++) mItems[i]->Print(out, indent);
  }
  void Exec(Runtime &rt) {
    Env *saved = rt.Current();
    Env *local = new Env(saved);
    rt.SetCurrent(local);
    try {
      for (size_t i = 0; i < mItems.size(); i++) mItems[i]->Exec(rt);
    } catch (...) {
      rt.SetCurrent(saved);
      delete local;
      throw;
    }
    rt.SetCurrent(saved);
    delete local;
  }
private:
  vector<Stmt *> mItems;
};

class IfStmt : public Stmt {
public:
  IfStmt(Expr *c, Stmt *t, Stmt *e) : mCond(c), mThen(t), mElse(e) {}
  void Print(string &out, int indent) const {
    PrintControlled(out, indent, "if ( " + mCond->Text() + " )", mThen);
    if (mElse) PrintControlled(out, indent, "else", mElse);
  }
  void Exec(Runtime &rt) {
    if (mCond->Eval(rt).Truth()) mThen->Exec(rt);
    else if (mElse) mElse->Exec(rt);
  }
private:
  Expr *mCond;
  Stmt *mThen;
  Stmt *mElse;
};

class WhileStmt : public Stmt {
public:
  WhileStmt(Expr *c, Stmt *b) : mCond(c), mBody(b) {}
  void Print(string &out, int indent) const { PrintControlled(out, indent, "while ( " + mCond->Text() + " )", mBody); }
  void Exec(Runtime &rt) {
    while (mCond->Eval(rt).Truth()) mBody->Exec(rt);
  }
private:
  Expr *mCond;
  Stmt *mBody;
};

class DoWhileStmt : public Stmt {
public:
  DoWhileStmt(Stmt *b, Expr *c) : mBody(b), mCond(c) {}
  void Print(string &out, int indent) const {
    string tail = "while ( " + mCond->Text() + " ) ;\n";
    if (mBody->IsCompound()) {
      out += Spaces(indent) + "do {\n";
      mBody->PrintItems(out, indent + 2);
      out += Spaces(indent) + "} " + tail;
    } else {
      out += Spaces(indent) + "do\n";
      mBody->Print(out, indent + 2);
      out += Spaces(indent) + tail;
    }
  }
  void Exec(Runtime &rt) {
    do {
      mBody->Exec(rt);
    } while (mCond->Eval(rt).Truth());
  }
private:
  Stmt *mBody;
  Expr *mCond;
};

// ============================================================ functions

class ParamDecl {
public:
  ParamDecl() : mIsRef(false), mSize(-1) {}
  string Text() const {
    string s = mType + (mIsRef ? " & " : " ") + mName;
    if (mSize >= 0) s += "[ " + mSizeText + " ]";
    return s;
  }
  string mType;
  bool mIsRef;
  string mName;
  string mSizeText;
  int mSize;
};

class FuncDef {
public:
  FuncDef() : mVoidParam(false), mBody(NULL) {}

  void Print(string &out) const {
    string head = mRetType + " " + mName + "(";
    if (!mParams.empty()) {
      head += " ";
      for (size_t i = 0; i < mParams.size(); i++) {
        if (i) head += ", ";
        head += mParams[i].Text();
      }
      head += " ";
    } else if (mVoidParam) {
      head += " void ";
    }
    head += ")";
    Stmt::PrintControlled(out, 0, head, mBody);
  }

  string mRetType;
  string mName;
  vector<ParamDecl> mParams;
  bool mVoidParam;
  Stmt *mBody;
};

bool Runtime::DefineFunction(FuncDef *f) {
  bool existed = mFuncs.count(f->mName) > 0;
  mFuncs[f->mName] = f;
  return existed;
}

void Runtime::PrintFunction(const string &name) {
  map<string, FuncDef *>::iterator it = mFuncs.find(name);
  if (it != mFuncs.end()) it->second->Print(mOut);
}

Value Runtime::CallFunction(const string &name, const vector<Expr *> &args) {
  if (name == "Done") throw DoneSignal();
  if (name == "ListAllVariables") {
    const map<string, Variable *> &vars = mGlobal->Vars();
    for (map<string, Variable *>::const_iterator it = vars.begin(); it != vars.end(); ++it)
      mOut += it->first + "\n";
    return Value();
  }
  if (name == "ListAllFunctions") {
    for (map<string, FuncDef *>::iterator it = mFuncs.begin(); it != mFuncs.end(); ++it)
      mOut += it->first + "()\n";
    return Value();
  }
  if (name == "ListVariable") {
    string var = args.empty() ? "" : args[0]->Eval(*this).ToString();
    if (mDeclText.count(var)) mOut += mDeclText[var] + "\n";
    return Value();
  }
  if (name == "ListFunction") {
    string fn = args.empty() ? "" : args[0]->Eval(*this).ToString();
    PrintFunction(fn);
    return Value();
  }

  map<string, FuncDef *>::iterator it = mFuncs.find(name);
  if (it == mFuncs.end()) throw ExecError("undefined function " + name);
  FuncDef *f = it->second;

  // bind the parameters in the caller's environment
  Env *frame = new Env(mGlobal);
  for (size_t i = 0; i < f->mParams.size() && i < args.size(); i++) {
    const ParamDecl &p = f->mParams[i];
    VType t = Value::TypeOf(p.mType);
    VarExpr *ve = dynamic_cast<VarExpr *>(args[i]);
    Variable *bound = NULL;
    if (ve != NULL && (p.mIsRef || p.mSize >= 0)) {
      Variable *src = ve->GetVariable(*this);
      if (ve->Index() != NULL) bound = new Variable(t, false, 1, ve->Ref(*this));
      else bound = new Variable(t, src->mIsArray, src->mSize, src->mCells);
    } else {
      bound = new Variable(t, -1);
      bound->mCells[0] = args[i]->Eval(*this).ConvertTo(t);
    }
    frame->Define(p.mName, bound);
  }

  Env *saved = mCurrent;
  mCurrent = frame;
  Value result;
  try {
    f->mBody->Exec(*this);
  } catch (ReturnSignal &r) {
    result = r.mValue;
  } catch (...) {
    mCurrent = saved;
    delete frame;
    throw;
  }
  mCurrent = saved;
  delete frame;
  VType rt = Value::TypeOf(f->mRetType);
  if (rt != VT_VOID) result = result.ConvertTo(rt);
  else result = Value();
  return result;
}

// ============================================================ top-level inputs

class TopItem {
public:
  virtual ~TopItem() {}
  virtual void Apply(Runtime &rt) = 0;
};

class VarDefinition : public TopItem {
public:
  VarDefinition(const string &type, const vector<Declarator> &decls) : mType(type), mDecls(decls) {}
  void Apply(Runtime &rt) {
    for (size_t i = 0; i < mDecls.size(); i++) {
      const Declarator &d = mDecls[i];
      bool existed = rt.DefineGlobal(d.mName, mType, d.mSize, mType + " " + d.Text() + " ;");
      rt.Out() += string(existed ? "New definition of " : "Definition of ") + d.mName + " entered ...\n";
    }
  }
private:
  string mType;
  vector<Declarator> mDecls;
};

class FuncDefinition : public TopItem {
public:
  FuncDefinition(FuncDef *f) : mFunc(f) {}
  void Apply(Runtime &rt) {
    bool existed = rt.DefineFunction(mFunc);
    rt.Out() += string(existed ? "New definition of " : "Definition of ") + mFunc->mName + "() entered ...\n";
  }
private:
  FuncDef *mFunc;
};

class StatementItem : public TopItem {
public:
  StatementItem(Stmt *s) : mStmt(s) {}
  void Apply(Runtime &rt) {
    rt.SetCurrent(rt.Global());
    try {
      if (PROJECT >= 3) {
        mStmt->Exec(rt);
      } else {
        // Project 2 only runs the system-supported functions
        ExprStmt *es = dynamic_cast<ExprStmt *>(mStmt);
        CallExpr *ce = es ? dynamic_cast<CallExpr *>(es->GetExpr()) : NULL;
        if (ce && ce->IsBuiltinCall()) ce->Eval(rt);
      }
    } catch (ExecError &) {
    } catch (ReturnSignal &) {
    }
    rt.SetCurrent(rt.Global());
    rt.Out() += "Statement executed ...\n";
  }
private:
  Stmt *mStmt;
};

// ============================================================ parser (Projects 2-4)

class CParser {
public:
  CParser(CScanner &sc, Runtime &rt) : mSc(sc), mRt(rt), mPendingActive(false) {}

  TopItem *ParseUserInput() {
    mPendingActive = false;
    mScopes.clear();
    mCurFunc = "";
    const Token &t = mSc.Peek();
    if (t.mKind == TK_EOF) throw EofSignal();
    if (t.IsTypeSpecifier() || t.Is("void")) return ParseDefinition();
    return new StatementItem(ParseStatement());
  }

private:
  // ---------------------------------------------------------- token helpers

  void FirePending() {
    if (!mPendingActive) return;
    mPendingActive = false;
    bool ok;
    if (mPendingIsFunc) ok = mRt.HasFunction(mPendingName) || mPendingName == mCurFunc;
    else ok = IsKnownVar(mPendingName);
    if (!ok) throw SemanticError(mPendingName, mPendingLine);
  }

  bool IsKnownVar(const string &name) const {
    if (name == "cin" || name == "cout") return true;
    for (size_t i = 0; i < mScopes.size(); i++)
      if (mScopes[i].count(name)) return true;
    return mRt.HasGlobalVar(name);
  }

  void SetPending(const Token &id, bool isFunc) {
    mPendingActive = true;
    mPendingName = id.mText;
    mPendingLine = id.mLine;
    mPendingIsFunc = isFunc;
    FirePending();
  }

  bool IsKnownFunc(const string &name) const { return mRt.HasFunction(name) || name == mCurFunc; }

  // an identifier is checked as soon as it is read (before looking at the next token)
  Token ConsumeIdent() {
    Token t = Consume();
    if (!IsKnownVar(t.mText) && !IsKnownFunc(t.mText)) throw SemanticError(t.mText, t.mLine);
    return t;
  }

  Token Consume() {
    mSc.Peek();
    FirePending();
    return mSc.Next();
  }

  void Unexpected() {
    const Token &t = mSc.Peek();
    if (t.mKind == TK_EOF) throw EofSignal();
    throw SyntaxError(t);
  }

  Token Expect(const char *op) {
    if (!mSc.Peek().Is(op)) Unexpected();
    return Consume();
  }

  Token ExpectId() {
    if (mSc.Peek().mKind != TK_ID) Unexpected();
    return Consume();
  }

  bool PeekIs(const char *op) { return mSc.Peek().Is(op); }

  static bool IsAssignOp(const Token &t) {
    return t.Is("=") || t.Is("+=") || t.Is("-=") || t.Is("*=") || t.Is("/=") || t.Is("%=");
  }

  static bool IsSign(const Token &t) { return t.Is("+") || t.Is("-") || t.Is("!"); }

  static int BinPrec(const Token &t) {
    if (t.mKind != TK_OP) return 0;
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
    return 0;
  }

  // ---------------------------------------------------------- definitions

  TopItem *ParseDefinition() {
    Token type = Consume();
    Token id = ExpectId();
    if (type.Is("void") || PeekIs("(")) return new FuncDefinition(ParseFunctionRest(type.mText, id.mText));
    return new VarDefinition(type.mText, ParseRestOfDeclarators(id));
  }

  Declarator ParseDeclarator(const Token &id) {
    Declarator d;
    d.mName = id.mText;
    if (PeekIs("[")) {
      Consume();
      if (!mSc.Peek().IsConstant()) Unexpected();
      Token c = Consume();
      d.mSizeText = c.mText;
      d.mSize = atoi(c.mText.c_str());
      Expect("]");
    }
    return d;
  }

  vector<Declarator> ParseRestOfDeclarators(const Token &firstId) {
    vector<Declarator> decls;
    decls.push_back(ParseDeclarator(firstId));
    while (PeekIs(",")) {
      Consume();
      Token id = ExpectId();
      decls.push_back(ParseDeclarator(id));
    }
    Expect(";");
    return decls;
  }

  FuncDef *ParseFunctionRest(const string &retType, const string &name) {
    FuncDef *f = new FuncDef();
    f->mRetType = retType;
    f->mName = name;
    Expect("(");
    if (PeekIs("void")) {
      Consume();
      f->mVoidParam = true;
    } else if (mSc.Peek().IsTypeSpecifier()) {
      while (true) {
        ParamDecl p;
        p.mType = Consume().mText;
        if (PeekIs("&")) {
          Consume();
          p.mIsRef = true;
        }
        p.mName = ExpectId().mText;
        if (PeekIs("[")) {
          Consume();
          if (!mSc.Peek().IsConstant()) Unexpected();
          Token c = Consume();
          p.mSizeText = c.mText;
          p.mSize = atoi(c.mText.c_str());
          Expect("]");
        }
        f->mParams.push_back(p);
        if (!PeekIs(",")) break;
        Consume();
        if (!mSc.Peek().IsTypeSpecifier()) Unexpected();
      }
    }
    Expect(")");
    mCurFunc = name;
    set<string> params;
    for (size_t i = 0; i < f->mParams.size(); i++) params.insert(f->mParams[i].mName);
    mScopes.push_back(params);
    f->mBody = ParseCompound();
    mScopes.pop_back();
    return f;
  }

  // ---------------------------------------------------------- statements

  CompoundStmt *ParseCompound() {
    Expect("{");
    mScopes.push_back(set<string>());
    vector<Stmt *> items;
    while (!PeekIs("}")) {
      if (mSc.Peek().IsTypeSpecifier()) {
        Token type = Consume();
        Token id = ExpectId();
        vector<Declarator> decls = ParseRestOfDeclarators(id);
        for (size_t i = 0; i < decls.size(); i++) mScopes.back().insert(decls[i].mName);
        items.push_back(new DeclStmt(type.mText, decls));
      } else {
        items.push_back(ParseStatement());
      }
    }
    Consume();
    mScopes.pop_back();
    return new CompoundStmt(items);
  }

  Stmt *ParseStatement() {
    const Token &t = mSc.Peek();
    if (t.Is(";")) {
      Consume();
      return new NullStmt();
    }
    if (t.Is("return")) {
      Consume();
      Expr *e = NULL;
      if (!PeekIs(";")) e = ParseExpression();
      Expect(";");
      return new ReturnStmt(e);
    }
    if (t.Is("{")) return ParseCompound();
    if (t.Is("if")) {
      Consume();
      Expect("(");
      Expr *c = ParseExpression();
      Expect(")");
      Stmt *th = ParseStatement();
      Stmt *el = NULL;
      if (PeekIs("else")) {
        Consume();
        el = ParseStatement();
      }
      return new IfStmt(c, th, el);
    }
    if (t.Is("while")) {
      Consume();
      Expect("(");
      Expr *c = ParseExpression();
      Expect(")");
      return new WhileStmt(c, ParseStatement());
    }
    if (t.Is("do")) {
      Consume();
      Stmt *body = ParseStatement();
      Expect("while");
      Expect("(");
      Expr *c = ParseExpression();
      Expect(")");
      Expect(";");
      return new DoWhileStmt(body, c);
    }
    Expr *e = ParseExpression();
    Expect(";");
    return new ExprStmt(e);
  }

  // ---------------------------------------------------------- expressions

  Expr *ParseExpression() {
    vector<Expr *> items;
    items.push_back(ParseBasicExpression());
    while (PeekIs(",")) {
      Consume();
      items.push_back(ParseBasicExpression());
    }
    return items.size() == 1 ? items[0] : new CommaExpr(items);
  }

  vector<Expr *> ParseCallArgs() {
    vector<Expr *> args;
    Expect("(");
    if (!PeekIs(")")) {
      args.push_back(ParseBasicExpression());
      while (PeekIs(",")) {
        Consume();
        args.push_back(ParseBasicExpression());
      }
    }
    Expect(")");
    return args;
  }

  Expr *ParseOptionalIndex() {
    if (!PeekIs("[")) return NULL;
    Consume();
    Expr *e = ParseExpression();
    Expect("]");
    return e;
  }

  Expr *ParseBasicExpression() {
    Token t = mSc.Peek();
    if (t.mKind == TK_ID) {
      ConsumeIdent();
      if (PeekIs("(")) {
        SetPending(t, true);
        vector<Expr *> args = ParseCallArgs();
        return ParseRomce(new CallExpr(t.mText, args));
      }
      SetPending(t, false);
      VarExpr *target = new VarExpr(t.mText, ParseOptionalIndex());
      const Token &p = mSc.Peek();
      if (IsAssignOp(p)) {
        string op = Consume().mText;
        return new AssignExpr(op, target, ParseBasicExpression());
      }
      if (p.Is("++") || p.Is("--")) {
        string op = Consume().mText;
        return ParseRomce(new IncDecExpr(op, target, false));
      }
      return ParseRomce(target);
    }
    if (t.Is("++") || t.Is("--")) {
      Consume();
      if (mSc.Peek().mKind != TK_ID) Unexpected();
      Token id = ConsumeIdent();
      SetPending(id, false);
      VarExpr *target = new VarExpr(id.mText, ParseOptionalIndex());
      return ParseRomce(new IncDecExpr(t.mText, target, true));
    }
    if (IsSign(t)) return ParseRomce(ParseSigned());
    if (t.IsConstant()) {
      Consume();
      return ParseRomce(new ConstExpr(t));
    }
    if (t.Is("(")) {
      Consume();
      Expr *e = ParseExpression();
      Expect(")");
      return ParseRomce(new ParenExpr(e));
    }
    Unexpected();
    return NULL;
  }

  // sign { sign } signed_unary_exp
  Expr *ParseSigned() {
    vector<string> signs;
    while (IsSign(mSc.Peek())) signs.push_back(Consume().mText);
    Expr *e = ParseSignedUnary();
    for (int i = (int) signs.size() - 1; i >= 0; i--) e = new UnaryExpr(signs[i], e);
    return e;
  }

  Expr *ParseSignedUnary() {
    Token t = mSc.Peek();
    if (t.mKind == TK_ID) {
      ConsumeIdent();
      if (PeekIs("(")) {
        SetPending(t, true);
        return new CallExpr(t.mText, ParseCallArgs());
      }
      SetPending(t, false);
      return new VarExpr(t.mText, ParseOptionalIndex());
    }
    if (t.IsConstant()) {
      Consume();
      return new ConstExpr(t);
    }
    if (t.Is("(")) {
      Consume();
      Expr *e = ParseExpression();
      Expect(")");
      return new ParenExpr(e);
    }
    Unexpected();
    return NULL;
  }

  Expr *ParseUnary() {
    Token t = mSc.Peek();
    if (IsSign(t)) return ParseSigned();
    if (t.Is("++") || t.Is("--")) {
      Consume();
      if (mSc.Peek().mKind != TK_ID) Unexpected();
      Token id = ConsumeIdent();
      SetPending(id, false);
      VarExpr *target = new VarExpr(id.mText, ParseOptionalIndex());
      return new IncDecExpr(t.mText, target, true);
    }
    if (t.mKind == TK_ID) {
      ConsumeIdent();
      if (PeekIs("(")) {
        SetPending(t, true);
        return new CallExpr(t.mText, ParseCallArgs());
      }
      SetPending(t, false);
      VarExpr *target = new VarExpr(t.mText, ParseOptionalIndex());
      if (PeekIs("++") || PeekIs("--")) return new IncDecExpr(Consume().mText, target, false);
      return target;
    }
    return ParseSignedUnary();
  }

  // romce_and_romloe : binary operator tail, then an optional conditional part
  Expr *ParseRomce(Expr *left) {
    left = ParseBinaryRest(left, 1);
    if (PeekIs("?")) {
      Consume();
      Expr *a = ParseBasicExpression();
      Expect(":");
      Expr *b = ParseBasicExpression();
      return new CondExpr(left, a, b);
    }
    return left;
  }

  Expr *ParseBinaryRest(Expr *left, int minPrec) {
    while (true) {
      int prec = BinPrec(mSc.Peek());
      if (prec == 0 || prec < minPrec) return left;
      string op = Consume().mText;
      Expr *right = ParseUnary();
      while (BinPrec(mSc.Peek()) > prec) right = ParseBinaryRest(right, prec + 1);
      left = new BinaryExpr(op, left, right);
    }
  }

  CScanner &mSc;
  Runtime &mRt;
  vector<set<string> > mScopes;
  string mCurFunc;
  bool mPendingActive;
  string mPendingName;
  int mPendingLine;
  bool mPendingIsFunc;
};

// ============================================================ OurC interpreter (Projects 2-4)

class CInterpreter {
public:
  CInterpreter(InputSource &in, string &out) : mSc(in), mOut(out), mRt(out), mParser(mSc, mRt) {}

  void Run() {
    mSc.SkipFirstLine();
    mOut += "Our-C running ...\n";
    while (true) {
      mOut += "> ";
      mSc.StartInput();
      try {
        TopItem *item = mParser.ParseUserInput();
        mSc.FinishInput();
        item->Apply(mRt);
      } catch (DoneSignal &) {
        mOut += "Our-C exited ...";
        return;
      } catch (EofSignal &) {
        return;
      } catch (InterpError &e) {
        char buf[32];
        sprintf(buf, "Line %d : ", mSc.RelLine(e.Line()));
        mOut += buf + e.CMessage() + "\n";
        mSc.DiscardLine();
      }
    }
  }

private:
  CScanner mSc;
  string &mOut;
  Runtime mRt;
  CParser mParser;
};

int main() {
  InputSource in;
  in.LoadAll();
  string out;
  if (PROJECT == 1) {
    CalcInterpreter calc(in, out);
    calc.Run();
  } else {
    CInterpreter interp(in, out);
    interp.Run();
  }
  fwrite(out.data(), 1, out.size(), stdout);
  return 0;
}
