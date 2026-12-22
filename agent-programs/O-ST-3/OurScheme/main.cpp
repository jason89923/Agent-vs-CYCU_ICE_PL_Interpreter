// OurScheme interpreter (Projects 1-4)
#define PROJECT 2

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ============================================================
// Object model
// ============================================================

enum ObjKind { K_INT, K_FLOAT, K_STRING, K_SYMBOL, K_NIL, K_T, K_CONS, K_PROC, K_VOID };

class Obj {
public:
  virtual ~Obj() {}
  virtual ObjKind Kind() const = 0;
  virtual string Repr() const = 0;
  bool IsAtom() const { return Kind() != K_CONS; }
  bool IsNil() const { return Kind() == K_NIL; }
};

class IntObj : public Obj {
public:
  int mValue;
  explicit IntObj(int v) : mValue(v) {}
  ObjKind Kind() const { return K_INT; }
  string Repr() const {
    char buf[64];
    sprintf(buf, "%d", mValue);
    return buf;
  }
};

class FloatObj : public Obj {
public:
  double mValue;
  explicit FloatObj(double v) : mValue(v) {}
  ObjKind Kind() const { return K_FLOAT; }
  string Repr() const {
    char buf[512];
    snprintf(buf, sizeof(buf), "%.3f", mValue);
    return buf;
  }
};

class StringObj : public Obj {
public:
  string mValue;
  bool mIsError;
  StringObj(const string &v, bool isErr) : mValue(v), mIsError(isErr) {}
  ObjKind Kind() const { return K_STRING; }
  string Repr() const { return "\"" + mValue + "\""; }
};

class SymbolObj : public Obj {
public:
  string mName;
  explicit SymbolObj(const string &n) : mName(n) {}
  ObjKind Kind() const { return K_SYMBOL; }
  string Repr() const { return mName; }
};

class NilObj : public Obj {
public:
  ObjKind Kind() const { return K_NIL; }
  string Repr() const { return "nil"; }
  static Obj *Get() {
    static NilObj sNil;
    return &sNil;
  }
};

class TrueObj : public Obj {
public:
  ObjKind Kind() const { return K_T; }
  string Repr() const { return "#t"; }
  static Obj *Get() {
    static TrueObj sT;
    return &sT;
  }
};

// Marker returned by define / clean-environment (nothing printed at top level)
class VoidObj : public Obj {
public:
  ObjKind Kind() const { return K_VOID; }
  string Repr() const { return ""; }
  static Obj *Get() {
    static VoidObj sV;
    return &sV;
  }
};

class ConsObj : public Obj {
public:
  Obj *mCar;
  Obj *mCdr;
  ConsObj(Obj *a, Obj *d) : mCar(a), mCdr(d) {}
  ObjKind Kind() const { return K_CONS; }
  string Repr() const { return ""; }
};

class Env;

class ProcObj : public Obj {
public:
  string mName;
  explicit ProcObj(const string &n) : mName(n) {}
  ObjKind Kind() const { return K_PROC; }
  string Repr() const { return "#<procedure " + mName + ">"; }
  virtual bool IsPrimitive() const = 0;
};

enum PrimId {
  P_CONS, P_LIST, P_QUOTE, P_DEFINE, P_CAR, P_CDR,
  P_ATOMP, P_PAIRP, P_LISTP, P_NULLP, P_INTEGERP, P_REALP, P_NUMBERP, P_STRINGP, P_BOOLEANP, P_SYMBOLP,
  P_ADD, P_SUB, P_MUL, P_DIV, P_NOT, P_AND, P_OR,
  P_GT, P_GE, P_LT, P_LE, P_EQ,
  P_STRAPPEND, P_STRGT, P_STRLT, P_STREQ,
  P_EQV, P_EQUAL, P_BEGIN, P_IF, P_COND, P_CLEAN, P_EXIT,
  P_LAMBDA, P_LET, P_SET,
  P_VERBOSE, P_VERBOSEP,
  P_CREATE_ERR, P_ERRORP, P_READ, P_WRITE, P_DISPLAY, P_NEWLINE, P_SYM2STR, P_NUM2STR, P_EVAL
};

enum ArgType { A_ANY, A_NUMBER, A_STRING, A_CONS, A_SYMBOL };

class PrimProc : public ProcObj {
public:
  PrimId mId;
  int mMinArgs;
  int mMaxArgs;  // -1 : unlimited
  ArgType mArgType;
  bool mSpecial;  // arguments are not evaluated in the usual way
  PrimProc(const string &n, PrimId id, int mn, int mx, ArgType t, bool sp)
      : ProcObj(n), mId(id), mMinArgs(mn), mMaxArgs(mx), mArgType(t), mSpecial(sp) {}
  bool IsPrimitive() const { return true; }
};

class LambdaProc : public ProcObj {
public:
  vector<string> mParams;
  Obj *mBody;  // list of expressions
  Env *mEnv;
  LambdaProc(const string &n, const vector<string> &p, Obj *b, Env *e)
      : ProcObj(n), mParams(p), mBody(b), mEnv(e) {}
  bool IsPrimitive() const { return false; }
};

// ============================================================
// Errors
// ============================================================

class SchemeError {
public:
  string mMsg;  // full message, already terminated by '\n'
  explicit SchemeError(const string &m) : mMsg(m) {}
  virtual ~SchemeError() {}
};

class SyntaxError : public SchemeError {
public:
  explicit SyntaxError(const string &m) : SchemeError(m) {}
};

class EofError : public SchemeError {
public:
  EofError() : SchemeError("ERROR (no more input) : END-OF-FILE encountered") {}
};

class EvalError : public SchemeError {
public:
  explicit EvalError(const string &m) : SchemeError(m) {}
};

// ============================================================
// Environment
// ============================================================

class Env {
public:
  map<string, Obj *> mVars;
  Env *mParent;
  explicit Env(Env *p) : mParent(p) {}

  Env *FindOwner(const string &name) {
    for (Env *e = this; e != NULL; e = e->mParent)
      if (e->mVars.count(name)) return e;
    return NULL;
  }
  bool Lookup(const string &name, Obj *&out) {
    Env *e = FindOwner(name);
    if (e == NULL) return false;
    out = e->mVars[name];
    return true;
  }
};

// ============================================================
// Printer
// ============================================================

class Printer {
public:
  static string ToString(Obj *o) {
    string s;
    Print(o, 0, s);
    return s;
  }

  static string ToStringNoNewline(Obj *o) {
    string s = ToString(o);
    if (!s.empty() && s[s.size() - 1] == '\n') s.erase(s.size() - 1);
    return s;
  }

private:
  static void Print(Obj *o, int m, string &out) {
    if (o->IsAtom()) {
      out += o->Repr();
      out += "\n";
      return;
    }
    out += "( ";
    ConsObj *c = static_cast<ConsObj *>(o);
    Print(c->mCar, m + 2, out);
    Obj *rest = c->mCdr;
    while (rest->Kind() == K_CONS) {
      ConsObj *rc = static_cast<ConsObj *>(rest);
      out += string(m + 2, ' ');
      Print(rc->mCar, m + 2, out);
      rest = rc->mCdr;
    }
    if (!rest->IsNil()) {
      out += string(m + 2, ' ');
      out += ".\n";
      out += string(m + 2, ' ');
      Print(rest, m + 2, out);
    }
    out += string(m, ' ');
    out += ")\n";
  }
};

// ============================================================
// Scanner
// ============================================================

enum TokType { T_LP, T_RP, T_DOT, T_QUOTE, T_STRING, T_INT, T_FLOAT, T_NIL, T_T, T_SYMBOL, T_EOF };

class Token {
public:
  TokType mType;
  string mText;   // raw text
  string mValue;  // processed (strings)
  int mLine;
  int mCol;
  Token() : mType(T_EOF), mLine(0), mCol(0) {}
};

class Scanner {
public:
  explicit Scanner(const string &src) : mSrc(src), mPos(0), mLine(1), mCol(0), mHasPeek(false) {}

  void SkipFirstLine() {
    while (mPos < mSrc.size() && mSrc[mPos] != '\n') mPos++;
    if (mPos < mSrc.size()) mPos++;
    mLine = 1;
    mCol = 0;
  }

  Token Next() {
    if (mHasPeek) {
      mHasPeek = false;
      return mPeek;
    }
    return Scan();
  }

  Token Peek() {
    if (!mHasPeek) {
      mPeek = Scan();
      mHasPeek = true;
    }
    return mPeek;
  }

  // called after an S-expression has been completely read
  void FinishSExp() {
    mHasPeek = false;
    mLine = 1;
    mCol = 0;
    size_t p = mPos;
    while (p < mSrc.size() && (mSrc[p] == ' ' || mSrc[p] == '\t' || mSrc[p] == '\r')) p++;
    if (p >= mSrc.size()) {
      mPos = p;
      return;
    }
    if (mSrc[p] == ';' || mSrc[p] == '\n') {
      while (p < mSrc.size() && mSrc[p] != '\n') p++;
      if (p < mSrc.size()) p++;
      mPos = p;
    }
  }

  // called after a syntax error : skip rest of the current line
  void SkipLine() {
    mHasPeek = false;
    while (mPos < mSrc.size() && mSrc[mPos] != '\n') mPos++;
    if (mPos < mSrc.size()) mPos++;
    mLine = 1;
    mCol = 0;
  }

private:
  string mSrc;
  size_t mPos;
  int mLine;
  int mCol;
  bool mHasPeek;
  Token mPeek;

  bool AtEnd() const { return mPos >= mSrc.size(); }
  char Cur() const { return mSrc[mPos]; }
  void Advance() {
    if (mSrc[mPos] == '\n') {
      mLine++;
      mCol = 0;
    } else {
      mCol++;
    }
    mPos++;
  }

  static bool IsSeparator(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '(' || c == ')' || c == '\'' ||
           c == '"' || c == ';';
  }

  void SkipSpaceAndComments() {
    while (!AtEnd()) {
      char c = Cur();
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        Advance();
      } else if (c == ';') {
        while (!AtEnd() && Cur() != '\n') Advance();
      } else {
        break;
      }
    }
  }

  static bool IsDigit(char c) { return c >= '0' && c <= '9'; }

  static TokType Classify(const string &s) {
    if (s == ".") return T_DOT;
    if (s == "nil" || s == "#f") return T_NIL;
    if (s == "t" || s == "#t") return T_T;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') i = 1;
    size_t digitsBefore = 0, digitsAfter = 0;
    bool dot = false;
    for (; i < s.size(); i++) {
      if (IsDigit(s[i])) {
        if (dot) digitsAfter++;
        else digitsBefore++;
      } else if (s[i] == '.' && !dot) {
        dot = true;
      } else {
        return T_SYMBOL;
      }
    }
    if (digitsBefore + digitsAfter == 0) return T_SYMBOL;
    return dot ? T_FLOAT : T_INT;
  }

  Token Scan() {
    SkipSpaceAndComments();
    Token t;
    if (AtEnd()) {
      t.mType = T_EOF;
      return t;
    }
    t.mLine = mLine;
    t.mCol = mCol + 1;
    char c = Cur();
    if (c == '(') {
      Advance();
      t.mType = T_LP;
      t.mText = "(";
    } else if (c == ')') {
      Advance();
      t.mType = T_RP;
      t.mText = ")";
    } else if (c == '\'') {
      Advance();
      t.mType = T_QUOTE;
      t.mText = "'";
    } else if (c == '"') {
      ScanString(t);
    } else {
      string s;
      while (!AtEnd() && !IsSeparator(Cur())) {
        s += Cur();
        Advance();
      }
      t.mText = s;
      t.mType = Classify(s);
    }
    return t;
  }

  void ScanString(Token &t) {
    string raw = "\"";
    string val;
    Advance();  // opening quote
    while (true) {
      if (AtEnd() || Cur() == '\n') {
        char buf[200];
        sprintf(buf, "ERROR (no closing quote) : END-OF-LINE encountered at Line %d Column %d", mLine,
                mCol + 1);
        throw SyntaxError(buf);
      }
      char c = Cur();
      if (c == '"') {
        raw += c;
        Advance();
        break;
      }
      if (c == '\\' && mPos + 1 < mSrc.size()) {
        char n = mSrc[mPos + 1];
        if (n == 'n' || n == 't' || n == '"' || n == '\\') {
          raw += c;
          raw += n;
          Advance();
          Advance();
          if (n == 'n') val += '\n';
          else if (n == 't') val += '\t';
          else val += n;
          continue;
        }
      }
      raw += c;
      val += c;
      Advance();
    }
    t.mType = T_STRING;
    t.mText = raw;
    t.mValue = val;
  }
};

// ============================================================
// Parser
// ============================================================

class Parser {
public:
  explicit Parser(Scanner &s) : mScanner(s) {}

  // reads one S-expression; throws SyntaxError / EofError
  Obj *ReadSExp() {
    Token t = mScanner.Next();
    return ParseFrom(t);
  }

private:
  Scanner &mScanner;

  static string Pos(const Token &t) {
    char buf[100];
    sprintf(buf, "Line %d Column %d", t.mLine, t.mCol);
    return buf;
  }

  static SyntaxError AtomExpected(const Token &t) {
    return SyntaxError("ERROR (unexpected token) : atom or '(' expected when token at " + Pos(t) +
                       " is >>" + t.mText + "<<");
  }

  static SyntaxError RParenExpected(const Token &t) {
    return SyntaxError("ERROR (unexpected token) : ')' expected when token at " + Pos(t) + " is >>" +
                       t.mText + "<<");
  }

  Obj *MakeAtom(const Token &t) {
    switch (t.mType) {
      case T_INT:
        return new IntObj(atoi(t.mText.c_str()));
      case T_FLOAT:
        return new FloatObj(atof(t.mText.c_str()));
      case T_STRING:
        return new StringObj(t.mValue, false);
      case T_NIL:
        return NilObj::Get();
      case T_T:
        return TrueObj::Get();
      default:
        return new SymbolObj(t.mText);
    }
  }

  Obj *ParseFrom(const Token &t) {
    if (t.mType == T_EOF) throw EofError();
    if (t.mType == T_RP || t.mType == T_DOT) throw AtomExpected(t);
    if (t.mType == T_QUOTE) {
      Obj *inner = ParseFrom(mScanner.Next());
      return new ConsObj(new SymbolObj("quote"), new ConsObj(inner, NilObj::Get()));
    }
    if (t.mType != T_LP) return MakeAtom(t);

    Token p = mScanner.Peek();
    if (p.mType == T_RP) {
      mScanner.Next();
      return NilObj::Get();
    }
    Obj *first = ParseFrom(mScanner.Next());
    ConsObj *head = new ConsObj(first, NilObj::Get());
    ConsObj *tail = head;
    while (true) {
      Token n = mScanner.Next();
      if (n.mType == T_EOF) throw EofError();
      if (n.mType == T_RP) break;
      if (n.mType == T_DOT) {
        Obj *last = ParseFrom(mScanner.Next());
        tail->mCdr = last;
        Token r = mScanner.Next();
        if (r.mType == T_EOF) throw EofError();
        if (r.mType != T_RP) throw RParenExpected(r);
        break;
      }
      ConsObj *cell = new ConsObj(ParseFrom(n), NilObj::Get());
      tail->mCdr = cell;
      tail = cell;
    }
    return head;
  }
};

// ============================================================
// Evaluator
// ============================================================

class Evaluator {
public:
  Evaluator(Scanner &sc, Parser &pa, string &out)
      : mScanner(sc), mParser(pa), mOut(out), mVerbose(true), mExit(false) {
    mGlobal = new Env(NULL);
    InitPrimitives();
  }

  bool ExitRequested() const { return mExit; }

  // top-level evaluation
  Obj *EvalTop(Obj *expr) { return Eval(expr, mGlobal, true); }

private:
  Scanner &mScanner;
  Parser &mParser;
  string &mOut;
  map<string, PrimProc *> mPrims;
  Env *mGlobal;
  bool mVerbose;
  bool mExit;

  void AddPrim(const string &n, PrimId id, int mn, int mx, ArgType t = A_ANY, bool sp = false) {
    mPrims[n] = new PrimProc(n, id, mn, mx, t, sp);
  }

  void InitPrimitives() {
    AddPrim("cons", P_CONS, 2, 2);
    AddPrim("list", P_LIST, 0, -1);
    AddPrim("quote", P_QUOTE, 1, 1, A_ANY, true);
    AddPrim("define", P_DEFINE, 0, -1, A_ANY, true);
    AddPrim("car", P_CAR, 1, 1, A_CONS);
    AddPrim("cdr", P_CDR, 1, 1, A_CONS);
    AddPrim("atom?", P_ATOMP, 1, 1);
    AddPrim("pair?", P_PAIRP, 1, 1);
    AddPrim("list?", P_LISTP, 1, 1);
    AddPrim("null?", P_NULLP, 1, 1);
    AddPrim("integer?", P_INTEGERP, 1, 1);
    AddPrim("real?", P_REALP, 1, 1);
    AddPrim("number?", P_NUMBERP, 1, 1);
    AddPrim("string?", P_STRINGP, 1, 1);
    AddPrim("boolean?", P_BOOLEANP, 1, 1);
    AddPrim("symbol?", P_SYMBOLP, 1, 1);
    AddPrim("+", P_ADD, 2, -1, A_NUMBER);
    AddPrim("-", P_SUB, 2, -1, A_NUMBER);
    AddPrim("*", P_MUL, 2, -1, A_NUMBER);
    AddPrim("/", P_DIV, 2, -1, A_NUMBER);
    AddPrim("not", P_NOT, 1, 1);
    AddPrim("and", P_AND, 2, -1, A_ANY, true);
    AddPrim("or", P_OR, 2, -1, A_ANY, true);
    AddPrim(">", P_GT, 2, -1, A_NUMBER);
    AddPrim(">=", P_GE, 2, -1, A_NUMBER);
    AddPrim("<", P_LT, 2, -1, A_NUMBER);
    AddPrim("<=", P_LE, 2, -1, A_NUMBER);
    AddPrim("=", P_EQ, 2, -1, A_NUMBER);
    AddPrim("string-append", P_STRAPPEND, 2, -1, A_STRING);
    AddPrim("string>?", P_STRGT, 2, -1, A_STRING);
    AddPrim("string<?", P_STRLT, 2, -1, A_STRING);
    AddPrim("string=?", P_STREQ, 2, -1, A_STRING);
    AddPrim("eqv?", P_EQV, 2, 2);
    AddPrim("equal?", P_EQUAL, 2, 2);
    AddPrim("begin", P_BEGIN, 1, -1, A_ANY, true);
    AddPrim("if", P_IF, 2, 3, A_ANY, true);
    AddPrim("cond", P_COND, 0, -1, A_ANY, true);
    AddPrim("clean-environment", P_CLEAN, 0, 0);
    AddPrim("exit", P_EXIT, 0, 0);
    AddPrim("lambda", P_LAMBDA, 0, -1, A_ANY, true);
    AddPrim("let", P_LET, 0, -1, A_ANY, true);
    AddPrim("set!", P_SET, 0, -1, A_ANY, true);
    AddPrim("verbose", P_VERBOSE, 1, 1);
    AddPrim("verbose?", P_VERBOSEP, 0, 0);
    AddPrim("create-error-object", P_CREATE_ERR, 1, 1, A_STRING);
    AddPrim("error-object?", P_ERRORP, 1, 1);
    AddPrim("read", P_READ, 0, 0);
    AddPrim("write", P_WRITE, 1, 1);
    AddPrim("display-string", P_DISPLAY, 1, 1, A_STRING);
    AddPrim("newline", P_NEWLINE, 0, 0);
    AddPrim("symbol->string", P_SYM2STR, 1, 1, A_SYMBOL);
    AddPrim("number->string", P_NUM2STR, 1, 1, A_NUMBER);
    AddPrim("eval", P_EVAL, 1, 1);
  }

  bool IsPrimitiveName(const string &n) const { return mPrims.count(n) > 0; }

  // ---------- helpers ----------
  static bool IsList(Obj *o) {
    while (o->Kind() == K_CONS) o = static_cast<ConsObj *>(o)->mCdr;
    return o->IsNil();
  }

  static vector<Obj *> ToVector(Obj *o) {
    vector<Obj *> v;
    while (o->Kind() == K_CONS) {
      v.push_back(static_cast<ConsObj *>(o)->mCar);
      o = static_cast<ConsObj *>(o)->mCdr;
    }
    return v;
  }

  static Obj *Car(Obj *o) { return static_cast<ConsObj *>(o)->mCar; }
  static Obj *Cdr(Obj *o) { return static_cast<ConsObj *>(o)->mCdr; }

  static Obj *Bool(bool b) { return b ? TrueObj::Get() : NilObj::Get(); }

  static EvalError ErrWithSExp(const string &head, Obj *o) {
    return EvalError(head + " : " + Printer::ToString(o));
  }
  static EvalError ErrWithName(const string &head, const string &name) {
    return EvalError(head + " : " + name + "\n");
  }

  bool IsSymbol(Obj *o) const { return o->Kind() == K_SYMBOL; }
  bool IsUserSymbol(Obj *o) const {
    return o->Kind() == K_SYMBOL && !IsPrimitiveName(static_cast<SymbolObj *>(o)->mName);
  }
  static string SymName(Obj *o) { return static_cast<SymbolObj *>(o)->mName; }

  Obj *LookupSymbol(const string &name, Env *env) {
    Obj *v;
    if (env->Lookup(name, v)) return v;
    map<string, PrimProc *>::iterator it = mPrims.find(name);
    if (it != mPrims.end()) return it->second;
    throw ErrWithName("ERROR (unbound symbol)", name);
  }

  // ---------- eval ----------
  Obj *Eval(Obj *expr, Env *env, bool top) {
    ObjKind k = expr->Kind();
    if (k == K_SYMBOL) return LookupSymbol(SymName(expr), env);
    if (k != K_CONS) return expr;

    if (!IsList(expr)) throw ErrWithSExp("ERROR (non-list)", expr);

    Obj *head = Car(expr);
    Obj *fn = NULL;
    if (head->Kind() == K_SYMBOL) {
      fn = LookupSymbol(SymName(head), env);
      if (fn->Kind() != K_PROC) throw ErrWithSExp("ERROR (attempt to apply non-function)", fn);
    } else if (head->Kind() == K_CONS) {
      fn = Eval(head, env, false);
      if (fn == NULL) throw ErrWithSExp("ERROR (no return value)", head);
      if (fn->Kind() != K_PROC) throw ErrWithSExp("ERROR (attempt to apply non-function)", fn);
    } else {
      if (head->Kind() != K_PROC) throw ErrWithSExp("ERROR (attempt to apply non-function)", head);
      fn = head;
    }

    vector<Obj *> args = ToVector(Cdr(expr));
    ProcObj *proc = static_cast<ProcObj *>(fn);
    if (proc->IsPrimitive()) return ApplyPrimitive(static_cast<PrimProc *>(proc), expr, args, env, top);
    return ApplyLambda(static_cast<LambdaProc *>(proc), args, env);
  }

  Obj *EvalArg(Obj *arg, Env *env) {
    Obj *v = Eval(arg, env, false);
    if (v == NULL) throw ErrWithSExp(PROJECT == 2 ? "ERROR (no return value)" : "ERROR (unbound parameter)", arg);
    return v;
  }

  Obj *EvalBody(const vector<Obj *> &body, size_t start, Env *env) {
    Obj *last = NULL;
    for (size_t i = start; i < body.size(); i++) last = Eval(body[i], env, false);
    return last;
  }

  Obj *ApplyLambda(LambdaProc *lp, const vector<Obj *> &args, Env *env) {
    if (args.size() != lp->mParams.size())
      throw ErrWithName("ERROR (incorrect number of arguments)", lp->mName);
    vector<Obj *> vals;
    for (size_t i = 0; i < args.size(); i++) vals.push_back(EvalArg(args[i], env));
    // OurScheme functions do not capture closures : the body runs in a frame extending the global env
    Env *local = new Env(mGlobal);
    for (size_t i = 0; i < vals.size(); i++) local->mVars[lp->mParams[i]] = vals[i];
    return EvalBody(ToVector(lp->mBody), 0, local);
  }

  bool TypeOk(ArgType t, Obj *v) {
    switch (t) {
      case A_NUMBER:
        return v->Kind() == K_INT || v->Kind() == K_FLOAT;
      case A_STRING:
        return v->Kind() == K_STRING;
      case A_CONS:
        return v->Kind() == K_CONS;
      case A_SYMBOL:
        return v->Kind() == K_SYMBOL;
      default:
        return true;
    }
  }

  Obj *ApplyPrimitive(PrimProc *p, Obj *expr, const vector<Obj *> &args, Env *env, bool top) {
    int n = (int)args.size();
    if (!top) {
      if (p->mId == P_DEFINE) throw EvalError("ERROR (level of DEFINE)\n");
      if (p->mId == P_CLEAN) throw EvalError("ERROR (level of CLEAN-ENVIRONMENT)\n");
      if (p->mId == P_EXIT) throw EvalError("ERROR (level of EXIT)\n");
    }
    switch (p->mId) {
      case P_DEFINE:
        return DoDefine(expr, args, env);
      case P_LAMBDA:
        return DoLambda(expr, args, env);
      case P_LET:
        return DoLet(expr, args, env);
      case P_SET:
        return DoSet(expr, args, env);
      case P_COND:
        return DoCond(expr, args, env);
      default:
        break;
    }
    if (n < p->mMinArgs || (p->mMaxArgs >= 0 && n > p->mMaxArgs))
      throw ErrWithName("ERROR (incorrect number of arguments)", p->mName);

    switch (p->mId) {
      case P_QUOTE:
        return args[0];
      case P_IF: {
        Obj *test = Eval(args[0], env, false);
        if (test == NULL) throw ErrWithSExp(PROJECT == 2 ? "ERROR (no return value)" : "ERROR (unbound test-condition)", args[0]);
        if (!test->IsNil()) return Eval(args[1], env, false);
        if (n == 3) return Eval(args[2], env, false);
        return NULL;
      }
      case P_AND: {
        Obj *v = NULL;
        for (int i = 0; i < n; i++) {
          v = Eval(args[i], env, false);
          if (v == NULL) throw ErrWithSExp(PROJECT == 2 ? "ERROR (no return value)" : "ERROR (unbound condition)", args[i]);
          if (v->IsNil()) return v;
        }
        return v;
      }
      case P_OR: {
        Obj *v = NULL;
        for (int i = 0; i < n; i++) {
          v = Eval(args[i], env, false);
          if (v == NULL) throw ErrWithSExp(PROJECT == 2 ? "ERROR (no return value)" : "ERROR (unbound condition)", args[i]);
          if (!v->IsNil()) return v;
        }
        return v;
      }
      case P_BEGIN:
        return EvalBody(args, 0, env);
      default:
        break;
    }

    vector<Obj *> vals;
    for (int i = 0; i < n; i++) {
      Obj *v = EvalArg(args[i], env);
      if (!TypeOk(p->mArgType, v))
        throw ErrWithSExp("ERROR (" + p->mName + " with incorrect argument type)", v);
      vals.push_back(v);
    }
    return Compute(p, vals, top);
  }

  // ---------- special forms ----------
  Obj *DoDefine(Obj *expr, const vector<Obj *> &args, Env *env) {
    if (args.size() >= 2 && IsUserSymbol(args[0]) && args.size() == 2) {
      Obj *v = Eval(args[1], env, false);
      if (v == NULL) throw ErrWithSExp("ERROR (no return value)", args[1]);
      string name = SymName(args[0]);
      mGlobal->mVars[name] = v;
      if (mVerbose) mOut += name + " defined\n";
      return VoidObj::Get();
    }
    if (args.size() >= 2 && args[0]->Kind() == K_CONS && IsList(args[0])) {
      vector<Obj *> sig = ToVector(args[0]);
      bool ok = true;
      for (size_t i = 0; i < sig.size(); i++)
        if (!IsUserSymbol(sig[i])) ok = false;
      if (ok) {
        string name = SymName(sig[0]);
        vector<string> params;
        for (size_t i = 1; i < sig.size(); i++) params.push_back(SymName(sig[i]));
        mGlobal->mVars[name] = new LambdaProc(name, params, Cdr(Cdr(expr)), mGlobal);
        if (mVerbose) mOut += name + " defined\n";
        return VoidObj::Get();
      }
    }
    throw ErrWithSExp("ERROR (DEFINE format)", expr);
  }

  bool ParamList(Obj *o, vector<string> &params) {
    if (!IsList(o)) return false;
    vector<Obj *> v = ToVector(o);
    for (size_t i = 0; i < v.size(); i++) {
      if (!IsUserSymbol(v[i])) return false;
      params.push_back(SymName(v[i]));
    }
    return true;
  }

  Obj *DoLambda(Obj *expr, const vector<Obj *> &args, Env *env) {
    vector<string> params;
    if (args.size() < 2 || !ParamList(args[0], params)) throw ErrWithSExp("ERROR (LAMBDA format)", expr);
    return new LambdaProc("lambda", params, Cdr(Cdr(expr)), env);
  }

  Obj *DoLet(Obj *expr, const vector<Obj *> &args, Env *env) {
    if (args.size() < 2 || !IsList(args[0])) throw ErrWithSExp("ERROR (LET format)", expr);
    vector<Obj *> pairs = ToVector(args[0]);
    for (size_t i = 0; i < pairs.size(); i++) {
      if (pairs[i]->Kind() != K_CONS || !IsList(pairs[i])) throw ErrWithSExp("ERROR (LET format)", expr);
      vector<Obj *> pv = ToVector(pairs[i]);
      if (pv.size() != 2 || !IsUserSymbol(pv[0])) throw ErrWithSExp("ERROR (LET format)", expr);
    }
    Env *local = new Env(env);
    for (size_t i = 0; i < pairs.size(); i++) {
      vector<Obj *> pv = ToVector(pairs[i]);
      Obj *v = Eval(pv[1], env, false);
      if (v == NULL) throw ErrWithSExp("ERROR (no return value)", pv[1]);
      local->mVars[SymName(pv[0])] = v;
    }
    return EvalBody(args, 1, local);
  }

  Obj *DoSet(Obj *expr, const vector<Obj *> &args, Env *env) {
    if (args.size() != 2 || !IsUserSymbol(args[0])) throw ErrWithSExp("ERROR (SET! format)", expr);
    Obj *v = Eval(args[1], env, false);
    if (v == NULL) throw ErrWithSExp("ERROR (no return value)", args[1]);
    string name = SymName(args[0]);
    Env *owner = env->FindOwner(name);
    if (owner == NULL) owner = mGlobal;
    owner->mVars[name] = v;
    return v;
  }

  Obj *DoCond(Obj *expr, const vector<Obj *> &args, Env *env) {
    if (args.empty()) throw ErrWithSExp("ERROR (COND format)", expr);
    for (size_t i = 0; i < args.size(); i++) {
      if (args[i]->Kind() != K_CONS || !IsList(args[i])) throw ErrWithSExp("ERROR (COND format)", expr);
      if (ToVector(args[i]).size() < 2) throw ErrWithSExp("ERROR (COND format)", expr);
    }
    for (size_t i = 0; i < args.size(); i++) {
      vector<Obj *> clause = ToVector(args[i]);
      bool isElse = (i + 1 == args.size()) && IsSymbol(clause[0]) && SymName(clause[0]) == "else";
      if (!isElse) {
        Obj *test = Eval(clause[0], env, false);
        if (test == NULL) throw ErrWithSExp(PROJECT == 2 ? "ERROR (no return value)" : "ERROR (unbound test-condition)", clause[0]);
        if (test->IsNil()) continue;
      }
      return EvalBody(clause, 1, env);
    }
    return NULL;
  }

  // ---------- ordinary primitives ----------
  static bool IsNum(Obj *o) { return o->Kind() == K_INT || o->Kind() == K_FLOAT; }
  static double NumVal(Obj *o) {
    if (o->Kind() == K_INT) return static_cast<IntObj *>(o)->mValue;
    return static_cast<FloatObj *>(o)->mValue;
  }
  static string StrVal(Obj *o) { return static_cast<StringObj *>(o)->mValue; }

  bool Eqv(Obj *a, Obj *b) {
    if (a == b) return true;
    if (a->Kind() != b->Kind()) return false;
    switch (a->Kind()) {
      case K_INT:
        return static_cast<IntObj *>(a)->mValue == static_cast<IntObj *>(b)->mValue;
      case K_FLOAT:
        return static_cast<FloatObj *>(a)->mValue == static_cast<FloatObj *>(b)->mValue;
      case K_SYMBOL:
        return SymName(a) == SymName(b);
      case K_NIL:
      case K_T:
        return true;
      default:
        return false;
    }
  }

  bool Equal(Obj *a, Obj *b) {
    if (Eqv(a, b)) return true;
    if (a->Kind() == K_STRING && b->Kind() == K_STRING) return StrVal(a) == StrVal(b);
    if (a->Kind() == K_CONS && b->Kind() == K_CONS) return Equal(Car(a), Car(b)) && Equal(Cdr(a), Cdr(b));
    return false;
  }

  Obj *Arith(PrimProc *p, const vector<Obj *> &v) {
    bool allInt = true;
    for (size_t i = 0; i < v.size(); i++)
      if (v[i]->Kind() != K_INT) allInt = false;
    if (allInt) {
      int acc = static_cast<IntObj *>(v[0])->mValue;
      for (size_t i = 1; i < v.size(); i++) {
        int x = static_cast<IntObj *>(v[i])->mValue;
        if (p->mId == P_ADD) acc += x;
        else if (p->mId == P_SUB) acc -= x;
        else if (p->mId == P_MUL) acc *= x;
        else {
          if (x == 0) throw ErrWithName("ERROR (division by zero)", "/");
          acc /= x;
        }
      }
      return new IntObj(acc);
    }
    double acc = NumVal(v[0]);
    for (size_t i = 1; i < v.size(); i++) {
      double x = NumVal(v[i]);
      if (p->mId == P_ADD) acc += x;
      else if (p->mId == P_SUB) acc -= x;
      else if (p->mId == P_MUL) acc *= x;
      else {
        if (x == 0) throw ErrWithName("ERROR (division by zero)", "/");
        acc /= x;
      }
    }
    return new FloatObj(acc);
  }

  Obj *Compare(PrimProc *p, const vector<Obj *> &v) {
    bool res = true;
    for (size_t i = 0; i + 1 < v.size(); i++) {
      double a = NumVal(v[i]), b = NumVal(v[i + 1]);
      bool ok;
      switch (p->mId) {
        case P_GT: ok = a > b; break;
        case P_GE: ok = a >= b; break;
        case P_LT: ok = a < b; break;
        case P_LE: ok = a <= b; break;
        default: ok = a == b; break;
      }
      if (!ok) res = false;
    }
    return Bool(res);
  }

  Obj *StrCompare(PrimProc *p, const vector<Obj *> &v) {
    bool res = true;
    for (size_t i = 0; i + 1 < v.size(); i++) {
      string a = StrVal(v[i]), b = StrVal(v[i + 1]);
      bool ok;
      switch (p->mId) {
        case P_STRGT: ok = a > b; break;
        case P_STRLT: ok = a < b; break;
        default: ok = a == b; break;
      }
      if (!ok) res = false;
    }
    return Bool(res);
  }

  Obj *Compute(PrimProc *p, const vector<Obj *> &v, bool top) {
    switch (p->mId) {
      case P_CONS:
        return new ConsObj(v[0], v[1]);
      case P_LIST: {
        Obj *r = NilObj::Get();
        for (int i = (int)v.size() - 1; i >= 0; i--) r = new ConsObj(v[i], r);
        return r;
      }
      case P_CAR:
        return Car(v[0]);
      case P_CDR:
        return Cdr(v[0]);
      case P_ATOMP:
        return Bool(v[0]->IsAtom());
      case P_PAIRP:
        return Bool(v[0]->Kind() == K_CONS);
      case P_LISTP:
        return Bool(IsList(v[0]));
      case P_NULLP:
        return Bool(v[0]->IsNil());
      case P_INTEGERP:
        return Bool(v[0]->Kind() == K_INT);
      case P_REALP:
      case P_NUMBERP:
        return Bool(IsNum(v[0]));
      case P_STRINGP:
        return Bool(v[0]->Kind() == K_STRING);
      case P_BOOLEANP:
        return Bool(v[0]->Kind() == K_NIL || v[0]->Kind() == K_T);
      case P_SYMBOLP:
        return Bool(v[0]->Kind() == K_SYMBOL);
      case P_ADD:
      case P_SUB:
      case P_MUL:
      case P_DIV:
        return Arith(p, v);
      case P_NOT:
        return Bool(v[0]->IsNil());
      case P_GT:
      case P_GE:
      case P_LT:
      case P_LE:
      case P_EQ:
        return Compare(p, v);
      case P_STRAPPEND: {
        string s;
        for (size_t i = 0; i < v.size(); i++) s += StrVal(v[i]);
        return new StringObj(s, false);
      }
      case P_STRGT:
      case P_STRLT:
      case P_STREQ:
        return StrCompare(p, v);
      case P_EQV:
        return Bool(Eqv(v[0], v[1]));
      case P_EQUAL:
        return Bool(Equal(v[0], v[1]));
      case P_CLEAN:
        mGlobal->mVars.clear();
        if (mVerbose) mOut += "environment cleaned\n";
        return VoidObj::Get();
      case P_EXIT:
        mExit = true;
        return VoidObj::Get();
      case P_VERBOSE:
        mVerbose = !v[0]->IsNil();
        return Bool(mVerbose);
      case P_VERBOSEP:
        return Bool(mVerbose);
      case P_CREATE_ERR:
        return new StringObj(StrVal(v[0]), true);
      case P_ERRORP:
        return Bool(v[0]->Kind() == K_STRING && static_cast<StringObj *>(v[0])->mIsError);
      case P_READ:
        return DoRead();
      case P_WRITE:
        mOut += Printer::ToStringNoNewline(v[0]);
        return v[0];
      case P_DISPLAY:
        mOut += StrVal(v[0]);
        return v[0];
      case P_NEWLINE:
        mOut += "\n";
        return NilObj::Get();
      case P_SYM2STR:
        return new StringObj(SymName(v[0]), false);
      case P_NUM2STR:
        return new StringObj(v[0]->Repr(), false);
      case P_EVAL:
        return Eval(v[0], mGlobal, true);
      default:
        return NilObj::Get();
    }
  }

  Obj *DoRead() {
    try {
      Obj *o = mParser.ReadSExp();
      mScanner.FinishSExp();
      return o;
    } catch (EofError &) {
      return new StringObj("ERROR : END-OF-FILE encountered when there should be more input", true);
    } catch (SyntaxError &e) {
      mScanner.SkipLine();
      return new StringObj(e.mMsg, true);
    }
  }
};

// ============================================================
// Interpreter (main loop)
// ============================================================

class Interpreter {
public:
  explicit Interpreter(const string &src) : mScanner(src), mParser(mScanner), mEval(mScanner, mParser, mOut) {}

  void Run() {
    mScanner.SkipFirstLine();
    mOut += "Welcome to OurScheme!\n";
    while (true) {
      mOut += "\n> ";
      Obj *expr;
      try {
        expr = mParser.ReadSExp();
      } catch (EofError &e) {
        mOut += e.mMsg;
        break;
      } catch (SyntaxError &e) {
        mOut += e.mMsg + "\n";
        mScanner.SkipLine();
        continue;
      }
      mScanner.FinishSExp();
      if (PROJECT == 1) {
        if (IsExit(expr)) break;
        mOut += Printer::ToString(expr);
        continue;
      }
      try {
        Obj *v = mEval.EvalTop(expr);
        if (mEval.ExitRequested()) break;
        if (v == NULL) mOut += "ERROR (no return value) : " + Printer::ToString(expr);
        else if (v->Kind() != K_VOID) mOut += Printer::ToString(v);
      } catch (EvalError &e) {
        mOut += e.mMsg;
      }
      Flush();
    }
    mOut += "\nThanks for using OurScheme!";
    Flush();
  }

private:
  string mOut;
  Scanner mScanner;
  Parser mParser;
  Evaluator mEval;

  void Flush() {
    fputs(mOut.c_str(), stdout);
    mOut.clear();
  }

  static bool IsExit(Obj *o) {
    if (o->Kind() != K_CONS) return false;
    ConsObj *c = static_cast<ConsObj *>(o);
    return c->mCar->Kind() == K_SYMBOL && static_cast<SymbolObj *>(c->mCar)->mName == "exit" &&
           c->mCdr->IsNil();
  }
};

int main() {
  std::stringstream ss;
  ss << std::cin.rdbuf();
  Interpreter interp(ss.str());
  interp.Run();
  return 0;
}
