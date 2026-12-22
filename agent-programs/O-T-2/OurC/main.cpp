#ifndef PROJECT
#define PROJECT 4
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ===================== Shared input stream =====================

class InputStream {
public:
  string mData;
  size_t mPos;
  int mLine;
  InputStream() : mPos(0), mLine(1) {}
  void Load(istream &in) {
    stringstream ss;
    ss << in.rdbuf();
    mData = ss.str();
    string clean;
    for (size_t i = 0; i < mData.size(); i++)
      if (mData[i] != '\r') clean += mData[i];
    mData = clean;
  }
  bool AtEnd() const { return mPos >= mData.size(); }
  int Peek(size_t off = 0) const { return mPos + off >= mData.size() ? -1 : (unsigned char)mData[mPos + off]; }
  int Get() {
    if (AtEnd()) return -1;
    char c = mData[mPos++];
    if (c == '\n') mLine++;
    return (unsigned char)c;
  }
  void SkipLine() {
    while (!AtEnd()) {
      if (Get() == '\n') break;
    }
  }
};

#if PROJECT == 1

// ===================== Project 1 : calculator =====================

enum CalcTokenType { CT_IDENT, CT_NUM, CT_OP, CT_EOF };

class CalcToken {
public:
  CalcTokenType mType;
  string mText;
  CalcToken() : mType(CT_EOF) {}
  CalcToken(CalcTokenType t, const string &s) : mType(t), mText(s) {}
  bool Is(const string &s) const { return mType == CT_OP && mText == s; }
};

class CalcError {
public:
  string mMessage;
  explicit CalcError(const string &m) : mMessage(m) {}
};

class CalcLexer {
public:
  InputStream &mIn;
  bool mHasPeek;
  CalcToken mPeeked;
  explicit CalcLexer(InputStream &in) : mIn(in), mHasPeek(false) {}

  void SkipWhite() {
    while (!mIn.AtEnd()) {
      int c = mIn.Peek();
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        mIn.Get();
      } else if (c == '/' && mIn.Peek(1) == '/') {
        while (!mIn.AtEnd() && mIn.Peek() != '\n') mIn.Get();
      } else {
        break;
      }
    }
  }

  CalcToken Read() {
    SkipWhite();
    if (mIn.AtEnd()) return CalcToken(CT_EOF, "");
    int c = mIn.Peek();
    if (isalpha(c)) {
      string s;
      while (isalnum(mIn.Peek()) || mIn.Peek() == '_') s += (char)mIn.Get();
      return CalcToken(CT_IDENT, s);
    }
    if (isdigit(c) || (c == '.' && isdigit(mIn.Peek(1)))) {
      string s;
      bool dot = false;
      while (isdigit(mIn.Peek()) || (mIn.Peek() == '.' && !dot)) {
        if (mIn.Peek() == '.') dot = true;
        s += (char)mIn.Get();
      }
      return CalcToken(CT_NUM, s);
    }
    if (c == ':' && mIn.Peek(1) == '=') {
      mIn.Get();
      mIn.Get();
      return CalcToken(CT_OP, ":=");
    }
    if (c == '<' && (mIn.Peek(1) == '>' || mIn.Peek(1) == '=')) {
      string s = "<";
      mIn.Get();
      s += (char)mIn.Get();
      return CalcToken(CT_OP, s);
    }
    if (c == '>' && mIn.Peek(1) == '=') {
      mIn.Get();
      mIn.Get();
      return CalcToken(CT_OP, ">=");
    }
    if (strchr("+-*/()=<>;", c) != NULL) {
      mIn.Get();
      return CalcToken(CT_OP, string(1, (char)c));
    }
    mIn.Get();
    throw CalcError("Unrecognized token with first char : '" + string(1, (char)c) + "'");
  }

  CalcToken &Peek() {
    if (!mHasPeek) {
      mPeeked = Read();
      mHasPeek = true;
    }
    return mPeeked;
  }
  CalcToken Next() {
    CalcToken t = Peek();
    mHasPeek = false;
    return t;
  }
  void Reset() { mHasPeek = false; }
};

class CalcValue {
public:
  bool mIsFloat;
  bool mIsBool;
  double mValue;
  CalcValue() : mIsFloat(false), mIsBool(false), mValue(0) {}
  CalcValue(double v, bool f) : mIsFloat(f), mIsBool(false), mValue(v) {}
  string ToString() const {
    char buf[512];
    if (mIsBool) return mValue != 0 ? "true" : "false";
    if (mIsFloat) {
      snprintf(buf, sizeof(buf), "%.3f", mValue);
    } else {
      snprintf(buf, sizeof(buf), "%lld", (long long)mValue);
    }
    return buf;
  }
};

class Calculator {
public:
  InputStream mIn;
  CalcLexer mLexer;
  map<string, CalcValue> mVars;
  bool mDivByZero;

  Calculator() : mLexer(mIn), mDivByZero(false) {}

  CalcError Unexpected(const CalcToken &t) {
    if (t.mType == CT_EOF) return CalcError("Unexpected token : 'EOF'");
    return CalcError("Unexpected token : '" + t.mText + "'");
  }

  CalcValue LookupIdent(const string &name) {
    map<string, CalcValue>::iterator it = mVars.find(name);
    if (it == mVars.end()) throw CalcError("Undefined identifier : '" + name + "'");
    return it->second;
  }

  static CalcValue NumValue(const string &text) {
    bool f = text.find('.') != string::npos;
    return CalcValue(atof(text.c_str()), f);
  }

  CalcValue Binary(const CalcValue &a, const string &op, const CalcValue &b) {
    bool f = a.mIsFloat || b.mIsFloat;
    if (op == "+") return CalcValue(a.mValue + b.mValue, f);
    if (op == "-") return CalcValue(a.mValue - b.mValue, f);
    if (op == "*") return CalcValue(a.mValue * b.mValue, f);
    if (b.mValue == 0) {
      mDivByZero = true;
      return CalcValue(0, f);
    }
    if (f) return CalcValue(a.mValue / b.mValue, true);
    return CalcValue((double)((long long)a.mValue / (long long)b.mValue), false);
  }

  CalcValue Compare(const CalcValue &a, const string &op, const CalcValue &b) {
    double x = a.mValue, y = b.mValue;
    bool eq = fabs(x - y) <= 0.0001;
    bool r;
    if (op == "=") r = eq;
    else if (op == "<>") r = !eq;
    else if (op == ">") r = x > y && !eq;
    else if (op == "<") r = x < y && !eq;
    else if (op == ">=") r = x > y || eq;
    else r = x < y || eq;
    CalcValue v(r ? 1 : 0, false);
    v.mIsBool = true;
    return v;
  }

  static bool IsBoolOp(const CalcToken &t) {
    return t.Is("=") || t.Is("<>") || t.Is(">") || t.Is("<") || t.Is(">=") || t.Is("<=");
  }

  CalcValue Factor() {
    CalcToken t = mLexer.Next();
    if (t.Is("+") || t.Is("-")) {
      CalcToken u = mLexer.Next();
      CalcValue v;
      if (u.mType == CT_NUM)
        v = NumValue(u.mText);
      else if (u.mType == CT_IDENT)
        v = LookupIdent(u.mText);
      else
        throw Unexpected(u);
      if (t.Is("-")) v.mValue = -v.mValue;
      return v;
    }
    if (t.mType == CT_NUM) return NumValue(t.mText);
    if (t.mType == CT_IDENT) return LookupIdent(t.mText);
    if (t.Is("(")) {
      CalcValue v = ArithExp();
      CalcToken r = mLexer.Next();
      if (!r.Is(")")) throw Unexpected(r);
      return v;
    }
    throw Unexpected(t);
  }

  CalcValue TermRest(CalcValue v) {
    while (mLexer.Peek().Is("*") || mLexer.Peek().Is("/")) {
      string op = mLexer.Next().mText;
      CalcValue r = Factor();
      v = Binary(v, op, r);
    }
    return v;
  }

  CalcValue ArithRest(CalcValue v) {
    while (mLexer.Peek().Is("+") || mLexer.Peek().Is("-")) {
      string op = mLexer.Next().mText;
      CalcValue r = TermRest(Factor());
      v = Binary(v, op, r);
    }
    return v;
  }

  CalcValue ArithExp() { return ArithRest(TermRest(Factor())); }

  CalcValue BoolRest(CalcValue v) {
    if (IsBoolOp(mLexer.Peek())) {
      string op = mLexer.Next().mText;
      CalcValue r = ArithExp();
      return Compare(v, op, r);
    }
    return v;
  }

  void ExpectSemicolon() {
    CalcToken t = mLexer.Next();
    if (!t.Is(";")) throw Unexpected(t);
  }

  // returns false on quit
  bool Command(string &out) {
    mDivByZero = false;
    CalcToken &first = mLexer.Peek();
    CalcValue result;
    if (first.mType == CT_IDENT) {
      CalcToken id = mLexer.Next();
      if (id.mText == "quit") return false;
      if (mLexer.Peek().Is(":=")) {
        mLexer.Next();
        CalcValue v = ArithExp();
        ExpectSemicolon();
        if (mDivByZero) throw CalcError("Error");
        mVars[id.mText] = v;
        result = v;
      } else {
        CalcToken &nx = mLexer.Peek();
        if (!(nx.Is("+") || nx.Is("-") || nx.Is("*") || nx.Is("/") || nx.Is(";") || IsBoolOp(nx)))
          throw Unexpected(nx);
        CalcValue v = LookupIdent(id.mText);
        v = BoolRest(ArithRest(TermRest(v)));
        ExpectSemicolon();
        if (mDivByZero) throw CalcError("Error");
        result = v;
      }
    } else {
      if (first.mType == CT_EOF) return false;
      CalcValue v = BoolRest(ArithExp());
      ExpectSemicolon();
      if (mDivByZero) throw CalcError("Error");
      result = v;
    }
    out += "> " + result.ToString() + "\n";
    return true;
  }

  void Run() {
    mIn.Load(cin);
    mIn.SkipLine();
    string out = "Program starts...\n";
    while (true) {
      try {
        if (!Command(out)) break;
      } catch (CalcError &e) {
        out += "> " + e.mMessage + "\n";
        mLexer.Reset();
        mIn.SkipLine();
      }
    }
    out += "> Program exits...";
    fputs(out.c_str(), stdout);
  }
};

int main() {
  Calculator calc;
  calc.Run();
  return 0;
}

#endif

#if PROJECT >= 2
// ===================== Projects 2-4 : Our-C =====================

class ErrorFormat {
public:
  static string Sep() { return PROJECT >= 3 ? " " : " : "; }
};

enum TokKind { TK_IDENT, TK_INT, TK_FLOAT, TK_CHAR, TK_STRING, TK_BOOL, TK_KEYWORD, TK_OP, TK_EOF };

class Token {
public:
  TokKind mKind;
  string mText;
  int mLine;
  size_t mEndPos;
  int mEndLine;
  Token() : mKind(TK_EOF), mLine(0), mEndPos(0), mEndLine(0) {}
  bool Is(const string &s) const { return (mKind == TK_OP || mKind == TK_KEYWORD) && mText == s; }
  bool IsConstant() const {
    return mKind == TK_INT || mKind == TK_FLOAT || mKind == TK_CHAR || mKind == TK_STRING || mKind == TK_BOOL;
  }
  bool IsTypeSpec() const {
    return mKind == TK_KEYWORD &&
           (mText == "int" || mText == "float" || mText == "char" || mText == "bool" || mText == "string");
  }
};

class ParseError {
public:
  string mMessage;
  size_t mEndPos;
  int mEndLine;
  ParseError(const string &m, size_t p, int l) : mMessage(m), mEndPos(p), mEndLine(l) {}
};

class DoneSignal {};

class RuntimeError {
public:
  string mMessage;
  explicit RuntimeError(const string &m) : mMessage(m) {}
};

class CLexer {
public:
  InputStream &mIn;
  int mUnitStartLine;
  bool mHasPeek;
  Token mPeeked;
  size_t mPrePeekPos;
  int mPrePeekLine;
  vector<Token> mRecorded;

  explicit CLexer(InputStream &in) : mIn(in), mUnitStartLine(1), mHasPeek(false), mPrePeekPos(0), mPrePeekLine(1) {}

  int RelLine() const { return mIn.mLine - mUnitStartLine + 1; }

  static bool IsKeyword(const string &s) {
    static const char *kw[] = {"int", "float", "char", "bool", "string", "void",
                               "if",  "else",  "while", "do",  "return", NULL};
    for (int i = 0; kw[i]; i++)
      if (s == kw[i]) return true;
    return false;
  }

  void SkipWhite() {
    while (!mIn.AtEnd()) {
      int c = mIn.Peek();
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        mIn.Get();
      } else if (c == '/' && mIn.Peek(1) == '/') {
        while (!mIn.AtEnd() && mIn.Peek() != '\n') mIn.Get();
      } else {
        break;
      }
    }
  }

  Token Finish(Token t) {
    t.mEndPos = mIn.mPos;
    t.mEndLine = mIn.mLine;
    return t;
  }

  Token Read() {
    SkipWhite();
    Token t;
    t.mLine = RelLine();
    if (mIn.AtEnd()) {
      t.mKind = TK_EOF;
      t.mText = "EOF";
      return Finish(t);
    }
    int c = mIn.Peek();
    if (isalpha(c) || c == '_') {
      string s;
      while (isalnum(mIn.Peek()) || mIn.Peek() == '_') s += (char)mIn.Get();
      t.mText = s;
      if (s == "true" || s == "false")
        t.mKind = TK_BOOL;
      else if (IsKeyword(s))
        t.mKind = TK_KEYWORD;
      else
        t.mKind = TK_IDENT;
      return Finish(t);
    }
    if (isdigit(c) || (c == '.' && isdigit(mIn.Peek(1)))) {
      string s;
      bool dot = false;
      while (isdigit(mIn.Peek()) || (mIn.Peek() == '.' && !dot)) {
        if (mIn.Peek() == '.') dot = true;
        s += (char)mIn.Get();
      }
      t.mText = s;
      t.mKind = dot ? TK_FLOAT : TK_INT;
      return Finish(t);
    }
    if (c == '\'' || c == '"') {
      int quote = c;
      string s(1, (char)mIn.Get());
      while (!mIn.AtEnd() && mIn.Peek() != quote && mIn.Peek() != '\n') {
        if (mIn.Peek() == '\\' && mIn.Peek(1) != '\n' && mIn.Peek(1) != -1) s += (char)mIn.Get();
        s += (char)mIn.Get();
      }
      if (mIn.Peek() == quote) {
        s += (char)mIn.Get();
      } else {
        char buf[200];
        sprintf(buf, "Line %d : unrecognized token with first char%s'%c'", t.mLine, ErrorFormat::Sep().c_str(), (char)quote);
        throw ParseError(buf, mIn.mPos, mIn.mLine);
      }
      t.mText = s;
      t.mKind = quote == '"' ? TK_STRING : TK_CHAR;
      return Finish(t);
    }
    static const char *ops2[] = {"&&", "||", "==", "!=", ">=", "<=", "<<", ">>", "++",
                                 "--", "+=", "-=", "*=", "/=", "%=", NULL};
    for (int i = 0; ops2[i]; i++) {
      if (c == ops2[i][0] && mIn.Peek(1) == ops2[i][1]) {
        mIn.Get();
        mIn.Get();
        t.mKind = TK_OP;
        t.mText = ops2[i];
        return Finish(t);
      }
    }
    if (strchr("()[]{}+-*/%^><&|=!;,?:", c) != NULL) {
      mIn.Get();
      t.mKind = TK_OP;
      t.mText = string(1, (char)c);
      return Finish(t);
    }
    mIn.Get();
    char buf[200];
    sprintf(buf, "Line %d : unrecognized token with first char%s'%c'", t.mLine, ErrorFormat::Sep().c_str(), (char)c);
    throw ParseError(buf, mIn.mPos, mIn.mLine);
  }

  Token &Peek() {
    if (!mHasPeek) {
      mPrePeekPos = mIn.mPos;
      mPrePeekLine = mIn.mLine;
      mPeeked = Read();
      mHasPeek = true;
    }
    return mPeeked;
  }

  Token Next() {
    Token t = Peek();
    mHasPeek = false;
    mRecorded.push_back(t);
    return t;
  }

  void BeginUnit() {
    mRecorded.clear();
  }

  // After a successful unit: discard the rest of the line if it is blank or a comment.
  void FinishUnit() {
    if (mHasPeek) {
      mIn.mPos = mPrePeekPos;
      mIn.mLine = mPrePeekLine;
    }
    mHasPeek = false;
    size_t p = mIn.mPos;
    const string &d = mIn.mData;
    while (p < d.size() && (d[p] == ' ' || d[p] == '\t' || d[p] == '\r')) p++;
    if (p >= d.size() || d[p] == '\n' || (d[p] == '/' && p + 1 < d.size() && d[p + 1] == '/')) {
      while (p < d.size() && d[p] != '\n') p++;
      if (p < d.size()) {
        p++;
        mIn.mLine++;
      }
      mIn.mPos = p;
    }
    mUnitStartLine = mIn.mLine;
  }

  void RecoverFromError(const ParseError &e) {
    mHasPeek = false;
    mIn.mPos = e.mEndPos;
    mIn.mLine = e.mEndLine;
    if (mIn.mPos > 0 && mIn.mData[mIn.mPos - 1] == '\n') {
      // error token ended at a newline already
    } else {
      mIn.SkipLine();
    }
    mUnitStartLine = mIn.mLine;
  }
};

// ---------- values ----------

enum VType { VT_INT, VT_FLOAT, VT_CHAR, VT_BOOL, VT_STRING, VT_VOID, VT_COUT, VT_CIN };

class Value {
public:
  VType mType;
  int mInt;
  double mFloat;
  string mStr;
  Value() : mType(VT_VOID), mInt(0), mFloat(0) {}
  static Value Int(int v) {
    Value x;
    x.mType = VT_INT;
    x.mInt = v;
    return x;
  }
  static Value Float(double v) {
    Value x;
    x.mType = VT_FLOAT;
    x.mFloat = v;
    return x;
  }
  static Value Char(char c) {
    Value x;
    x.mType = VT_CHAR;
    x.mInt = (unsigned char)c;
    return x;
  }
  static Value Bool(bool b) {
    Value x;
    x.mType = VT_BOOL;
    x.mInt = b ? 1 : 0;
    return x;
  }
  static Value Str(const string &s) {
    Value x;
    x.mType = VT_STRING;
    x.mStr = s;
    return x;
  }
  static Value Of(VType t) {
    Value x;
    x.mType = t;
    return x;
  }
  bool IsNumeric() const { return mType == VT_INT || mType == VT_FLOAT || mType == VT_CHAR; }
  double AsDouble() const { return mType == VT_FLOAT ? mFloat : (double)mInt; }
  int AsInt() const { return mType == VT_FLOAT ? (int)mFloat : mInt; }
  bool AsBool() const {
    if (mType == VT_FLOAT) return mFloat != 0;
    if (mType == VT_STRING) return !mStr.empty();
    return mInt != 0;
  }
  static string FormatFloat(double d) {
    char buf[512];
    snprintf(buf, sizeof(buf), "%.3f", d);
    return buf;
  }
  string ToOutput() const {
    char buf[64];
    switch (mType) {
      case VT_INT:
        sprintf(buf, "%d", mInt);
        return buf;
      case VT_FLOAT: return FormatFloat(mFloat);
      case VT_CHAR: return string(1, (char)mInt);
      case VT_BOOL: return mInt ? "true" : "false";
      case VT_STRING: return mStr;
      default: return "";
    }
  }
  // convert to declared type on assignment
  Value ConvertTo(VType t) const {
    if (t == mType) return *this;
    switch (t) {
      case VT_INT: return Int(AsInt());
      case VT_FLOAT: return Float(AsDouble());
      case VT_CHAR: return mType == VT_STRING ? Char(mStr.empty() ? 0 : mStr[0]) : Char((char)AsInt());
      case VT_BOOL: return Bool(AsBool());
      case VT_STRING: return Str(ToOutput());
      default: return *this;
    }
  }
};

class TypeNames {
public:
  static string Name(VType t) {
    switch (t) {
      case VT_INT: return "int";
      case VT_FLOAT: return "float";
      case VT_CHAR: return "char";
      case VT_BOOL: return "bool";
      case VT_STRING: return "string";
      default: return "void";
    }
  }
  static VType FromName(const string &s) {
    if (s == "int") return VT_INT;
    if (s == "float") return VT_FLOAT;
    if (s == "char") return VT_CHAR;
    if (s == "bool") return VT_BOOL;
    if (s == "string") return VT_STRING;
    return VT_VOID;
  }
  static string Unescape(const string &raw) {
    string s;
    for (size_t i = 1; i + 1 < raw.size(); i++) {
      if (raw[i] == '\\' && i + 2 < raw.size()) {
        char n = raw[++i];
        if (n == 'n')
          s += '\n';
        else if (n == 't')
          s += '\t';
        else if (n == '0')
          s += '\0';
        else
          s += n;
      } else {
        s += raw[i];
      }
    }
    return s;
  }
};

class Variable {
public:
  string mName;
  VType mType;
  bool mIsArray;
  int mSize;
  Value *mData;
  Variable(const string &n, VType t, bool arr, int size) : mName(n), mType(t), mIsArray(arr), mSize(size) {
    int cnt = arr ? (size > 0 ? size : 1) : 1;
    mData = new Value[cnt];
    for (int i = 0; i < cnt; i++) mData[i] = Value::Of(t).ConvertTo(t), mData[i].mType = t;
  }
  Variable(const string &n, VType t, bool arr, int size, Value *alias)
      : mName(n), mType(t), mIsArray(arr), mSize(size), mData(alias) {}
};

class Executor;

// ---------- pretty printing helper ----------

class TokenPrinter {
public:
  static bool IsWordLike(const Token &t) { return t.mKind != TK_OP; }
  static string Join(const vector<Token> &toks, size_t b, size_t e) {
    string s;
    for (size_t i = b; i < e; i++) {
      if (i > b) {
        const Token &prev = toks[i - 1];
        const Token &cur = toks[i];
        bool space = true;
        if (prev.mKind == TK_IDENT && (cur.Is("(") || cur.Is("["))) space = false;
        if ((cur.Is("++") || cur.Is("--")) && (prev.mKind == TK_IDENT || prev.Is("]"))) space = false;
        if ((prev.Is("++") || prev.Is("--")) && cur.mKind == TK_IDENT) space = false;
        if (cur.Is(",")) space = false;
        if (space) s += ' ';
      }
      s += toks[i].mText;
    }
    return s;
  }
};

// ---------- AST: expressions ----------

class Expr {
public:
  virtual ~Expr() {}
  virtual Value Eval(Executor &ex) = 0;
  virtual Value *LValue(Executor &ex) {
    (void)ex;
    return NULL;
  }
  virtual Variable *ArrayVar(Executor &ex) {
    (void)ex;
    return NULL;
  }
};

class Executor {
public:
  map<string, Variable *> mGlobals;
  vector<map<string, Variable *> > mScopes;
  string &mOut;
  InputStream &mIn;
  Value mReturnValue;
  class FunctionDef *mDummy;
  map<string, class FunctionDef *> *mFunctions;

  Executor(string &out, InputStream &in) : mOut(out), mIn(in), mDummy(NULL), mFunctions(NULL) {}

  Variable *Lookup(const string &name) {
    for (int i = (int)mScopes.size() - 1; i >= 0; i--) {
      map<string, Variable *>::iterator it = mScopes[i].find(name);
      if (it != mScopes[i].end()) return it->second;
    }
    map<string, Variable *>::iterator g = mGlobals.find(name);
    if (g != mGlobals.end()) return g->second;
    return NULL;
  }

  void Declare(Variable *v) {
    if (mScopes.empty())
      mGlobals[v->mName] = v;
    else
      mScopes.back()[v->mName] = v;
  }

  Value CallFunction(const string &name, vector<Expr *> &args);

  Value ReadCin(VType t) {
    // read a whitespace-separated item from the remaining input
    while (!mIn.AtEnd() && isspace(mIn.Peek())) mIn.Get();
    string s;
    while (!mIn.AtEnd() && !isspace(mIn.Peek())) s += (char)mIn.Get();
    switch (t) {
      case VT_INT: return Value::Int(atoi(s.c_str()));
      case VT_FLOAT: return Value::Float(atof(s.c_str()));
      case VT_CHAR: return Value::Char(s.empty() ? 0 : s[0]);
      case VT_BOOL: return Value::Bool(s == "true");
      default: return Value::Str(s);
    }
  }
};

class ConstExpr : public Expr {
public:
  Value mValue;
  explicit ConstExpr(const Value &v) : mValue(v) {}
  Value Eval(Executor &ex) {
    (void)ex;
    return mValue;
  }
};

class IdentExpr : public Expr {
public:
  string mName;
  explicit IdentExpr(const string &n) : mName(n) {}
  Value Eval(Executor &ex) {
    if (mName == "cout") return Value::Of(VT_COUT);
    if (mName == "cin") return Value::Of(VT_CIN);
    Variable *v = ex.Lookup(mName);
    if (v == NULL) throw RuntimeError("undefined identifier : '" + mName + "'");
    return v->mData[0];
  }
  Value *LValue(Executor &ex) {
    Variable *v = ex.Lookup(mName);
    if (v == NULL) return NULL;
    return &v->mData[0];
  }
  Variable *ArrayVar(Executor &ex) { return ex.Lookup(mName); }
};

class IndexExpr : public Expr {
public:
  string mName;
  Expr *mIndex;
  IndexExpr(const string &n, Expr *i) : mName(n), mIndex(i) {}
  Value *LValue(Executor &ex) {
    Variable *v = ex.Lookup(mName);
    int i = mIndex->Eval(ex).AsInt();
    if (v == NULL) return NULL;
    if (i < 0 || i >= v->mSize) {
      static Value dummy;
      dummy = Value::Of(v->mType);
      return &dummy;
    }
    return &v->mData[i];
  }
  Value Eval(Executor &ex) { return *LValue(ex); }
};

class CallExpr : public Expr {
public:
  string mName;
  vector<Expr *> mArgs;
  CallExpr(const string &n, const vector<Expr *> &a) : mName(n), mArgs(a) {}
  Value Eval(Executor &ex) { return ex.CallFunction(mName, mArgs); }
};

class UnaryExpr : public Expr {
public:
  string mOp;
  Expr *mOperand;
  UnaryExpr(const string &op, Expr *e) : mOp(op), mOperand(e) {}
  Value Eval(Executor &ex) {
    Value v = mOperand->Eval(ex);
    if (mOp == "!") return Value::Bool(!v.AsBool());
    if (mOp == "-") {
      if (v.mType == VT_FLOAT) return Value::Float(-v.mFloat);
      return Value::Int(-v.mInt);
    }
    if (v.mType == VT_CHAR) return Value::Int(v.mInt);
    return v;
  }
};

class IncDecExpr : public Expr {
public:
  bool mPrefix;
  bool mInc;
  Expr *mTarget;
  IncDecExpr(bool prefix, bool inc, Expr *t) : mPrefix(prefix), mInc(inc), mTarget(t) {}
  Value Eval(Executor &ex) {
    Value *p = mTarget->LValue(ex);
    Value old = *p;
    if (p->mType == VT_FLOAT)
      p->mFloat += mInc ? 1 : -1;
    else
      p->mInt += mInc ? 1 : -1;
    return mPrefix ? *p : old;
  }
};

class BinaryExpr : public Expr {
public:
  string mOp;
  Expr *mLeft;
  Expr *mRight;
  BinaryExpr(const string &op, Expr *l, Expr *r) : mOp(op), mLeft(l), mRight(r) {}

  static Value Arith(const string &op, const Value &a, const Value &b) {
    if (op == "+" && (a.mType == VT_STRING || b.mType == VT_STRING)) return Value::Str(a.ToOutput() + b.ToOutput());
    if (op == "%") {
      if (b.AsInt() == 0) throw RuntimeError("division by zero");
      return Value::Int(a.AsInt() % b.AsInt());
    }
    if (a.mType == VT_FLOAT || b.mType == VT_FLOAT) {
      double x = a.AsDouble(), y = b.AsDouble();
      if (op == "+") return Value::Float(x + y);
      if (op == "-") return Value::Float(x - y);
      if (op == "*") return Value::Float(x * y);
      if (y == 0) throw RuntimeError("division by zero");
      return Value::Float(x / y);
    }
    int x = a.AsInt(), y = b.AsInt();
    if (op == "+") return Value::Int(x + y);
    if (op == "-") return Value::Int(x - y);
    if (op == "*") return Value::Int(x * y);
    if (y == 0) throw RuntimeError("division by zero");
    return Value::Int(x / y);
  }

  static Value Compare(const string &op, const Value &a, const Value &b) {
    if (a.mType == VT_STRING || b.mType == VT_STRING) {
      string x = a.ToOutput(), y = b.ToOutput();
      if (op == "==") return Value::Bool(x == y);
      if (op == "!=") return Value::Bool(x != y);
      if (op == "<") return Value::Bool(x < y);
      if (op == ">") return Value::Bool(x > y);
      if (op == "<=") return Value::Bool(x <= y);
      return Value::Bool(x >= y);
    }
    if (a.mType == VT_BOOL && b.mType == VT_BOOL) {
      if (op == "==") return Value::Bool(a.mInt == b.mInt);
      if (op == "!=") return Value::Bool(a.mInt != b.mInt);
    }
    double x = a.AsDouble(), y = b.AsDouble();
    if (op == "==") return Value::Bool(x == y);
    if (op == "!=") return Value::Bool(x != y);
    if (op == "<") return Value::Bool(x < y);
    if (op == ">") return Value::Bool(x > y);
    if (op == "<=") return Value::Bool(x <= y);
    return Value::Bool(x >= y);
  }

  Value Eval(Executor &ex) {
    if (mOp == "&&") {
      if (!mLeft->Eval(ex).AsBool()) return Value::Bool(false);
      return Value::Bool(mRight->Eval(ex).AsBool());
    }
    if (mOp == "||") {
      if (mLeft->Eval(ex).AsBool()) return Value::Bool(true);
      return Value::Bool(mRight->Eval(ex).AsBool());
    }
    Value a = mLeft->Eval(ex);
    if (a.mType == VT_COUT && mOp == "<<") {
      Value b = mRight->Eval(ex);
      ex.mOut += b.ToOutput();
      return a;
    }
    if (a.mType == VT_CIN && mOp == ">>") {
      Value *p = mRight->LValue(ex);
      if (p != NULL) *p = ex.ReadCin(p->mType);
      return a;
    }
    Value b = mRight->Eval(ex);
    if (mOp == "+" || mOp == "-" || mOp == "*" || mOp == "/" || mOp == "%") return Arith(mOp, a, b);
    if (mOp == "==" || mOp == "!=" || mOp == "<" || mOp == ">" || mOp == "<=" || mOp == ">=")
      return Compare(mOp, a, b);
    int x = a.AsInt(), y = b.AsInt();
    if (mOp == "<<") return Value::Int(x << y);
    if (mOp == ">>") return Value::Int(x >> y);
    if (mOp == "&") return Value::Int(x & y);
    if (mOp == "|") return Value::Int(x | y);
    return Value::Int(x ^ y);
  }
};

class AssignExpr : public Expr {
public:
  string mOp;
  Expr *mTarget;
  Expr *mValue;
  AssignExpr(const string &op, Expr *t, Expr *v) : mOp(op), mTarget(t), mValue(v) {}
  Value Eval(Executor &ex) {
    Value *p = mTarget->LValue(ex);
    VType t = p->mType;
    Value v = mValue->Eval(ex);
    p = mTarget->LValue(ex);
    if (mOp != "=") v = BinaryExpr::Arith(mOp.substr(0, 1), *p, v);
    *p = v.ConvertTo(t);
    return *p;
  }
};

class TernaryExpr : public Expr {
public:
  Expr *mCond, *mThen, *mElse;
  TernaryExpr(Expr *c, Expr *t, Expr *e) : mCond(c), mThen(t), mElse(e) {}
  Value Eval(Executor &ex) { return mCond->Eval(ex).AsBool() ? mThen->Eval(ex) : mElse->Eval(ex); }
};

class CommaExpr : public Expr {
public:
  vector<Expr *> mList;
  explicit CommaExpr(const vector<Expr *> &l) : mList(l) {}
  Value Eval(Executor &ex) {
    Value v;
    for (size_t i = 0; i < mList.size(); i++) v = mList[i]->Eval(ex);
    return v;
  }
};

// ---------- AST: statements ----------

enum ExecStatus { EX_NORMAL, EX_RETURN };

class Stmt {
public:
  virtual ~Stmt() {}
  virtual ExecStatus Exec(Executor &ex) = 0;
  virtual void Print(const vector<Token> &toks, int indent, string &out) = 0;
  static string Ind(int n) { return string(n * 2, ' '); }
};

class DeclItem {
public:
  string mName;
  bool mIsArray;
  int mSize;
  string mSizeText;
  DeclItem() : mIsArray(false), mSize(0) {}
};

class DeclStmt : public Stmt {
public:
  VType mType;
  vector<DeclItem> mItems;
  ExecStatus Exec(Executor &ex) {
    for (size_t i = 0; i < mItems.size(); i++)
      ex.Declare(new Variable(mItems[i].mName, mType, mItems[i].mIsArray, mItems[i].mSize));
    return EX_NORMAL;
  }
  static string ItemText(const DeclItem &d) {
    if (d.mIsArray) return d.mName + "[ " + d.mSizeText + " ]";
    return d.mName;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    (void)toks;
    out += Ind(indent) + TypeNames::Name(mType) + " ";
    for (size_t i = 0; i < mItems.size(); i++) {
      if (i) out += ", ";
      out += ItemText(mItems[i]);
    }
    out += " ;\n";
  }
};

class ExprStmt : public Stmt {
public:
  Expr *mExpr;
  size_t mBegin, mEnd;  // token range (expression only)
  ExprStmt(Expr *e, size_t b, size_t en) : mExpr(e), mBegin(b), mEnd(en) {}
  ExecStatus Exec(Executor &ex) {
    mExpr->Eval(ex);
    return EX_NORMAL;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent) + TokenPrinter::Join(toks, mBegin, mEnd) + " ;\n";
  }
};

class NullStmt : public Stmt {
public:
  ExecStatus Exec(Executor &ex) {
    (void)ex;
    return EX_NORMAL;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    (void)toks;
    out += Ind(indent) + ";\n";
  }
};

class ReturnStmt : public Stmt {
public:
  Expr *mExpr;
  size_t mBegin, mEnd;
  ReturnStmt(Expr *e, size_t b, size_t en) : mExpr(e), mBegin(b), mEnd(en) {}
  ExecStatus Exec(Executor &ex) {
    ex.mReturnValue = mExpr ? mExpr->Eval(ex) : Value();
    return EX_RETURN;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent) + "return";
    if (mExpr) out += " " + TokenPrinter::Join(toks, mBegin, mEnd);
    out += " ;\n";
  }
};

class CompoundStmt : public Stmt {
public:
  vector<Stmt *> mBody;
  ExecStatus Exec(Executor &ex) {
    ex.mScopes.push_back(map<string, Variable *>());
    ExecStatus st = EX_NORMAL;
    for (size_t i = 0; i < mBody.size() && st == EX_NORMAL; i++) st = mBody[i]->Exec(ex);
    ex.mScopes.pop_back();
    return st;
  }
  // prints "{ ... }" assuming the opening position is already indented
  void PrintBlock(const vector<Token> &toks, int indent, string &out) {
    out += "{\n";
    for (size_t i = 0; i < mBody.size(); i++) mBody[i]->Print(toks, indent + 1, out);
    out += Ind(indent) + "}";
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent);
    PrintBlock(toks, indent, out);
    out += "\n";
  }
};

class StmtPrinter {
public:
  // print a sub-statement of if/while/do
  static void PrintBody(Stmt *s, const vector<Token> &toks, int indent, string &out, bool &endedWithBrace) {
    CompoundStmt *c = dynamic_cast<CompoundStmt *>(s);
    if (c != NULL) {
      out += " ";
      c->PrintBlock(toks, indent, out);
      endedWithBrace = true;
    } else {
      out += "\n";
      s->Print(toks, indent + 1, out);
      endedWithBrace = false;
    }
  }
};

class IfStmt : public Stmt {
public:
  Expr *mCond;
  size_t mBegin, mEnd;
  Stmt *mThen;
  Stmt *mElse;
  IfStmt() : mCond(NULL), mBegin(0), mEnd(0), mThen(NULL), mElse(NULL) {}
  ExecStatus Exec(Executor &ex) {
    if (mCond->Eval(ex).AsBool()) return mThen->Exec(ex);
    if (mElse) return mElse->Exec(ex);
    return EX_NORMAL;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent) + "if ( " + TokenPrinter::Join(toks, mBegin, mEnd) + " )";
    bool brace;
    StmtPrinter::PrintBody(mThen, toks, indent, out, brace);
    if (mElse) {
      if (brace)
        out += "\n" + Ind(indent) + "else";
      else
        out += Ind(indent) + "else";
      StmtPrinter::PrintBody(mElse, toks, indent, out, brace);
    }
    if (brace) out += "\n";
  }
};

class WhileStmt : public Stmt {
public:
  Expr *mCond;
  size_t mBegin, mEnd;
  Stmt *mBody;
  ExecStatus Exec(Executor &ex) {
    while (mCond->Eval(ex).AsBool()) {
      ExecStatus st = mBody->Exec(ex);
      if (st == EX_RETURN) return st;
    }
    return EX_NORMAL;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent) + "while ( " + TokenPrinter::Join(toks, mBegin, mEnd) + " )";
    bool brace;
    StmtPrinter::PrintBody(mBody, toks, indent, out, brace);
    if (brace) out += "\n";
  }
};

class DoWhileStmt : public Stmt {
public:
  Expr *mCond;
  size_t mBegin, mEnd;
  Stmt *mBody;
  ExecStatus Exec(Executor &ex) {
    do {
      ExecStatus st = mBody->Exec(ex);
      if (st == EX_RETURN) return st;
    } while (mCond->Eval(ex).AsBool());
    return EX_NORMAL;
  }
  void Print(const vector<Token> &toks, int indent, string &out) {
    out += Ind(indent) + "do";
    bool brace;
    StmtPrinter::PrintBody(mBody, toks, indent, out, brace);
    if (brace)
      out += " ";
    else
      out += Ind(indent);
    out += "while ( " + TokenPrinter::Join(toks, mBegin, mEnd) + " ) ;\n";
  }
};

// ---------- functions ----------

class Param {
public:
  VType mType;
  bool mIsRef;
  bool mIsArray;
  string mName;
  string mSizeText;
  int mSize;
  Param() : mType(VT_INT), mIsRef(false), mIsArray(false), mSize(0) {}
};

class FunctionDef {
public:
  VType mRetType;
  string mName;
  vector<Param> mParams;
  CompoundStmt *mBody;
  vector<Token> mTokens;
  FunctionDef() : mRetType(VT_VOID), mBody(NULL) {}

  string ToText() {
    string out = TypeNames::Name(mRetType) + " " + mName + "(";
    if (mParams.empty()) {
      out += " )";
    } else {
      for (size_t i = 0; i < mParams.size(); i++) {
        out += i ? ", " : " ";
        out += TypeNames::Name(mParams[i].mType);
        if (mParams[i].mIsRef) out += "&";
        out += " " + mParams[i].mName;
        if (mParams[i].mIsArray) out += "[ " + mParams[i].mSizeText + " ]";
      }
      out += " )";
    }
    out += " ";
    mBody->PrintBlock(mTokens, 0, out);
    out += "\n";
    return out;
  }
};

Value Executor::CallFunction(const string &name, vector<Expr *> &args) {
  FunctionDef *f = (*mFunctions)[name];
  map<string, Variable *> frame;
  for (size_t i = 0; i < f->mParams.size() && i < args.size(); i++) {
    Param &p = f->mParams[i];
    if (p.mIsArray) {
      Variable *src = args[i]->ArrayVar(*this);
      frame[p.mName] = new Variable(p.mName, p.mType, true, src->mSize, src->mData);
    } else if (p.mIsRef) {
      Value *lv = args[i]->LValue(*this);
      frame[p.mName] = new Variable(p.mName, p.mType, false, 0, lv);
    } else {
      Variable *v = new Variable(p.mName, p.mType, false, 0);
      v->mData[0] = args[i]->Eval(*this).ConvertTo(p.mType);
      frame[p.mName] = v;
    }
  }
  vector<map<string, Variable *> > saved;
  saved.swap(mScopes);
  mScopes.push_back(frame);
  mReturnValue = Value();
  ExecStatus st = f->mBody->Exec(*this);
  Value ret = st == EX_RETURN ? mReturnValue : Value();
  mScopes.swap(saved);
  if (f->mRetType == VT_VOID) return Value();
  return ret.ConvertTo(f->mRetType);
}

// ---------- parser ----------

class GlobalVarInfo {
public:
  VType mType;
  bool mIsArray;
  string mSizeText;
};

class CParser {
public:
  CLexer &mLex;
  map<string, GlobalVarInfo> &mGlobalVars;
  map<string, FunctionDef *> &mFunctions;
  vector<map<string, bool> > mLocalScopes;
  string mCurrentFunction;

  CParser(CLexer &l, map<string, GlobalVarInfo> &g, map<string, FunctionDef *> &f)
      : mLex(l), mGlobalVars(g), mFunctions(f) {}

  ParseError Unexpected(const Token &t) {
    char buf[64];
    sprintf(buf, "Line %d : ", t.mLine);
    return ParseError(string(buf) + "unexpected token" + ErrorFormat::Sep() + "'" + t.mText + "'", t.mEndPos, t.mEndLine);
  }
  ParseError Undefined(const Token &t) {
    char buf[64];
    sprintf(buf, "Line %d : ", t.mLine);
    return ParseError(string(buf) + "undefined identifier" + ErrorFormat::Sep() + "'" + t.mText + "'", t.mEndPos, t.mEndLine);
  }

  Token Expect(const string &s) {
    Token t = mLex.Peek();
    if (!t.Is(s)) throw Unexpected(t);
    return mLex.Next();
  }
  Token ExpectIdent() {
    Token t = mLex.Peek();
    if (t.mKind != TK_IDENT) throw Unexpected(t);
    return mLex.Next();
  }

  static bool IsSystemFunction(const string &n) {
    return n == "ListAllVariables" || n == "ListAllFunctions" || n == "ListVariable" || n == "ListFunction" ||
           n == "Done";
  }

  bool IsVarDeclared(const string &n) {
    if (n == "cin" || n == "cout") return true;
    for (int i = (int)mLocalScopes.size() - 1; i >= 0; i--)
      if (mLocalScopes[i].count(n)) return true;
    return mGlobalVars.count(n) > 0;
  }
  bool IsFuncDeclared(const string &n) {
    return IsSystemFunction(n) || mFunctions.count(n) > 0 || n == mCurrentFunction;
  }

  void CheckVar(const Token &t) {
    if (!IsVarDeclared(t.mText)) throw Undefined(t);
  }
  void CheckFunc(const Token &t) {
    if (!IsFuncDeclared(t.mText)) throw Undefined(t);
  }

  static Value ConstValue(const Token &t) {
    switch (t.mKind) {
      case TK_INT: return Value::Int(atoi(t.mText.c_str()));
      case TK_FLOAT: return Value::Float(atof(t.mText.c_str()));
      case TK_CHAR: {
        string s = TypeNames::Unescape(t.mText);
        return Value::Char(s.empty() ? 0 : s[0]);
      }
      case TK_STRING: return Value::Str(TypeNames::Unescape(t.mText));
      default: return Value::Bool(t.mText == "true");
    }
  }

  static bool IsAssignOp(const Token &t) {
    return t.Is("=") || t.Is("+=") || t.Is("-=") || t.Is("*=") || t.Is("/=") || t.Is("%=");
  }
  static bool IsSign(const Token &t) { return t.Is("+") || t.Is("-") || t.Is("!"); }

  // ----- expressions -----
  Expr *ParseExpression() {
    vector<Expr *> list;
    list.push_back(ParseBasic());
    while (mLex.Peek().Is(",")) {
      mLex.Next();
      list.push_back(ParseBasic());
    }
    if (list.size() == 1) return list[0];
    return new CommaExpr(list);
  }

  vector<Expr *> ParseArgs() {
    vector<Expr *> args;
    Expect("(");
    if (!mLex.Peek().Is(")")) {
      args.push_back(ParseBasic());
      while (mLex.Peek().Is(",")) {
        mLex.Next();
        args.push_back(ParseBasic());
      }
    }
    Expect(")");
    return args;
  }

  Expr *ParseBasic() {
    Token t = mLex.Peek();
    if (t.mKind == TK_IDENT) {
      mLex.Next();
      if (mLex.Peek().Is("(")) {
        CheckFunc(t);
        vector<Expr *> args = ParseArgs();
        return ParseRomce(new CallExpr(t.mText, args));
      }
      CheckVar(t);
      Expr *target = new IdentExpr(t.mText);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = ParseExpression();
        Expect("]");
        target = new IndexExpr(t.mText, idx);
      }
      if (IsAssignOp(mLex.Peek())) {
        string op = mLex.Next().mText;
        Expr *rhs = ParseBasic();
        return new AssignExpr(op, target, rhs);
      }
      if (mLex.Peek().Is("++") || mLex.Peek().Is("--")) {
        bool inc = mLex.Next().mText == "++";
        target = new IncDecExpr(false, inc, target);
      }
      return ParseRomce(target);
    }
    if (t.Is("++") || t.Is("--")) return ParseRomce(ParsePrefixInc());
    if (IsSign(t)) return ParseRomce(ParseSigned());
    if (t.IsConstant()) {
      mLex.Next();
      return ParseRomce(new ConstExpr(ConstValue(t)));
    }
    if (t.Is("(")) {
      mLex.Next();
      Expr *e = ParseExpression();
      Expect(")");
      return ParseRomce(e);
    }
    throw Unexpected(t);
  }

  Expr *ParsePrefixInc() {
    bool inc = mLex.Next().mText == "++";
    Token id = ExpectIdent();
    CheckVar(id);
    Expr *target = new IdentExpr(id.mText);
    if (mLex.Peek().Is("[")) {
      mLex.Next();
      Expr *idx = ParseExpression();
      Expect("]");
      target = new IndexExpr(id.mText, idx);
    }
    return new IncDecExpr(true, inc, target);
  }

  Expr *ParseSigned() {
    vector<string> signs;
    while (IsSign(mLex.Peek())) signs.push_back(mLex.Next().mText);
    Expr *e = ParseSignedUnary();
    for (int i = (int)signs.size() - 1; i >= 0; i--) e = new UnaryExpr(signs[i], e);
    return e;
  }

  Expr *ParseSignedUnary() {
    Token t = mLex.Peek();
    if (t.mKind == TK_IDENT) {
      mLex.Next();
      if (mLex.Peek().Is("(")) {
        CheckFunc(t);
        vector<Expr *> args = ParseArgs();
        return new CallExpr(t.mText, args);
      }
      CheckVar(t);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = ParseExpression();
        Expect("]");
        return new IndexExpr(t.mText, idx);
      }
      return new IdentExpr(t.mText);
    }
    if (t.IsConstant()) {
      mLex.Next();
      return new ConstExpr(ConstValue(t));
    }
    if (t.Is("(")) {
      mLex.Next();
      Expr *e = ParseExpression();
      Expect(")");
      return e;
    }
    throw Unexpected(t);
  }

  Expr *ParseUnary() {
    Token t = mLex.Peek();
    if (IsSign(t)) return ParseSigned();
    if (t.Is("++") || t.Is("--")) return ParsePrefixInc();
    if (t.mKind == TK_IDENT) {
      mLex.Next();
      if (mLex.Peek().Is("(")) {
        CheckFunc(t);
        vector<Expr *> args = ParseArgs();
        return new CallExpr(t.mText, args);
      }
      CheckVar(t);
      Expr *target = new IdentExpr(t.mText);
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Expr *idx = ParseExpression();
        Expect("]");
        target = new IndexExpr(t.mText, idx);
      }
      if (mLex.Peek().Is("++") || mLex.Peek().Is("--")) {
        bool inc = mLex.Next().mText == "++";
        target = new IncDecExpr(false, inc, target);
      }
      return target;
    }
    if (t.IsConstant()) {
      mLex.Next();
      return new ConstExpr(ConstValue(t));
    }
    if (t.Is("(")) {
      mLex.Next();
      Expr *e = ParseExpression();
      Expect(")");
      return e;
    }
    throw Unexpected(t);
  }

  static bool IsLevelOp(int level, const Token &t) {
    switch (level) {
      case 0: return t.Is("||");
      case 1: return t.Is("&&");
      case 2: return t.Is("|");
      case 3: return t.Is("^");
      case 4: return t.Is("&");
      case 5: return t.Is("==") || t.Is("!=");
      case 6: return t.Is("<") || t.Is(">") || t.Is("<=") || t.Is(">=");
      case 7: return t.Is("<<") || t.Is(">>");
      case 8: return t.Is("+") || t.Is("-");
      case 9: return t.Is("*") || t.Is("/") || t.Is("%");
    }
    return false;
  }

  Expr *ParseLevel(int level, Expr *first) {
    if (level == 10) return first ? first : ParseUnary();
    Expr *left = ParseLevel(level + 1, first);
    while (IsLevelOp(level, mLex.Peek())) {
      string op = mLex.Next().mText;
      Expr *right = ParseLevel(level + 1, NULL);
      left = new BinaryExpr(op, left, right);
    }
    return left;
  }

  Expr *ParseRomce(Expr *first) {
    Expr *e = ParseLevel(0, first);
    if (mLex.Peek().Is("?")) {
      mLex.Next();
      Expr *a = ParseBasic();
      Expect(":");
      Expr *b = ParseBasic();
      return new TernaryExpr(e, a, b);
    }
    return e;
  }

  // ----- statements -----
  size_t Pos() const { return mLex.mRecorded.size(); }

  Stmt *ParseStatement() {
    Token t = mLex.Peek();
    if (t.Is(";")) {
      mLex.Next();
      return new NullStmt();
    }
    if (t.Is("return")) {
      mLex.Next();
      Expr *e = NULL;
      size_t b = Pos();
      if (!mLex.Peek().Is(";")) e = ParseExpression();
      size_t en = Pos();
      Expect(";");
      return new ReturnStmt(e, b, en);
    }
    if (t.Is("{")) return ParseCompound();
    if (t.Is("if")) {
      mLex.Next();
      IfStmt *s = new IfStmt();
      Expect("(");
      s->mBegin = Pos();
      s->mCond = ParseExpression();
      s->mEnd = Pos();
      Expect(")");
      s->mThen = ParseStatement();
      if (mLex.Peek().Is("else")) {
        mLex.Next();
        s->mElse = ParseStatement();
      }
      return s;
    }
    if (t.Is("while")) {
      mLex.Next();
      WhileStmt *s = new WhileStmt();
      Expect("(");
      s->mBegin = Pos();
      s->mCond = ParseExpression();
      s->mEnd = Pos();
      Expect(")");
      s->mBody = ParseStatement();
      return s;
    }
    if (t.Is("do")) {
      mLex.Next();
      DoWhileStmt *s = new DoWhileStmt();
      s->mBody = ParseStatement();
      Expect("while");
      Expect("(");
      s->mBegin = Pos();
      s->mCond = ParseExpression();
      s->mEnd = Pos();
      Expect(")");
      Expect(";");
      return s;
    }
    size_t b = Pos();
    Expr *e = ParseExpression();
    size_t en = Pos();
    Expect(";");
    return new ExprStmt(e, b, en);
  }

  CompoundStmt *ParseCompound() {
    Expect("{");
    CompoundStmt *c = new CompoundStmt();
    mLocalScopes.push_back(map<string, bool>());
    while (!mLex.Peek().Is("}")) {
      if (mLex.Peek().IsTypeSpec()) {
        VType type = TypeNames::FromName(mLex.Next().mText);
        Token id = ExpectIdent();
        DeclStmt *d = ParseRestOfDeclarators(type, id);
        for (size_t i = 0; i < d->mItems.size(); i++) mLocalScopes.back()[d->mItems[i].mName] = true;
        c->mBody.push_back(d);
      } else {
        if (mLex.Peek().mKind == TK_EOF) throw Unexpected(mLex.Peek());
        c->mBody.push_back(ParseStatement());
      }
    }
    mLex.Next();
    mLocalScopes.pop_back();
    return c;
  }

  DeclStmt *ParseRestOfDeclarators(VType type, const Token &firstId) {
    DeclStmt *d = new DeclStmt();
    d->mType = type;
    Token id = firstId;
    while (true) {
      DeclItem item;
      item.mName = id.mText;
      if (mLex.Peek().Is("[")) {
        mLex.Next();
        Token c = mLex.Peek();
        if (c.mKind != TK_INT) throw Unexpected(c);
        mLex.Next();
        Expect("]");
        item.mIsArray = true;
        item.mSize = atoi(c.mText.c_str());
        item.mSizeText = c.mText;
      }
      d->mItems.push_back(item);
      if (mLex.Peek().Is(",")) {
        mLex.Next();
        id = ExpectIdent();
        continue;
      }
      Expect(";");
      break;
    }
    return d;
  }

  FunctionDef *ParseFunctionRest(VType retType, const Token &name) {
    FunctionDef *f = new FunctionDef();
    f->mRetType = retType;
    f->mName = name.mText;
    Expect("(");
    if (mLex.Peek().Is("void")) {
      mLex.Next();
    } else if (mLex.Peek().IsTypeSpec()) {
      while (true) {
        Token ty = mLex.Peek();
        if (!ty.IsTypeSpec()) throw Unexpected(ty);
        mLex.Next();
        Param p;
        p.mType = TypeNames::FromName(ty.mText);
        if (mLex.Peek().Is("&")) {
          mLex.Next();
          p.mIsRef = true;
        }
        Token id = ExpectIdent();
        p.mName = id.mText;
        if (mLex.Peek().Is("[")) {
          mLex.Next();
          Token c = mLex.Peek();
          if (c.mKind != TK_INT) throw Unexpected(c);
          mLex.Next();
          Expect("]");
          p.mIsArray = true;
          p.mSize = atoi(c.mText.c_str());
          p.mSizeText = c.mText;
        }
        f->mParams.push_back(p);
        if (mLex.Peek().Is(",")) {
          mLex.Next();
          continue;
        }
        break;
      }
    }
    Expect(")");
    mLocalScopes.push_back(map<string, bool>());
    for (size_t i = 0; i < f->mParams.size(); i++) mLocalScopes.back()[f->mParams[i].mName] = true;
    mCurrentFunction = name.mText;
    f->mBody = ParseCompound();
    mCurrentFunction = "";
    mLocalScopes.pop_back();
    f->mTokens = mLex.mRecorded;
    return f;
  }
};

// ---------- interpreter ----------

class OurCInterpreter {
public:
  InputStream mIn;
  CLexer mLex;
  string mOut;
  map<string, GlobalVarInfo> mGlobalVars;
  map<string, FunctionDef *> mFunctions;
  CParser mParser;
  Executor mExec;

  OurCInterpreter() : mLex(mIn), mParser(mLex, mGlobalVars, mFunctions), mExec(mOut, mIn) {
    mExec.mFunctions = &mFunctions;
  }

  void Flush() {
    fputs(mOut.c_str(), stdout);
    mOut.clear();
  }

  // Executes system calls; returns true if handled.
  bool TrySystemCall(Expr *e) {
    CallExpr *c = dynamic_cast<CallExpr *>(e);
    if (c == NULL || !CParser::IsSystemFunction(c->mName)) return false;
    if (c->mName == "Done") throw DoneSignal();
    if (c->mName == "ListAllVariables") {
      for (map<string, GlobalVarInfo>::iterator it = mGlobalVars.begin(); it != mGlobalVars.end(); ++it)
        mOut += it->first + "\n";
    } else if (c->mName == "ListAllFunctions") {
      for (map<string, FunctionDef *>::iterator it = mFunctions.begin(); it != mFunctions.end(); ++it)
        mOut += it->first + "()\n";
    } else if (c->mName == "ListVariable") {
      string name = c->mArgs.empty() ? "" : c->mArgs[0]->Eval(mExec).ToOutput();
      map<string, GlobalVarInfo>::iterator it = mGlobalVars.find(name);
      if (it != mGlobalVars.end()) {
        mOut += TypeNames::Name(it->second.mType) + " " + name;
        if (it->second.mIsArray) mOut += "[ " + it->second.mSizeText + " ]";
        mOut += " ;\n";
      }
    } else if (c->mName == "ListFunction") {
      string name = c->mArgs.empty() ? "" : c->mArgs[0]->Eval(mExec).ToOutput();
      map<string, FunctionDef *>::iterator it = mFunctions.find(name);
      if (it != mFunctions.end()) mOut += it->second->ToText();
    }
    return true;
  }

  void ExecuteStatement(Stmt *s) {
    ExprStmt *es = dynamic_cast<ExprStmt *>(s);
    if (es != NULL && TrySystemCall(es->mExpr)) return;
#if PROJECT >= 3
    s->Exec(mExec);
#endif
  }

  void ParseUnit() {
    mLex.BeginUnit();
    Token t = mLex.Peek();
    if (t.mKind == TK_EOF) throw DoneSignal();
    if (t.IsTypeSpec() || t.Is("void")) {
      VType type = TypeNames::FromName(mLex.Next().mText);
      Token id = mParser.ExpectIdent();
      if (t.Is("void") || mLex.Peek().Is("(")) {
        if (!mLex.Peek().Is("(")) throw mParser.Unexpected(mLex.Peek());
        FunctionDef *f = mParser.ParseFunctionRest(type, id);
        mLex.FinishUnit();
        bool existed = mFunctions.count(f->mName) > 0;
        mFunctions[f->mName] = f;
        mOut += string(existed ? "New definition of " : "Definition of ") + f->mName + "() entered ...\n";
        return;
      }
      DeclStmt *d = mParser.ParseRestOfDeclarators(type, id);
      mLex.FinishUnit();
      for (size_t i = 0; i < d->mItems.size(); i++) {
        bool existed = mGlobalVars.count(d->mItems[i].mName) > 0;
        GlobalVarInfo info;
        info.mType = type;
        info.mIsArray = d->mItems[i].mIsArray;
        info.mSizeText = d->mItems[i].mSizeText;
        mGlobalVars[d->mItems[i].mName] = info;
        mOut += string(existed ? "New definition of " : "Definition of ") + d->mItems[i].mName + " entered ...\n";
      }
#if PROJECT >= 3
      d->Exec(mExec);
#endif
      return;
    }
    Stmt *s = mParser.ParseStatement();
    mLex.FinishUnit();
    ExecuteStatement(s);
    mOut += "Statement executed ...\n";
  }

  void Run() {
    mIn.Load(cin);
    mIn.SkipLine();
    mLex.mUnitStartLine = mIn.mLine;
    mOut += "Our-C running ...\n";
    while (true) {
      mOut += "> ";
      try {
        ParseUnit();
      } catch (ParseError &e) {
        mOut += e.mMessage + "\n";
        mParser.mLocalScopes.clear();
        mParser.mCurrentFunction = "";
        mLex.RecoverFromError(e);
      } catch (RuntimeError &e) {
        mOut += "Runtime error : " + e.mMessage + "\n";
        mExec.mScopes.clear();
      } catch (DoneSignal &) {
        break;
      }
      Flush();
    }
    mOut += "Our-C exited ...";
    Flush();
  }
};

int main() {
  OurCInterpreter interp;
  interp.Run();
  return 0;
}
#endif

