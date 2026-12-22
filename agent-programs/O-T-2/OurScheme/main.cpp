#ifndef PROJECT
#define PROJECT 4
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ===================== Data model =====================

class Node {
public:
  virtual ~Node() {}
  virtual bool IsAtom() const { return true; }
  virtual bool IsCons() const { return false; }
  virtual bool IsNil() const { return false; }
  virtual bool IsTrue() const { return false; }
  virtual bool IsInt() const { return false; }
  virtual bool IsFloat() const { return false; }
  virtual bool IsNumber() const { return IsInt() || IsFloat(); }
  virtual bool IsString() const { return false; }
  virtual bool IsSymbol() const { return false; }
  virtual bool IsProc() const { return false; }
  virtual bool IsErrorObj() const { return false; }
  virtual string AtomText() const = 0;
};

class NilNode : public Node {
public:
  bool IsNil() const { return true; }
  string AtomText() const { return "nil"; }
};

class TrueNode : public Node {
public:
  bool IsTrue() const { return true; }
  string AtomText() const { return "#t"; }
};

class IntNode : public Node {
public:
  long long mValue;
  explicit IntNode(long long v) : mValue(v) {}
  bool IsInt() const { return true; }
  string AtomText() const {
    char buf[64];
    sprintf(buf, "%lld", mValue);
    return buf;
  }
};

class FloatNode : public Node {
public:
  double mValue;
  explicit FloatNode(double v) : mValue(v) {}
  bool IsFloat() const { return true; }
  string AtomText() const {
    char buf[512];
    snprintf(buf, sizeof(buf), "%.3f", mValue);
    return buf;
  }
};

class StringNode : public Node {
public:
  string mValue;
  explicit StringNode(const string &v) : mValue(v) {}
  bool IsString() const { return true; }
  string AtomText() const { return "\"" + mValue + "\""; }
};

class SymbolNode : public Node {
public:
  string mName;
  explicit SymbolNode(const string &n) : mName(n) {}
  bool IsSymbol() const { return true; }
  string AtomText() const { return mName; }
};

class ErrorObjNode : public Node {
public:
  string mMessage;
  explicit ErrorObjNode(const string &m) : mMessage(m) {}
  bool IsErrorObj() const { return true; }
  string AtomText() const { return "\"" + mMessage + "\""; }
};

class ConsNode : public Node {
public:
  Node *mCar;
  Node *mCdr;
  ConsNode(Node *a, Node *d) : mCar(a), mCdr(d) {}
  bool IsAtom() const { return false; }
  bool IsCons() const { return true; }
  string AtomText() const { return ""; }
};

class Environment;

class ProcNode : public Node {
public:
  string mName;
  explicit ProcNode(const string &n) : mName(n) {}
  bool IsProc() const { return true; }
  virtual bool IsPrimitive() const { return false; }
  string AtomText() const { return "#<procedure " + mName + ">"; }
};

enum PrimOp {
  OP_CONS, OP_LIST, OP_QUOTE, OP_DEFINE, OP_CAR, OP_CDR,
  OP_ATOMP, OP_PAIRP, OP_LISTP, OP_NULLP, OP_INTEGERP, OP_REALP, OP_NUMBERP,
  OP_STRINGP, OP_BOOLEANP, OP_SYMBOLP,
  OP_ADD, OP_SUB, OP_MUL, OP_DIV,
  OP_NOT, OP_AND, OP_OR,
  OP_GT, OP_GE, OP_LT, OP_LE, OP_EQ,
  OP_STRAPPEND, OP_STRGT, OP_STRLT, OP_STREQ,
  OP_EQV, OP_EQUAL, OP_BEGIN, OP_IF, OP_COND, OP_CLEAN, OP_EXIT,
  OP_LAMBDA, OP_LET,
  OP_SET, OP_EVAL, OP_READ, OP_WRITE, OP_DISPLAY, OP_NEWLINE,
  OP_SYM2STR, OP_NUM2STR, OP_CREATE_ERR, OP_ERRP, OP_VERBOSE, OP_VERBOSEP
};

class PrimitiveNode : public ProcNode {
public:
  PrimOp mOp;
  int mMinArgs;
  int mMaxArgs;  // -1 = unlimited
  bool mSpecial;
  PrimitiveNode(const string &n, PrimOp op, int mn, int mx, bool sp)
      : ProcNode(n), mOp(op), mMinArgs(mn), mMaxArgs(mx), mSpecial(sp) {}
  bool IsPrimitive() const { return true; }
};

class LambdaNode : public ProcNode {
public:
  vector<string> mParams;
  vector<Node *> mBody;
  Environment *mEnv;
  LambdaNode(const string &n, const vector<string> &p, const vector<Node *> &b, Environment *e)
      : ProcNode(n), mParams(p), mBody(b), mEnv(e) {}
};

class Environment {
public:
  map<string, Node *> mTable;
  Environment *mParent;
  explicit Environment(Environment *p) : mParent(p) {}
  Node *Lookup(const string &name) {
    for (Environment *e = this; e != NULL; e = e->mParent) {
      map<string, Node *>::iterator it = e->mTable.find(name);
      if (it != e->mTable.end()) return it->second;
    }
    return NULL;
  }
  Environment *FindOwner(const string &name) {
    for (Environment *e = this; e != NULL; e = e->mParent)
      if (e->mTable.count(name)) return e;
    return NULL;
  }
  void Define(const string &name, Node *v) { mTable[name] = v; }
};

// ===================== Errors =====================

class SchemeException {
public:
  string mMessage;  // full text, ending with '\n'
  explicit SchemeException(const string &m) : mMessage(m) {}
  virtual ~SchemeException() {}
};

class SyntaxErrorException : public SchemeException {
public:
  bool mLineConsumed;
  SyntaxErrorException(const string &m, bool consumed) : SchemeException(m), mLineConsumed(consumed) {}
};

class EofException : public SchemeException {
public:
  EofException() : SchemeException("ERROR (no more input) : END-OF-FILE encountered") {}
};

class EvalException : public SchemeException {
public:
  explicit EvalException(const string &m) : SchemeException(m) {}
};

class ExitException {};

// ===================== Node factory =====================

class NodeFactory {
public:
  static Node *Nil() {
    static NilNode n;
    return &n;
  }
  static Node *True() {
    static TrueNode t;
    return &t;
  }
  static Node *Bool(bool b) { return b ? True() : Nil(); }
  static Node *Void() {
    static SymbolNode v("");
    return &v;
  }
  static Node *Cons(Node *a, Node *d) { return new ConsNode(a, d); }
  static Node *Symbol(const string &s) { return new SymbolNode(s); }
};

// ===================== Printer =====================

class Printer {
public:
  static string Spaces(int n) { return string(n, ' '); }

  static void Print(Node *n, int indent, string &out) {
    if (!n->IsCons()) {
      out += n->AtomText();
      out += "\n";
      return;
    }
    out += "( ";
    ConsNode *c = (ConsNode *)n;
    Print(c->mCar, indent + 2, out);
    Node *cur = c->mCdr;
    while (cur->IsCons()) {
      out += Spaces(indent + 2);
      Print(((ConsNode *)cur)->mCar, indent + 2, out);
      cur = ((ConsNode *)cur)->mCdr;
    }
    if (!cur->IsNil()) {
      out += Spaces(indent + 2) + ".\n";
      out += Spaces(indent + 2);
      Print(cur, indent + 2, out);
    }
    out += Spaces(indent) + ")\n";
  }

  static string ToString(Node *n) {
    string s;
    Print(n, 0, s);
    return s;
  }
};

// ===================== Lexer =====================

enum TokenType { T_LP, T_RP, T_DOT, T_QUOTE, T_STRING, T_INT, T_FLOAT, T_SYMBOL, T_NIL, T_TRUE, T_EOF };

class Token {
public:
  TokenType mType;
  string mText;   // raw source text
  string mValue;  // processed value (strings)
  int mLine;
  int mCol;
  Token() : mType(T_EOF), mLine(0), mCol(0) {}
};

class CharStream {
public:
  string mData;
  size_t mPos;
  int mLine;
  int mCol;
  CharStream() : mPos(0), mLine(1), mCol(0) {}
  void Load(istream &in) {
    stringstream ss;
    ss << in.rdbuf();
    mData = ss.str();
  }
  bool AtEnd() const { return mPos >= mData.size(); }
  int Peek() const { return AtEnd() ? -1 : (unsigned char)mData[mPos]; }
  int PeekAt(size_t off) const { return mPos + off >= mData.size() ? -1 : (unsigned char)mData[mPos + off]; }
  int Get() {
    if (AtEnd()) return -1;
    char c = mData[mPos++];
    if (c == '\n') {
      mLine++;
      mCol = 0;
    } else {
      mCol++;
    }
    return (unsigned char)c;
  }
  void ResetPosition() {
    mLine = 1;
    mCol = 0;
  }
  void SkipLine() {
    while (!AtEnd()) {
      int c = Get();
      if (c == '\n') break;
    }
    ResetPosition();
  }
};

class Lexer {
public:
  CharStream mStream;
  bool mHasPeek;
  Token mPeeked;

  Lexer() : mHasPeek(false) {}

  static bool IsWhite(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
  static bool IsDelimiter(int c) {
    return c == -1 || IsWhite(c) || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';';
  }

  void SkipWhiteAndComments() {
    while (!mStream.AtEnd()) {
      int c = mStream.Peek();
      if (IsWhite(c)) {
        mStream.Get();
      } else if (c == ';') {
        while (!mStream.AtEnd() && mStream.Peek() != '\n') mStream.Get();
      } else {
        break;
      }
    }
  }

  static bool IsIntText(const string &s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    if (i >= s.size()) return false;
    for (; i < s.size(); i++)
      if (!isdigit((unsigned char)s[i])) return false;
    return true;
  }

  static bool IsFloatText(const string &s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    int digits = 0, dots = 0;
    for (; i < s.size(); i++) {
      if (isdigit((unsigned char)s[i]))
        digits++;
      else if (s[i] == '.')
        dots++;
      else
        return false;
    }
    return digits > 0 && dots == 1;
  }

  Token ReadToken() {
    SkipWhiteAndComments();
    Token t;
    t.mLine = mStream.mLine;
    t.mCol = mStream.mCol + 1;
    if (mStream.AtEnd()) {
      t.mType = T_EOF;
      return t;
    }
    int c = mStream.Peek();
    if (c == '(') {
      mStream.Get();
      t.mType = T_LP;
      t.mText = "(";
      return t;
    }
    if (c == ')') {
      mStream.Get();
      t.mType = T_RP;
      t.mText = ")";
      return t;
    }
    if (c == '\'') {
      mStream.Get();
      t.mType = T_QUOTE;
      t.mText = "'";
      return t;
    }
    if (c == '"') return ReadString(t);
    string text;
    while (!IsDelimiter(mStream.Peek())) text += (char)mStream.Get();
    t.mText = text;
    if (text == ".")
      t.mType = T_DOT;
    else if (IsIntText(text))
      t.mType = T_INT;
    else if (IsFloatText(text))
      t.mType = T_FLOAT;
    else if (text == "#t" || text == "t")
      t.mType = T_TRUE;
    else if (text == "nil" || text == "#f")
      t.mType = T_NIL;
    else
      t.mType = T_SYMBOL;
    return t;
  }

  Token ReadString(Token &t) {
    mStream.Get();
    string raw = "\"", val;
    while (true) {
      int c = mStream.Peek();
      if (c == -1 || c == '\n') {
        char buf[200];
        sprintf(buf, "ERROR (no closing quote) : END-OF-LINE encountered at Line %d Column %d\n", mStream.mLine,
                mStream.mCol + 1);
        throw SyntaxErrorException(buf, false);
      }
      mStream.Get();
      raw += (char)c;
      if (c == '"') break;
      if (c == '\\') {
        int n = mStream.Peek();
        if (n == 'n' || n == 't' || n == '"' || n == '\\') {
          mStream.Get();
          raw += (char)n;
          if (n == 'n')
            val += '\n';
          else if (n == 't')
            val += '\t';
          else
            val += (char)n;
          continue;
        }
        val += '\\';
        continue;
      }
      val += (char)c;
    }
    t.mType = T_STRING;
    t.mText = raw;
    t.mValue = val;
    return t;
  }

  Token Next() {
    if (mHasPeek) {
      mHasPeek = false;
      return mPeeked;
    }
    return ReadToken();
  }

  Token &Peek() {
    if (!mHasPeek) {
      mPeeked = ReadToken();
      mHasPeek = true;
    }
    return mPeeked;
  }

  // After a complete S-expression: if rest of line is blank/comment, consume it.
  void FinishSexpLine() {
    mHasPeek = false;
    size_t p = mStream.mPos;
    const string &d = mStream.mData;
    while (p < d.size() && (d[p] == ' ' || d[p] == '\t' || d[p] == '\r')) p++;
    if (p >= d.size()) {
      mStream.mPos = p;
      mStream.ResetPosition();
      return;
    }
    if (d[p] == '\n' || d[p] == ';') {
      while (p < d.size() && d[p] != '\n') p++;
      if (p < d.size()) p++;
      mStream.mPos = p;
    }
    mStream.ResetPosition();
  }

  void SkipErrorLine() {
    mHasPeek = false;
    mStream.SkipLine();
  }
};

// ===================== Parser =====================

class Parser {
public:
  Lexer &mLexer;
  explicit Parser(Lexer &l) : mLexer(l) {}

  static string TokenMsg(const string &expect, const Token &t) {
    char buf[100];
    sprintf(buf, "Line %d Column %d is >>", t.mLine, t.mCol);
    return "ERROR (unexpected token) : " + expect + " expected when token at " + buf + t.mText + "<<\n";
  }

  Node *ReadSexp() {
    Token t = mLexer.Next();
    return ReadFrom(t);
  }

  Node *ReadFrom(Token &t) {
    switch (t.mType) {
      case T_EOF:
        throw EofException();
      case T_RP:
      case T_DOT:
        throw SyntaxErrorException(TokenMsg("atom or '('", t), false);
      case T_QUOTE: {
        Node *inner = ReadSexp();
        return NodeFactory::Cons(NodeFactory::Symbol("quote"), NodeFactory::Cons(inner, NodeFactory::Nil()));
      }
      case T_STRING:
        return new StringNode(t.mValue);
      case T_INT:
        return new IntNode(atoll(t.mText.c_str()));
      case T_FLOAT:
        return new FloatNode(atof(t.mText.c_str()));
      case T_TRUE:
        return NodeFactory::True();
      case T_NIL:
        return NodeFactory::Nil();
      case T_SYMBOL:
        return NodeFactory::Symbol(t.mText);
      case T_LP:
        return ReadListRest();
    }
    return NodeFactory::Nil();
  }

  Node *ReadListRest() {
    Token &p = mLexer.Peek();
    if (p.mType == T_RP) {
      mLexer.Next();
      return NodeFactory::Nil();
    }
    Node *first = ReadSexp();
    ConsNode *head = new ConsNode(first, NodeFactory::Nil());
    ConsNode *tail = head;
    while (true) {
      Token &q = mLexer.Peek();
      if (q.mType == T_RP) {
        mLexer.Next();
        break;
      }
      if (q.mType == T_DOT) {
        mLexer.Next();
        Node *rest = ReadSexp();
        tail->mCdr = rest;
        Token r = mLexer.Next();
        if (r.mType == T_EOF) throw EofException();
        if (r.mType != T_RP) throw SyntaxErrorException(TokenMsg("')'", r), false);
        break;
      }
      Node *elem = ReadSexp();
      ConsNode *nc = new ConsNode(elem, NodeFactory::Nil());
      tail->mCdr = nc;
      tail = nc;
    }
    return head;
  }
};

// ===================== Evaluator =====================

class Evaluator {
public:
  Environment *mGlobal;
  Lexer &mLexer;
  Parser &mParser;
  string &mOut;
  bool mVerbose;
  map<string, PrimitiveNode *> mPrimitives;

  Evaluator(Lexer &l, Parser &p, string &out) : mLexer(l), mParser(p), mOut(out), mVerbose(true) {
    mGlobal = new Environment(NULL);
    RegisterPrimitives();
    ResetGlobal();
  }

  void AddPrim(const string &n, PrimOp op, int mn, int mx, bool sp) {
    mPrimitives[n] = new PrimitiveNode(n, op, mn, mx, sp);
  }

  void RegisterPrimitives() {
    AddPrim("cons", OP_CONS, 2, 2, false);
    AddPrim("list", OP_LIST, 0, -1, false);
    AddPrim("quote", OP_QUOTE, 1, 1, true);
    AddPrim("define", OP_DEFINE, 2, -1, true);
    AddPrim("car", OP_CAR, 1, 1, false);
    AddPrim("cdr", OP_CDR, 1, 1, false);
    AddPrim("atom?", OP_ATOMP, 1, 1, false);
    AddPrim("pair?", OP_PAIRP, 1, 1, false);
    AddPrim("list?", OP_LISTP, 1, 1, false);
    AddPrim("null?", OP_NULLP, 1, 1, false);
    AddPrim("integer?", OP_INTEGERP, 1, 1, false);
    AddPrim("real?", OP_REALP, 1, 1, false);
    AddPrim("number?", OP_NUMBERP, 1, 1, false);
    AddPrim("string?", OP_STRINGP, 1, 1, false);
    AddPrim("boolean?", OP_BOOLEANP, 1, 1, false);
    AddPrim("symbol?", OP_SYMBOLP, 1, 1, false);
    AddPrim("+", OP_ADD, 2, -1, false);
    AddPrim("-", OP_SUB, 2, -1, false);
    AddPrim("*", OP_MUL, 2, -1, false);
    AddPrim("/", OP_DIV, 2, -1, false);
    AddPrim("not", OP_NOT, 1, 1, false);
    AddPrim("and", OP_AND, 2, -1, true);
    AddPrim("or", OP_OR, 2, -1, true);
    AddPrim(">", OP_GT, 2, -1, false);
    AddPrim(">=", OP_GE, 2, -1, false);
    AddPrim("<", OP_LT, 2, -1, false);
    AddPrim("<=", OP_LE, 2, -1, false);
    AddPrim("=", OP_EQ, 2, -1, false);
    AddPrim("string-append", OP_STRAPPEND, 2, -1, false);
    AddPrim("string>?", OP_STRGT, 2, -1, false);
    AddPrim("string<?", OP_STRLT, 2, -1, false);
    AddPrim("string=?", OP_STREQ, 2, -1, false);
    AddPrim("eqv?", OP_EQV, 2, 2, false);
    AddPrim("equal?", OP_EQUAL, 2, 2, false);
    AddPrim("begin", OP_BEGIN, 1, -1, true);
    AddPrim("if", OP_IF, 2, 3, true);
    AddPrim("cond", OP_COND, 1, -1, true);
    AddPrim("clean-environment", OP_CLEAN, 0, 0, true);
    AddPrim("exit", OP_EXIT, 0, 0, true);
#if PROJECT >= 3
    AddPrim("lambda", OP_LAMBDA, 1, -1, true);
    AddPrim("let", OP_LET, 1, -1, true);
#endif
#if PROJECT >= 4
    AddPrim("set!", OP_SET, 2, 2, true);
    AddPrim("eval", OP_EVAL, 1, 1, false);
    AddPrim("read", OP_READ, 0, 0, false);
    AddPrim("write", OP_WRITE, 1, 1, false);
    AddPrim("display-string", OP_DISPLAY, 1, 1, false);
    AddPrim("newline", OP_NEWLINE, 0, 0, false);
    AddPrim("symbol->string", OP_SYM2STR, 1, 1, false);
    AddPrim("number->string", OP_NUM2STR, 1, 1, false);
    AddPrim("create-error-object", OP_CREATE_ERR, 1, 1, false);
    AddPrim("error-object?", OP_ERRP, 1, 1, false);
    AddPrim("verbose", OP_VERBOSE, 1, 1, false);
    AddPrim("verbose?", OP_VERBOSEP, 0, 0, false);
#endif
  }

  void ResetGlobal() {
    mGlobal->mTable.clear();
    for (map<string, PrimitiveNode *>::iterator it = mPrimitives.begin(); it != mPrimitives.end(); ++it)
      mGlobal->Define(it->first, it->second);
  }

  bool IsBuiltinName(const string &n) const { return mPrimitives.count(n) > 0; }

  // ---- helpers ----
  static bool IsProperList(Node *n) {
    while (n->IsCons()) n = ((ConsNode *)n)->mCdr;
    return n->IsNil();
  }
  static vector<Node *> ToVector(Node *n) {
    vector<Node *> v;
    while (n->IsCons()) {
      v.push_back(((ConsNode *)n)->mCar);
      n = ((ConsNode *)n)->mCdr;
    }
    return v;
  }
  static Node *Car(Node *n) { return ((ConsNode *)n)->mCar; }
  static Node *Cdr(Node *n) { return ((ConsNode *)n)->mCdr; }

  static EvalException ErrWithNode(const string &prefix, Node *n) {
    return EvalException("ERROR (" + prefix + ") : " + Printer::ToString(n));
  }
  static EvalException ErrPlain(const string &text) { return EvalException("ERROR (" + text + ")\n"); }
  static EvalException ErrSymbol(const string &prefix, const string &sym) {
    return EvalException("ERROR (" + prefix + ") : " + sym + "\n");
  }

  // ---- top-level ----
  void EvalTop(Node *expr) {
    Node *v = Eval(expr, mGlobal, true);
    if (v == NULL) throw ErrWithNode("no return value", expr);
    if (v == NodeFactory::Void()) return;
    mOut += Printer::ToString(v);
  }

  Node *EvalValue(Node *expr, Environment *env, const string &errKind) {
    Node *v = Eval(expr, env, false);
#if PROJECT <= 2
    if (v == NULL) throw ErrWithNode("no return value", expr);
#endif
    if (v == NULL) throw ErrWithNode(errKind, expr);
    return v;
  }

  Node *Eval(Node *expr, Environment *env, bool top) {
    if (expr->IsSymbol()) {
      Node *v = env->Lookup(((SymbolNode *)expr)->mName);
      if (v == NULL) throw ErrSymbol("unbound symbol", ((SymbolNode *)expr)->mName);
      return v;
    }
    if (!expr->IsCons()) return expr;
    if (!IsProperList(expr)) throw ErrWithNode("non-list", expr);

    Node *head = Car(expr);
    Node *fn = NULL;
    if (head->IsSymbol()) {
      fn = env->Lookup(((SymbolNode *)head)->mName);
      if (fn == NULL) throw ErrSymbol("unbound symbol", ((SymbolNode *)head)->mName);
      if (!fn->IsProc()) throw ErrWithNode("attempt to apply non-function", fn);
    } else if (head->IsCons()) {
      fn = Eval(head, env, false);
      if (fn == NULL) throw ErrWithNode("no return value", head);
      if (!fn->IsProc()) throw ErrWithNode("attempt to apply non-function", fn);
    } else {
      throw ErrWithNode("attempt to apply non-function", head);
    }

    vector<Node *> argExprs = ToVector(Cdr(expr));
    ProcNode *proc = (ProcNode *)fn;
    if (proc->IsPrimitive()) {
      PrimitiveNode *prim = (PrimitiveNode *)proc;
      if (prim->mSpecial) return EvalSpecial(prim, expr, argExprs, env, top);
      CheckArgCount(prim, (int)argExprs.size());
      vector<Node *> args;
      for (size_t i = 0; i < argExprs.size(); i++) args.push_back(EvalValue(argExprs[i], env, "unbound parameter"));
      return ApplyPrimitive(prim, args, env);
    }
    LambdaNode *lam = (LambdaNode *)proc;
    if (argExprs.size() != lam->mParams.size()) throw ErrSymbol("incorrect number of arguments", lam->mName);
    vector<Node *> args;
    for (size_t i = 0; i < argExprs.size(); i++) args.push_back(EvalValue(argExprs[i], env, "unbound parameter"));
    return ApplyLambda(lam, args);
  }

  // OurScheme functions do not capture closures; free variables resolve in the global environment.
  Node *ApplyLambda(LambdaNode *lam, const vector<Node *> &args) {
    Environment local(mGlobal);
    for (size_t i = 0; i < args.size(); i++) local.Define(lam->mParams[i], args[i]);
    Node *result = NULL;
    for (size_t i = 0; i < lam->mBody.size(); i++) result = Eval(lam->mBody[i], &local, false);
    return result;
  }

  void CheckArgCount(PrimitiveNode *prim, int n) {
    if (n < prim->mMinArgs || (prim->mMaxArgs >= 0 && n > prim->mMaxArgs))
      throw ErrSymbol("incorrect number of arguments", prim->mName);
  }

  // ---- special forms ----
  Node *EvalSpecial(PrimitiveNode *prim, Node *expr, vector<Node *> &a, Environment *env, bool top) {
    switch (prim->mOp) {
      case OP_QUOTE:
        CheckArgCount(prim, (int)a.size());
        return a[0];
      case OP_DEFINE:
        return EvalDefine(expr, a, env, top);
      case OP_CLEAN:
        if (!top) throw ErrPlain("level of CLEAN-ENVIRONMENT");
        CheckArgCount(prim, (int)a.size());
        ResetGlobal();
        if (mVerbose) mOut += "environment cleaned\n";
        return NodeFactory::Void();
      case OP_EXIT:
        if (!top) throw ErrPlain("level of EXIT");
        CheckArgCount(prim, (int)a.size());
        throw ExitException();
      case OP_IF: {
        CheckArgCount(prim, (int)a.size());
        Node *c = EvalValue(a[0], env, "unbound test-condition");
        if (!c->IsNil()) return Eval(a[1], env, false);
        if (a.size() == 3) return Eval(a[2], env, false);
        return NULL;
      }
      case OP_COND:
        return EvalCond(expr, a, env);
      case OP_AND: {
        CheckArgCount(prim, (int)a.size());
        Node *v = NULL;
        for (size_t i = 0; i < a.size(); i++) {
          v = EvalValue(a[i], env, "unbound condition");
          if (v->IsNil()) return v;
        }
        return v;
      }
      case OP_OR: {
        CheckArgCount(prim, (int)a.size());
        Node *v = NULL;
        for (size_t i = 0; i < a.size(); i++) {
          v = EvalValue(a[i], env, "unbound condition");
          if (!v->IsNil()) return v;
        }
        return v;
      }
      case OP_BEGIN: {
        CheckArgCount(prim, (int)a.size());
        Node *v = NULL;
        for (size_t i = 0; i < a.size(); i++) v = Eval(a[i], env, false);
        return v;
      }
      case OP_LAMBDA:
        return EvalLambda(expr, a, env);
      case OP_LET:
        return EvalLet(expr, a, env);
      case OP_SET: {
        if (a.size() != 2 || !a[0]->IsSymbol()) throw ErrWithNode("SET! format", expr);
        Node *v = EvalValue(a[1], env, "no return value");
        const string &name = ((SymbolNode *)a[0])->mName;
        Environment *owner = env->FindOwner(name);
        if (owner == NULL) owner = mGlobal;
        owner->Define(name, v);
        return v;
      }
      default:
        break;
    }
    return NULL;
  }

  Node *EvalDefine(Node *expr, vector<Node *> &a, Environment *env, bool top) {
    if (!top) throw ErrPlain("level of DEFINE");
    if (a.size() < 2) throw ErrWithNode("DEFINE format", expr);
    if (a[0]->IsSymbol()) {
      const string &name = ((SymbolNode *)a[0])->mName;
      if (a.size() != 2 || IsBuiltinName(name)) throw ErrWithNode("DEFINE format", expr);
      Node *v = EvalValue(a[1], env, "no return value");
      mGlobal->Define(name, v);
      if (mVerbose) mOut += name + " defined\n";
      return NodeFactory::Void();
    }
#if PROJECT >= 3
    if (a[0]->IsCons() && IsProperList(a[0])) {
      vector<Node *> sig = ToVector(a[0]);
      if (!sig[0]->IsSymbol()) throw ErrWithNode("DEFINE format", expr);
      const string &name = ((SymbolNode *)sig[0])->mName;
      if (IsBuiltinName(name)) throw ErrWithNode("DEFINE format", expr);
      vector<string> params;
      for (size_t i = 1; i < sig.size(); i++) {
        if (!sig[i]->IsSymbol()) throw ErrWithNode("DEFINE format", expr);
        params.push_back(((SymbolNode *)sig[i])->mName);
      }
      vector<Node *> body(a.begin() + 1, a.end());
      mGlobal->Define(name, new LambdaNode(name, params, body, env));
      if (mVerbose) mOut += name + " defined\n";
      return NodeFactory::Void();
    }
#endif
    throw ErrWithNode("DEFINE format", expr);
  }

  Node *EvalCond(Node *expr, vector<Node *> &a, Environment *env) {
    if (a.empty()) throw ErrWithNode("COND format", expr);
    for (size_t i = 0; i < a.size(); i++) {
      if (!a[i]->IsCons() || !IsProperList(a[i])) throw ErrWithNode("COND format", expr);
      if (ToVector(a[i]).size() < 2) throw ErrWithNode("COND format", expr);
    }
    for (size_t i = 0; i < a.size(); i++) {
      vector<Node *> clause = ToVector(a[i]);
      bool pass;
      if (i == a.size() - 1 && clause[0]->IsSymbol() && ((SymbolNode *)clause[0])->mName == "else") {
        pass = true;
      } else {
        Node *t = EvalValue(clause[0], env, "unbound condition");
        pass = !t->IsNil();
      }
      if (pass) {
        Node *v = NULL;
        for (size_t j = 1; j < clause.size(); j++) v = Eval(clause[j], env, false);
        return v;
      }
    }
    return NULL;
  }

  Node *EvalLambda(Node *expr, vector<Node *> &a, Environment *env) {
    if (a.size() < 2) throw ErrWithNode("LAMBDA format", expr);
    if (!a[0]->IsNil() && !(a[0]->IsCons() && IsProperList(a[0]))) throw ErrWithNode("LAMBDA format", expr);
    vector<Node *> ps = ToVector(a[0]);
    vector<string> params;
    for (size_t i = 0; i < ps.size(); i++) {
      if (!ps[i]->IsSymbol()) throw ErrWithNode("LAMBDA format", expr);
      params.push_back(((SymbolNode *)ps[i])->mName);
    }
    vector<Node *> body(a.begin() + 1, a.end());
    return new LambdaNode("lambda", params, body, env);
  }

  Node *EvalLet(Node *expr, vector<Node *> &a, Environment *env) {
    if (a.size() < 2) throw ErrWithNode("LET format", expr);
    if (!a[0]->IsNil() && !(a[0]->IsCons() && IsProperList(a[0]))) throw ErrWithNode("LET format", expr);
    vector<Node *> bs = ToVector(a[0]);
    for (size_t i = 0; i < bs.size(); i++) {
      if (!bs[i]->IsCons() || !IsProperList(bs[i])) throw ErrWithNode("LET format", expr);
      vector<Node *> b = ToVector(bs[i]);
      if (b.size() != 2 || !b[0]->IsSymbol() || IsBuiltinName(((SymbolNode *)b[0])->mName))
        throw ErrWithNode("LET format", expr);
    }
    Environment *local = new Environment(env);
    for (size_t i = 0; i < bs.size(); i++) {
      vector<Node *> b = ToVector(bs[i]);
      Node *v = EvalValue(b[1], env, "no return value");
      local->Define(((SymbolNode *)b[0])->mName, v);
    }
    Node *v = NULL;
    for (size_t i = 1; i < a.size(); i++) v = Eval(a[i], local, false);
    return v;
  }

  // ---- primitives ----
  static EvalException TypeErr(PrimitiveNode *p, Node *n) { return ErrWithNode(p->mName + " with incorrect argument type", n); }

  static double NumVal(Node *n) { return n->IsInt() ? (double)((IntNode *)n)->mValue : ((FloatNode *)n)->mValue; }

  static bool Eqv(Node *a, Node *b) {
    if (a == b) return true;
    if (a->IsInt() && b->IsInt()) return ((IntNode *)a)->mValue == ((IntNode *)b)->mValue;
    if (a->IsFloat() && b->IsFloat()) return ((FloatNode *)a)->mValue == ((FloatNode *)b)->mValue;
    if (a->IsSymbol() && b->IsSymbol()) return ((SymbolNode *)a)->mName == ((SymbolNode *)b)->mName;
    if (a->IsNil() && b->IsNil()) return true;
    if (a->IsTrue() && b->IsTrue()) return true;
    return false;
  }

  static bool Equal(Node *a, Node *b) {
    if (Eqv(a, b)) return true;
    if (a->IsString() && b->IsString()) return ((StringNode *)a)->mValue == ((StringNode *)b)->mValue;
    if (a->IsCons() && b->IsCons()) return Equal(Car(a), Car(b)) && Equal(Cdr(a), Cdr(b));
    return false;
  }

  Node *Arith(PrimitiveNode *p, vector<Node *> &args) {
    bool allInt = true;
    for (size_t i = 0; i < args.size(); i++) {
      if (!args[i]->IsNumber()) throw TypeErr(p, args[i]);
      if (!args[i]->IsInt()) allInt = false;
    }
    if (allInt) {
      long long acc = ((IntNode *)args[0])->mValue;
      for (size_t i = 1; i < args.size(); i++) {
        long long v = ((IntNode *)args[i])->mValue;
        switch (p->mOp) {
          case OP_ADD: acc += v; break;
          case OP_SUB: acc -= v; break;
          case OP_MUL: acc *= v; break;
          default:
            if (v == 0) throw ErrSymbol("division by zero", "/");
            acc /= v;
        }
      }
      return new IntNode(acc);
    }
    double acc = NumVal(args[0]);
    for (size_t i = 1; i < args.size(); i++) {
      double v = NumVal(args[i]);
      switch (p->mOp) {
        case OP_ADD: acc += v; break;
        case OP_SUB: acc -= v; break;
        case OP_MUL: acc *= v; break;
        default:
          if (v == 0) throw ErrSymbol("division by zero", "/");
          acc /= v;
      }
    }
    return new FloatNode(acc);
  }

  Node *NumCompare(PrimitiveNode *p, vector<Node *> &args) {
    for (size_t i = 0; i < args.size(); i++)
      if (!args[i]->IsNumber()) throw TypeErr(p, args[i]);
    bool ok = true;
    for (size_t i = 0; i + 1 < args.size(); i++) {
      double x = NumVal(args[i]), y = NumVal(args[i + 1]);
      bool r;
      switch (p->mOp) {
        case OP_GT: r = x > y; break;
        case OP_GE: r = x >= y; break;
        case OP_LT: r = x < y; break;
        case OP_LE: r = x <= y; break;
        default: r = x == y;
      }
      if (!r) ok = false;
    }
    return NodeFactory::Bool(ok);
  }

  Node *StrCompare(PrimitiveNode *p, vector<Node *> &args) {
    for (size_t i = 0; i < args.size(); i++)
      if (!args[i]->IsString()) throw TypeErr(p, args[i]);
    bool ok = true;
    for (size_t i = 0; i + 1 < args.size(); i++) {
      const string &x = ((StringNode *)args[i])->mValue, &y = ((StringNode *)args[i + 1])->mValue;
      bool r;
      switch (p->mOp) {
        case OP_STRGT: r = x > y; break;
        case OP_STRLT: r = x < y; break;
        default: r = x == y;
      }
      if (!r) ok = false;
    }
    return NodeFactory::Bool(ok);
  }

  Node *ApplyPrimitive(PrimitiveNode *p, vector<Node *> &args, Environment *env) {
    switch (p->mOp) {
      case OP_CONS:
        return NodeFactory::Cons(args[0], args[1]);
      case OP_LIST: {
        Node *r = NodeFactory::Nil();
        for (int i = (int)args.size() - 1; i >= 0; i--) r = NodeFactory::Cons(args[i], r);
        return r;
      }
      case OP_CAR:
        if (!args[0]->IsCons()) throw TypeErr(p, args[0]);
        return Car(args[0]);
      case OP_CDR:
        if (!args[0]->IsCons()) throw TypeErr(p, args[0]);
        return Cdr(args[0]);
      case OP_ATOMP: return NodeFactory::Bool(args[0]->IsAtom());
      case OP_PAIRP: return NodeFactory::Bool(args[0]->IsCons());
      case OP_LISTP: return NodeFactory::Bool(IsProperList(args[0]));
      case OP_NULLP: return NodeFactory::Bool(args[0]->IsNil());
      case OP_INTEGERP: return NodeFactory::Bool(args[0]->IsInt());
      case OP_REALP:
      case OP_NUMBERP: return NodeFactory::Bool(args[0]->IsNumber());
      case OP_STRINGP: return NodeFactory::Bool(args[0]->IsString());
      case OP_BOOLEANP: return NodeFactory::Bool(args[0]->IsNil() || args[0]->IsTrue());
      case OP_SYMBOLP: return NodeFactory::Bool(args[0]->IsSymbol());
      case OP_ADD:
      case OP_SUB:
      case OP_MUL:
      case OP_DIV: return Arith(p, args);
      case OP_NOT: return NodeFactory::Bool(args[0]->IsNil());
      case OP_GT:
      case OP_GE:
      case OP_LT:
      case OP_LE:
      case OP_EQ: return NumCompare(p, args);
      case OP_STRAPPEND: {
        string s;
        for (size_t i = 0; i < args.size(); i++) {
          if (!args[i]->IsString()) throw TypeErr(p, args[i]);
          s += ((StringNode *)args[i])->mValue;
        }
        return new StringNode(s);
      }
      case OP_STRGT:
      case OP_STRLT:
      case OP_STREQ: return StrCompare(p, args);
      case OP_EQV: return NodeFactory::Bool(Eqv(args[0], args[1]));
      case OP_EQUAL: return NodeFactory::Bool(Equal(args[0], args[1]));
      case OP_EVAL: return Eval(args[0], env, true);
      case OP_READ: {
        try {
          Node *n = mParser.ReadSexp();
          mLexer.FinishSexpLine();
          return n;
        } catch (SyntaxErrorException &e) {
          mLexer.SkipErrorLine();
          string m = e.mMessage;
          if (!m.empty() && m[m.size() - 1] == '\n') m.erase(m.size() - 1);
          return new ErrorObjNode(m);
        }
      }
      case OP_WRITE:
        mOut += Printer::ToString(args[0]);
        mOut.erase(mOut.size() - 1);
        return args[0];
      case OP_DISPLAY:
        if (args[0]->IsString())
          mOut += ((StringNode *)args[0])->mValue;
        else if (args[0]->IsErrorObj())
          mOut += ((ErrorObjNode *)args[0])->mMessage;
        else
          throw TypeErr(p, args[0]);
        return args[0];
      case OP_NEWLINE:
        mOut += "\n";
        return NodeFactory::Nil();
      case OP_SYM2STR:
        if (!args[0]->IsSymbol()) throw TypeErr(p, args[0]);
        return new StringNode(((SymbolNode *)args[0])->mName);
      case OP_NUM2STR:
        if (!args[0]->IsNumber()) throw TypeErr(p, args[0]);
        return new StringNode(args[0]->AtomText());
      case OP_CREATE_ERR:
        if (!args[0]->IsString()) throw TypeErr(p, args[0]);
        return new ErrorObjNode(((StringNode *)args[0])->mValue);
      case OP_ERRP: return NodeFactory::Bool(args[0]->IsErrorObj());
      case OP_VERBOSE:
        mVerbose = !args[0]->IsNil();
        return NodeFactory::Bool(mVerbose);
      case OP_VERBOSEP: return NodeFactory::Bool(mVerbose);
      default: break;
    }
    (void)env;
    return NodeFactory::Nil();
  }
};

// ===================== Interpreter =====================

class Interpreter {
public:
  Lexer mLexer;
  Parser mParser;
  string mOut;
  Evaluator mEvaluator;

  Interpreter() : mParser(mLexer), mEvaluator(mLexer, mParser, mOut) {}

  static bool IsExitForm(Node *n) {
    if (!n->IsCons()) return false;
    ConsNode *c = (ConsNode *)n;
    return c->mCar->IsSymbol() && ((SymbolNode *)c->mCar)->mName == "exit" && c->mCdr->IsNil();
  }

  void Flush() {
    fputs(mOut.c_str(), stdout);
    mOut.clear();
  }

  void Run() {
    mLexer.mStream.Load(cin);
    mLexer.mStream.SkipLine();  // test number line
    mOut += "Welcome to OurScheme!\n\n";
    while (true) {
      mOut += "> ";
      try {
        Node *sexp = mParser.ReadSexp();
        mLexer.FinishSexpLine();
#if PROJECT == 1
        if (IsExitForm(sexp)) break;
        mOut += Printer::ToString(sexp);
#else
        mEvaluator.EvalTop(sexp);
#endif
      } catch (EofException &e) {
        mOut += e.mMessage;
        break;
      } catch (SyntaxErrorException &e) {
        mOut += e.mMessage;
        mLexer.SkipErrorLine();
      } catch (EvalException &e) {
        mOut += e.mMessage;
      } catch (ExitException &) {
        break;
      }
      mOut += "\n";
      Flush();
    }
    mOut += "\nThanks for using OurScheme!";
    Flush();
  }
};

int main() {
  Interpreter interp;
  interp.Run();
  return 0;
}
