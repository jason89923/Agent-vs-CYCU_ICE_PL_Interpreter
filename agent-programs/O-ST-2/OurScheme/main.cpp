#define PROJECT 2

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

// ============================================================ Nodes

enum NodeType { INT_NODE, FLOAT_NODE, STRING_NODE, SYMBOL_NODE, NIL_NODE, T_NODE,
                CONS_NODE, PROC_NODE, ERROR_NODE };

class Node {
public:
  virtual ~Node() {}
  virtual NodeType Type() const = 0;
  virtual string AtomText() const { return ""; }
  bool IsAtom() const { return Type() != CONS_NODE; }
  bool IsNil() const { return Type() == NIL_NODE; }
  bool IsNumber() const { return Type() == INT_NODE || Type() == FLOAT_NODE; }
  bool IsStringLike() const { return Type() == STRING_NODE || Type() == ERROR_NODE; }
};

class IntNode : public Node {
public:
  int mValue;
  explicit IntNode(int v) : mValue(v) {}
  NodeType Type() const { return INT_NODE; }
  string AtomText() const { return to_string(mValue); }
};

class FloatNode : public Node {
public:
  double mValue;
  explicit FloatNode(double v) : mValue(v) {}
  NodeType Type() const { return FLOAT_NODE; }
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
  NodeType Type() const { return STRING_NODE; }
  string AtomText() const { return "\"" + mValue + "\""; }
};

class ErrorObjectNode : public StringNode {
public:
  explicit ErrorObjectNode(const string &v) : StringNode(v) {}
  NodeType Type() const { return ERROR_NODE; }
};

class SymbolNode : public Node {
public:
  string mName;
  explicit SymbolNode(const string &n) : mName(n) {}
  NodeType Type() const { return SYMBOL_NODE; }
  string AtomText() const { return mName; }
};

class NilNode : public Node {
public:
  NodeType Type() const { return NIL_NODE; }
  string AtomText() const { return "nil"; }
  static NilNode *Get() {
    static NilNode instance;
    return &instance;
  }
};

class TNode : public Node {
public:
  NodeType Type() const { return T_NODE; }
  string AtomText() const { return "#t"; }
  static TNode *Get() {
    static TNode instance;
    return &instance;
  }
};

class ConsNode : public Node {
public:
  Node *mCar;
  Node *mCdr;
  ConsNode(Node *a, Node *d) : mCar(a), mCdr(d) {}
  NodeType Type() const { return CONS_NODE; }
};

class Environment;

class ProcNode : public Node {
public:
  string mName;
  explicit ProcNode(const string &n) : mName(n) {}
  NodeType Type() const { return PROC_NODE; }
  string AtomText() const { return "#<procedure " + mName + ">"; }
  virtual bool IsPrimitive() const = 0;
};

class LambdaNode : public ProcNode {
public:
  vector<string> mParams;
  vector<Node *> mBody;
  Environment *mEnv;
  LambdaNode(const string &n, const vector<string> &p, const vector<Node *> &b, Environment *e)
      : ProcNode(n), mParams(p), mBody(b), mEnv(e) {}
  bool IsPrimitive() const { return false; }
};

// ============================================================ Errors

class SchemeError {
public:
  string mText;  // full text, ends with newline
  explicit SchemeError(const string &t) : mText(t) {}
  virtual ~SchemeError() {}
};

class SyntaxError : public SchemeError {
public:
  explicit SyntaxError(const string &msg) : SchemeError(msg) {}
};

class EofError {
public:
};

class ExitSignal {
public:
};

// ============================================================ Printer

class Printer {
public:
  static string Spaces(int n) { return string(n, ' '); }

  static void Pretty(Node *n, int indent, string &out) {
    if (n->IsAtom()) {
      out += n->AtomText();
      out += "\n";
      return;
    }
    ConsNode *c = (ConsNode *)n;
    out += "( ";
    Pretty(c->mCar, indent + 2, out);
    Node *p = c->mCdr;
    while (p->Type() == CONS_NODE) {
      out += Spaces(indent + 2);
      Pretty(((ConsNode *)p)->mCar, indent + 2, out);
      p = ((ConsNode *)p)->mCdr;
    }
    if (!p->IsNil()) {
      out += Spaces(indent + 2) + ".\n" + Spaces(indent + 2);
      Pretty(p, indent + 2, out);
    }
    out += Spaces(indent) + ")\n";
  }

  static string ToString(Node *n) {
    string s;
    Pretty(n, 0, s);
    return s;
  }
};

// ============================================================ Scanner

enum TokenType { TK_LP, TK_RP, TK_INT, TK_STRING, TK_DOT, TK_FLOAT, TK_NIL, TK_T, TK_QUOTE,
                 TK_SYMBOL };

class Token {
public:
  TokenType mType;
  string mText;   // raw text
  string mValue;  // processed (strings)
  int mLine;
  int mCol;
};

class CharStream {
public:
  string mBuf;
  size_t mPos;
  int mLine;
  int mCol;

  CharStream() : mPos(0), mLine(1), mCol(0) {}
  bool AtEof() const { return mPos >= mBuf.size(); }
  int Peek() const { return AtEof() ? -1 : (unsigned char)mBuf[mPos]; }
  int Get() {
    if (AtEof()) return -1;
    char c = mBuf[mPos++];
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
};

class Lexer {
public:
  CharStream mStream;
  bool mHasPeek;
  Token mPeeked;

  Lexer() : mHasPeek(false) {}

  static bool IsSeparator(int c) {
    return c == -1 || isspace(c) || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';';
  }

  Token Next() {
    if (mHasPeek) {
      mHasPeek = false;
      return mPeeked;
    }
    return Scan();
  }

  Token &Peek() {
    if (!mHasPeek) {
      mPeeked = Scan();
      mHasPeek = true;
    }
    return mPeeked;
  }

  void SkipLine() {
    mHasPeek = false;
    while (!mStream.AtEof()) {
      if (mStream.Get() == '\n') break;
    }
    mStream.ResetPosition();
  }

  // called right after a complete S-expression was read
  void FinishSExp() {
    mHasPeek = false;
    mStream.ResetPosition();
    while (!mStream.AtEof()) {
      int c = mStream.Peek();
      if (c == ' ' || c == '\t') {
        mStream.Get();
      } else if (c == '\n') {
        mStream.Get();
        mStream.ResetPosition();
        return;
      } else if (c == ';') {
        while (!mStream.AtEof() && mStream.Get() != '\n') {
        }
        mStream.ResetPosition();
        return;
      } else {
        return;
      }
    }
  }

  static bool IsDigits(const string &s, size_t from, size_t to) {
    for (size_t i = from; i < to; i++)
      if (!isdigit((unsigned char)s[i])) return false;
    return true;
  }

  static void Classify(Token &t) {
    const string &s = t.mText;
    if (s == ".") {
      t.mType = TK_DOT;
      return;
    }
    if (s == "nil" || s == "#f") {
      t.mType = TK_NIL;
      return;
    }
    if (s == "t" || s == "#t") {
      t.mType = TK_T;
      return;
    }
    size_t start = 0;
    if (s[0] == '+' || s[0] == '-') start = 1;
    if (start < s.size()) {
      size_t dot = s.find('.', start);
      if (dot == string::npos) {
        if (IsDigits(s, start, s.size())) {
          t.mType = TK_INT;
          return;
        }
      } else {
        bool left = IsDigits(s, start, dot);
        bool right = IsDigits(s, dot + 1, s.size());
        if (left && right && s.size() - start > 1) {
          t.mType = TK_FLOAT;
          return;
        }
      }
    }
    t.mType = TK_SYMBOL;
  }

  Token Scan() {
    while (true) {
      int c = mStream.Peek();
      if (c == -1) throw EofError();
      if (isspace(c)) {
        mStream.Get();
      } else if (c == ';') {
        while (!mStream.AtEof() && mStream.Peek() != '\n') mStream.Get();
      } else {
        break;
      }
    }
    Token t;
    int c = mStream.Get();
    t.mLine = mStream.mLine;
    t.mCol = mStream.mCol;
    t.mText = string(1, (char)c);
    if (c == '(') {
      t.mType = TK_LP;
    } else if (c == ')') {
      t.mType = TK_RP;
    } else if (c == '\'') {
      t.mType = TK_QUOTE;
    } else if (c == '"') {
      t.mType = TK_STRING;
      while (true) {
        int d = mStream.Peek();
        if (d == -1 || d == '\n') {
          ostringstream os;
          os << "ERROR (no closing quote) : END-OF-LINE encountered at Line " << mStream.mLine
             << " Column " << mStream.mCol + 1;
          throw SyntaxError(os.str());
        }
        mStream.Get();
        t.mText += (char)d;
        if (d == '"') break;
        if (d == '\\') {
          int e = mStream.Peek();
          if (e == 'n' || e == 't' || e == '"' || e == '\\') {
            mStream.Get();
            t.mText += (char)e;
            if (e == 'n') t.mValue += '\n';
            else if (e == 't') t.mValue += '\t';
            else t.mValue += (char)e;
            continue;
          }
        }
        t.mValue += (char)d;
      }
    } else {
      while (!IsSeparator(mStream.Peek())) t.mText += (char)mStream.Get();
      Classify(t);
    }
    return t;
  }
};

// ============================================================ Parser

class Parser {
public:
  Lexer &mLexer;
  explicit Parser(Lexer &lx) : mLexer(lx) {}

  static string UnexpectedMsg(const string &what, const Token &t) {
    ostringstream os;
    os << "ERROR (unexpected token) : " << what << " when token at Line " << t.mLine << " Column "
       << t.mCol << " is >>" << t.mText << "<<";
    return os.str();
  }

  // returns parsed S-expression ; throws SyntaxError or EofError
  Node *ReadSExp() {
    Node *n = Parse(mLexer.Next());
    mLexer.FinishSExp();
    return n;
  }

  Node *Parse(const Token &t) {
    switch (t.mType) {
      case TK_INT:
        return new IntNode((int)strtol(t.mText.c_str(), NULL, 10));
      case TK_FLOAT:
        return new FloatNode(strtod(t.mText.c_str(), NULL));
      case TK_STRING:
        return new StringNode(t.mValue);
      case TK_NIL:
        return NilNode::Get();
      case TK_T:
        return TNode::Get();
      case TK_SYMBOL:
        return new SymbolNode(t.mText);
      case TK_QUOTE: {
        Node *inner = Parse(mLexer.Next());
        return new ConsNode(new SymbolNode("quote"), new ConsNode(inner, NilNode::Get()));
      }
      case TK_LP: {
        if (mLexer.Peek().mType == TK_RP) {
          mLexer.Next();
          return NilNode::Get();
        }
        ConsNode *head = new ConsNode(Parse(mLexer.Next()), NilNode::Get());
        ConsNode *tail = head;
        while (true) {
          Token &p = mLexer.Peek();
          if (p.mType == TK_RP) {
            mLexer.Next();
            break;
          }
          if (p.mType == TK_DOT) {
            mLexer.Next();
            tail->mCdr = Parse(mLexer.Next());
            Token close = mLexer.Next();
            if (close.mType != TK_RP) throw SyntaxError(UnexpectedMsg("')' expected", close));
            break;
          }
          ConsNode *nc = new ConsNode(Parse(mLexer.Next()), NilNode::Get());
          tail->mCdr = nc;
          tail = nc;
        }
        return head;
      }
      default:
        throw SyntaxError(UnexpectedMsg("atom or '(' expected", t));
    }
  }
};

// ============================================================ Environment

class Environment {
public:
  unordered_map<string, Node *> mVars;
  Environment *mParent;
  explicit Environment(Environment *parent) : mParent(parent) {}

  Node **Find(const string &name) {
    for (Environment *e = this; e != NULL; e = e->mParent) {
      unordered_map<string, Node *>::iterator it = e->mVars.find(name);
      if (it != e->mVars.end()) return &it->second;
    }
    return NULL;
  }

  void Define(const string &name, Node *v) { mVars[name] = v; }
};

// ============================================================ Primitives

class Interpreter;

enum ArgKind { ARG_ANY, ARG_NUM, ARG_STR, ARG_CONS, ARG_SYMBOL };

class PrimitiveNode : public ProcNode {
public:
  typedef function<Node *(vector<Node *> &, Environment *, bool)> Handler;
  typedef function<Node *(ConsNode *, vector<Node *> &, Environment *, bool)> SpecialHandler;
  int mMinArgs;
  int mMaxArgs;  // -1 : unlimited
  ArgKind mKind;
  bool mSpecial;
  bool mTopOnly;
  Handler mHandler;
  SpecialHandler mSpecialHandler;

  PrimitiveNode(const string &n, int mn, int mx, ArgKind k)
      : ProcNode(n), mMinArgs(mn), mMaxArgs(mx), mKind(k), mSpecial(false), mTopOnly(false) {}
  bool IsPrimitive() const { return true; }

  bool ArgCountOk(size_t n) const {
    return (int)n >= mMinArgs && (mMaxArgs < 0 || (int)n <= mMaxArgs);
  }

  bool ArgTypeOk(Node *v) const {
    switch (mKind) {
      case ARG_NUM: return v->IsNumber();
      case ARG_STR: return v->IsStringLike();
      case ARG_CONS: return v->Type() == CONS_NODE;
      case ARG_SYMBOL: return v->Type() == SYMBOL_NODE;
      default: return true;
    }
  }
};

// ============================================================ Interpreter

class Interpreter {
public:
  Lexer mLexer;
  Parser mParser;
  Environment *mGlobal;
  map<string, PrimitiveNode *> mPrims;
  bool mVerbose;
  bool mSuppressNoValue;
  string mOut;

  Interpreter() : mParser(mLexer), mGlobal(new Environment(NULL)), mVerbose(true),
                  mSuppressNoValue(false) {
    RegisterPrimitives();
  }

  void Flush() {
    fwrite(mOut.data(), 1, mOut.size(), stdout);
    mOut.clear();
  }

  // ---------------------------------------------------- helpers
  static bool IsProperList(Node *n) {
    while (n->Type() == CONS_NODE) n = ((ConsNode *)n)->mCdr;
    return n->IsNil();
  }

  static vector<Node *> ToVector(Node *n) {
    vector<Node *> v;
    while (n->Type() == CONS_NODE) {
      v.push_back(((ConsNode *)n)->mCar);
      n = ((ConsNode *)n)->mCdr;
    }
    return v;
  }

  static Node *Bool(bool b) {
    if (b) return TNode::Get();
    return NilNode::Get();
  }

  bool IsPrimitiveName(const string &s) const { return mPrims.count(s) > 0; }

  bool IsUserSymbol(Node *n) const {
    return n->Type() == SYMBOL_NODE && !IsPrimitiveName(((SymbolNode *)n)->mName);
  }

  static SchemeError ErrWithNode(const string &head, Node *n) {
    return SchemeError(head + Printer::ToString(n));
  }

  static SchemeError FormatError(const string &form, Node *expr) {
    return ErrWithNode("ERROR (" + form + " format) : ", expr);
  }

  Node *Lookup(SymbolNode *s, Environment *env) {
    Node **p = env->Find(s->mName);
    if (p != NULL) return *p;
    map<string, PrimitiveNode *>::iterator it = mPrims.find(s->mName);
    if (it != mPrims.end()) return it->second;
    throw SchemeError("ERROR (unbound symbol) : " + s->mName + "\n");
  }

  // ---------------------------------------------------- eval
  Node *Eval(Node *expr, Environment *env, bool top) {
    NodeType t = expr->Type();
    if (t == SYMBOL_NODE) return Lookup((SymbolNode *)expr, env);
    if (t != CONS_NODE) return expr;
    ConsNode *list = (ConsNode *)expr;
    if (!IsProperList(list)) throw ErrWithNode("ERROR (non-list) : ", list);
    Node *head = list->mCar;
    Node *fn = NULL;
    if (head->Type() == SYMBOL_NODE) {
      fn = Lookup((SymbolNode *)head, env);
    } else if (head->Type() == CONS_NODE) {
      fn = Eval(head, env, false);
      if (fn == NULL) throw ErrWithNode("ERROR (no return value) : ", head);
    } else {
      fn = head;
    }
    if (fn->Type() != PROC_NODE)
      throw ErrWithNode("ERROR (attempt to apply non-function) : ", fn);
    vector<Node *> args = ToVector(list->mCdr);
    ProcNode *proc = (ProcNode *)fn;
    if (proc->IsPrimitive()) return ApplyPrimitive((PrimitiveNode *)proc, list, args, env, top);
    return ApplyLambda((LambdaNode *)proc, args, env);
  }

  vector<Node *> EvalArgs(vector<Node *> &args, Environment *env, PrimitiveNode *p) {
    vector<Node *> vals;
    for (size_t i = 0; i < args.size(); i++) {
      Node *v = Eval(args[i], env, false);
#if PROJECT == 2
      if (v == NULL) throw ErrWithNode("ERROR (no return value) : ", args[i]);
#else
      if (v == NULL) throw ErrWithNode("ERROR (unbound parameter) : ", args[i]);
#endif
      if (p != NULL && !p->ArgTypeOk(v))
        throw ErrWithNode("ERROR (" + p->mName + " with incorrect argument type) : ", v);
      vals.push_back(v);
    }
    return vals;
  }

  Node *ApplyPrimitive(PrimitiveNode *p, ConsNode *expr, vector<Node *> &args, Environment *env,
                       bool top) {
    if (p->mTopOnly && !top) {
      string up = p->mName;
      for (size_t i = 0; i < up.size(); i++) up[i] = (char)toupper(up[i]);
      throw SchemeError("ERROR (level of " + up + ")\n");
    }
    if (p->mSpecial) return p->mSpecialHandler(expr, args, env, top);
    if (!p->ArgCountOk(args.size()))
      throw SchemeError("ERROR (incorrect number of arguments) : " + p->mName + "\n");
    vector<Node *> vals = EvalArgs(args, env, p);
    return p->mHandler(vals, env, top);
  }

  Node *ApplyLambda(LambdaNode *f, vector<Node *> &args, Environment *env) {
    if (args.size() != f->mParams.size())
      throw SchemeError("ERROR (incorrect number of arguments) : " + f->mName + "\n");
    vector<Node *> vals = EvalArgs(args, env, NULL);
    Environment *local = new Environment(mGlobal);  // function bodies only see params + globals
    for (size_t i = 0; i < vals.size(); i++) local->Define(f->mParams[i], vals[i]);
    Node *result = NULL;
    for (size_t i = 0; i < f->mBody.size(); i++) result = Eval(f->mBody[i], local, false);
    return result;
  }

  // ---------------------------------------------------- arithmetic helpers
  static double NumVal(Node *n) {
    if (n->Type() == INT_NODE) return ((IntNode *)n)->mValue;
    return ((FloatNode *)n)->mValue;
  }

  static bool AnyFloat(vector<Node *> &v) {
    for (size_t i = 0; i < v.size(); i++)
      if (v[i]->Type() == FLOAT_NODE) return true;
    return false;
  }

  Node *Arith(char op, vector<Node *> &v) {
    if (AnyFloat(v)) {
      double r = NumVal(v[0]);
      for (size_t i = 1; i < v.size(); i++) {
        double x = NumVal(v[i]);
        if (op == '+') r += x;
        else if (op == '-') r -= x;
        else if (op == '*') r *= x;
        else {
          if (x == 0) throw SchemeError("ERROR (division by zero) : /\n");
          r /= x;
        }
      }
      return new FloatNode(r);
    }
    int r = ((IntNode *)v[0])->mValue;
    for (size_t i = 1; i < v.size(); i++) {
      int x = ((IntNode *)v[i])->mValue;
      if (op == '+') r += x;
      else if (op == '-') r -= x;
      else if (op == '*') r *= x;
      else {
        if (x == 0) throw SchemeError("ERROR (division by zero) : /\n");
        r /= x;
      }
    }
    return new IntNode(r);
  }

  static bool NumCompare(const string &op, double a, double b) {
    if (op == ">") return a > b;
    if (op == ">=") return a >= b;
    if (op == "<") return a < b;
    if (op == "<=") return a <= b;
    return a == b;
  }

  static bool StrCompare(const string &op, const string &a, const string &b) {
    if (op == "string>?") return a > b;
    if (op == "string<?") return a < b;
    return a == b;
  }

  static bool Eqv(Node *a, Node *b) {
    if (a == b) return true;
    if (a->Type() != b->Type()) return false;
    switch (a->Type()) {
      case INT_NODE: return ((IntNode *)a)->mValue == ((IntNode *)b)->mValue;
      case FLOAT_NODE: return ((FloatNode *)a)->mValue == ((FloatNode *)b)->mValue;
      case SYMBOL_NODE: return ((SymbolNode *)a)->mName == ((SymbolNode *)b)->mName;
      case NIL_NODE:
      case T_NODE: return true;
      default: return false;
    }
  }

  static bool Equal(Node *a, Node *b) {
    if (Eqv(a, b)) return true;
    if (a->IsStringLike() && b->IsStringLike())
      return ((StringNode *)a)->mValue == ((StringNode *)b)->mValue;
    if (a->Type() == CONS_NODE && b->Type() == CONS_NODE)
      return Equal(((ConsNode *)a)->mCar, ((ConsNode *)b)->mCar) &&
             Equal(((ConsNode *)a)->mCdr, ((ConsNode *)b)->mCdr);
    return false;
  }

  // ---------------------------------------------------- registration
  PrimitiveNode *Add(const string &name, int mn, int mx, ArgKind k, PrimitiveNode::Handler h) {
    PrimitiveNode *p = new PrimitiveNode(name, mn, mx, k);
    p->mHandler = h;
    mPrims[name] = p;
    return p;
  }

  PrimitiveNode *AddSpecial(const string &name, PrimitiveNode::SpecialHandler h) {
    PrimitiveNode *p = new PrimitiveNode(name, 0, -1, ARG_ANY);
    p->mSpecial = true;
    p->mSpecialHandler = h;
    mPrims[name] = p;
    return p;
  }

  void CheckCount(const string &name, size_t n, int mn, int mx) {
    if ((int)n < mn || (mx >= 0 && (int)n > mx))
      throw SchemeError("ERROR (incorrect number of arguments) : " + name + "\n");
  }

  bool ParamListOk(Node *n, vector<string> &out) {
    if (!IsProperList(n)) return false;
    vector<Node *> v = ToVector(n);
    for (size_t i = 0; i < v.size(); i++) {
      if (!IsUserSymbol(v[i])) return false;
      out.push_back(((SymbolNode *)v[i])->mName);
    }
    return true;
  }

  Node *EvalSequence(vector<Node *> &body, size_t from, Environment *env) {
    Node *r = NULL;
    for (size_t i = from; i < body.size(); i++) r = Eval(body[i], env, false);
    return r;
  }

  void RegisterPrimitives() {
    Add("cons", 2, 2, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return new ConsNode(v[0], v[1]);
    });
    Add("list", 0, -1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      Node *r = NilNode::Get();
      for (size_t i = v.size(); i > 0; i--) r = new ConsNode(v[i - 1], r);
      return r;
    });
    AddSpecial("quote", [this](ConsNode *, vector<Node *> &a, Environment *, bool) -> Node * {
      CheckCount("quote", a.size(), 1, 1);
      return a[0];
    });
    Add("car", 1, 1, ARG_CONS, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return ((ConsNode *)v[0])->mCar;
    });
    Add("cdr", 1, 1, ARG_CONS, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return ((ConsNode *)v[0])->mCdr;
    });
    Add("atom?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsAtom());
    });
    Add("pair?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->Type() == CONS_NODE);
    });
    Add("list?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(IsProperList(v[0]));
    });
    Add("null?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsNil());
    });
    Add("integer?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->Type() == INT_NODE);
    });
    Add("real?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsNumber());
    });
    Add("number?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsNumber());
    });
    Add("string?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsStringLike());
    });
    Add("boolean?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->Type() == NIL_NODE || v[0]->Type() == T_NODE);
    });
    Add("symbol?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->Type() == SYMBOL_NODE);
    });
    const char *ariths[] = {"+", "-", "*", "/"};
    for (int i = 0; i < 4; i++) {
      char op = ariths[i][0];
      Add(ariths[i], 2, -1, ARG_NUM, [this, op](vector<Node *> &v, Environment *, bool) -> Node * {
        return Arith(op, v);
      });
    }
    Add("not", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->IsNil());
    });
    AddSpecial("and", [this](ConsNode *, vector<Node *> &a, Environment *env, bool) -> Node * {
      CheckCount("and", a.size(), 2, -1);
      Node *r = NULL;
      for (size_t i = 0; i < a.size(); i++) {
        r = Eval(a[i], env, false);
        if (r == NULL) throw ErrWithNode("ERROR (unbound condition) : ", a[i]);
        if (r->IsNil()) return r;
      }
      return r;
    });
    AddSpecial("or", [this](ConsNode *, vector<Node *> &a, Environment *env, bool) -> Node * {
      CheckCount("or", a.size(), 2, -1);
      Node *r = NULL;
      for (size_t i = 0; i < a.size(); i++) {
        r = Eval(a[i], env, false);
        if (r == NULL) throw ErrWithNode("ERROR (unbound condition) : ", a[i]);
        if (!r->IsNil()) return r;
      }
      return r;
    });
    const char *cmps[] = {">", ">=", "<", "<=", "="};
    for (int i = 0; i < 5; i++) {
      string op = cmps[i];
      Add(op, 2, -1, ARG_NUM, [op](vector<Node *> &v, Environment *, bool) -> Node * {
        for (size_t j = 0; j + 1 < v.size(); j++)
          if (!NumCompare(op, NumVal(v[j]), NumVal(v[j + 1]))) return NilNode::Get();
        return TNode::Get();
      });
    }
    Add("string-append", 2, -1, ARG_STR, [](vector<Node *> &v, Environment *, bool) -> Node * {
      string s;
      for (size_t i = 0; i < v.size(); i++) s += ((StringNode *)v[i])->mValue;
      return new StringNode(s);
    });
    const char *scmps[] = {"string>?", "string<?", "string=?"};
    for (int i = 0; i < 3; i++) {
      string op = scmps[i];
      Add(op, 2, -1, ARG_STR, [op](vector<Node *> &v, Environment *, bool) -> Node * {
        for (size_t j = 0; j + 1 < v.size(); j++)
          if (!StrCompare(op, ((StringNode *)v[j])->mValue, ((StringNode *)v[j + 1])->mValue))
            return NilNode::Get();
        return TNode::Get();
      });
    }
    Add("eqv?", 2, 2, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(Eqv(v[0], v[1]));
    });
    Add("equal?", 2, 2, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(Equal(v[0], v[1]));
    });
    AddSpecial("begin", [this](ConsNode *, vector<Node *> &a, Environment *env, bool) -> Node * {
      CheckCount("begin", a.size(), 1, -1);
      return EvalSequence(a, 0, env);
    });
    AddSpecial("if", [this](ConsNode *, vector<Node *> &a, Environment *env, bool) -> Node * {
      CheckCount("if", a.size(), 2, 3);
      Node *c = Eval(a[0], env, false);
      if (c == NULL) throw ErrWithNode("ERROR (unbound test-condition) : ", a[0]);
      if (!c->IsNil()) return Eval(a[1], env, false);
      if (a.size() == 3) return Eval(a[2], env, false);
      return NULL;
    });
    AddSpecial("cond", [this](ConsNode *expr, vector<Node *> &a, Environment *env,
                              bool) -> Node * {
      if (a.empty()) throw FormatError("COND", expr);
      for (size_t i = 0; i < a.size(); i++) {
        if (a[i]->Type() != CONS_NODE || !IsProperList(a[i]) || ToVector(a[i]).size() < 2)
          throw FormatError("COND", expr);
      }
      for (size_t i = 0; i < a.size(); i++) {
        vector<Node *> clause = ToVector(a[i]);
        bool isElse = i == a.size() - 1 && clause[0]->Type() == SYMBOL_NODE &&
                      ((SymbolNode *)clause[0])->mName == "else";
        if (!isElse) {
          Node *c = Eval(clause[0], env, false);
          if (c == NULL) throw ErrWithNode("ERROR (unbound test-condition) : ", clause[0]);
          if (c->IsNil()) continue;
        }
        return EvalSequence(clause, 1, env);
      }
      return NULL;
    });
    PrimitiveNode *def = AddSpecial("define", [this](ConsNode *expr, vector<Node *> &a,
                                                     Environment *env, bool) -> Node * {
      if (a.size() < 2) throw FormatError("DEFINE", expr);
      string name;
      Node *value = NULL;
      if (a[0]->Type() == CONS_NODE) {
        ConsNode *sig = (ConsNode *)a[0];
        vector<string> params;
        if (!IsUserSymbol(sig->mCar) || !ParamListOk(sig->mCdr, params))
          throw FormatError("DEFINE", expr);
        name = ((SymbolNode *)sig->mCar)->mName;
        vector<Node *> body(a.begin() + 1, a.end());
        value = new LambdaNode(name, params, body, env);
      } else {
        if (a.size() != 2 || !IsUserSymbol(a[0])) throw FormatError("DEFINE", expr);
        name = ((SymbolNode *)a[0])->mName;
        value = Eval(a[1], env, false);
        if (value == NULL) throw ErrWithNode("ERROR (no return value) : ", a[1]);
      }
      mGlobal->Define(name, value);
      if (mVerbose) mOut += name + " defined\n";
      mSuppressNoValue = true;
      return NULL;
    });
    def->mTopOnly = true;
    AddSpecial("set!", [this](ConsNode *expr, vector<Node *> &a, Environment *env,
                              bool) -> Node * {
      if (a.size() != 2 || !IsUserSymbol(a[0])) throw FormatError("SET!", expr);
      Node *value = Eval(a[1], env, false);
      if (value == NULL) throw ErrWithNode("ERROR (no return value) : ", a[1]);
      string name = ((SymbolNode *)a[0])->mName;
      Node **slot = env->Find(name);
      if (slot != NULL) *slot = value;
      else mGlobal->Define(name, value);
      return value;
    });
    AddSpecial("let", [this](ConsNode *expr, vector<Node *> &a, Environment *env,
                             bool) -> Node * {
      if (a.size() < 2 || !IsProperList(a[0])) throw FormatError("LET", expr);
      vector<Node *> pairs = ToVector(a[0]);
      for (size_t i = 0; i < pairs.size(); i++) {
        if (!IsProperList(pairs[i]) || pairs[i]->IsNil()) throw FormatError("LET", expr);
        vector<Node *> pr = ToVector(pairs[i]);
        if (pr.size() != 2 || !IsUserSymbol(pr[0])) throw FormatError("LET", expr);
      }
      Environment *local = new Environment(env);
      for (size_t i = 0; i < pairs.size(); i++) {
        vector<Node *> pr = ToVector(pairs[i]);
        Node *v = Eval(pr[1], env, false);
        if (v == NULL) throw ErrWithNode("ERROR (no return value) : ", pr[1]);
        local->Define(((SymbolNode *)pr[0])->mName, v);
      }
      return EvalSequence(a, 1, local);
    });
    AddSpecial("lambda", [this](ConsNode *expr, vector<Node *> &a, Environment *env,
                                bool) -> Node * {
      vector<string> params;
      if (a.size() < 2 || !ParamListOk(a[0], params)) throw FormatError("LAMBDA", expr);
      vector<Node *> body(a.begin() + 1, a.end());
      return new LambdaNode("lambda", params, body, env);
    });
    PrimitiveNode *clean = Add("clean-environment", 0, 0, ARG_ANY,
                               [this](vector<Node *> &, Environment *, bool) -> Node * {
                                 mGlobal->mVars.clear();
                                 if (mVerbose) mOut += "environment cleaned\n";
                                 mSuppressNoValue = true;
                                 return NULL;
                               });
    clean->mTopOnly = true;
    PrimitiveNode *ex = Add("exit", 0, 0, ARG_ANY,
                            [](vector<Node *> &, Environment *, bool) -> Node * {
                              throw ExitSignal();
                            });
    ex->mTopOnly = true;
    Add("verbose", 1, 1, ARG_ANY, [this](vector<Node *> &v, Environment *, bool) -> Node * {
      mVerbose = !v[0]->IsNil();
      return Bool(mVerbose);
    });
    Add("verbose?", 0, 0, ARG_ANY, [this](vector<Node *> &, Environment *, bool) -> Node * {
      return Bool(mVerbose);
    });
    Add("create-error-object", 1, 1, ARG_STR,
        [](vector<Node *> &v, Environment *, bool) -> Node * {
          return new ErrorObjectNode(((StringNode *)v[0])->mValue);
        });
    Add("error-object?", 1, 1, ARG_ANY, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return Bool(v[0]->Type() == ERROR_NODE);
    });
    Add("read", 0, 0, ARG_ANY, [this](vector<Node *> &, Environment *, bool) -> Node * {
      return ReadForUser();
    });
    Add("write", 1, 1, ARG_ANY, [this](vector<Node *> &v, Environment *, bool) -> Node * {
      string s = Printer::ToString(v[0]);
      s.erase(s.size() - 1);
      mOut += s;
      return v[0];
    });
    Add("display-string", 1, 1, ARG_STR, [this](vector<Node *> &v, Environment *,
                                                 bool) -> Node * {
      mOut += ((StringNode *)v[0])->mValue;
      return v[0];
    });
    Add("newline", 0, 0, ARG_ANY, [this](vector<Node *> &, Environment *, bool) -> Node * {
      mOut += "\n";
      return NilNode::Get();
    });
    Add("symbol->string", 1, 1, ARG_SYMBOL, [](vector<Node *> &v, Environment *,
                                               bool) -> Node * {
      return new StringNode(((SymbolNode *)v[0])->mName);
    });
    Add("number->string", 1, 1, ARG_NUM, [](vector<Node *> &v, Environment *, bool) -> Node * {
      return new StringNode(v[0]->AtomText());
    });
    Add("eval", 1, 1, ARG_ANY, [this](vector<Node *> &v, Environment *env, bool top) -> Node * {
      (void)top;
      return Eval(v[0], env, true);
    });
  }

  Node *ReadForUser() {
    Flush();
    try {
      return mParser.ReadSExp();
    } catch (SyntaxError &e) {
      mLexer.SkipLine();
      return new ErrorObjectNode(e.mText);
    } catch (EofError &) {
      return new ErrorObjectNode("ERROR : END-OF-FILE encountered when there should be more input");
    }
  }

  // ---------------------------------------------------- main loop
  static bool IsExitExpr(Node *n) {
    if (n->Type() != CONS_NODE) return false;
    ConsNode *c = (ConsNode *)n;
    return c->mCar->Type() == SYMBOL_NODE && ((SymbolNode *)c->mCar)->mName == "exit" &&
           c->mCdr->IsNil();
  }

  void Run() {
    string all;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), stdin)) > 0) all.append(buf, n);
    string cleaned;
    cleaned.reserve(all.size());
    for (size_t i = 0; i < all.size(); i++)
      if (all[i] != '\r') cleaned += all[i];
    size_t nl = cleaned.find('\n');
    if (nl == string::npos) cleaned = "";
    else cleaned = cleaned.substr(nl + 1);
    mLexer.mStream.mBuf = cleaned;

    mOut += "Welcome to OurScheme!\n";
    bool eof = false;
    while (true) {
      mOut += "\n> ";
      Node *expr = NULL;
      try {
        expr = mParser.ReadSExp();
      } catch (SyntaxError &e) {
        mOut += e.mText + "\n";
        mLexer.SkipLine();
        continue;
      } catch (EofError &) {
        eof = true;
        break;
      }
#if PROJECT == 1
      if (IsExitExpr(expr)) break;
      mOut += Printer::ToString(expr);
#else
      try {
        mSuppressNoValue = false;
        Node *r = Eval(expr, mGlobal, true);
        if (r != NULL) mOut += Printer::ToString(r);
        else if (!mSuppressNoValue) mOut += Printer::ToString(expr).insert(0, "ERROR (no return value) : ");
      } catch (SchemeError &e) {
        mOut += e.mText;
      } catch (ExitSignal &) {
        break;
      }
#endif
      Flush();
    }
    if (eof) mOut += "ERROR (no more input) : END-OF-FILE encountered";
    mOut += "\nThanks for using OurScheme!";
    Flush();
  }
};

int main() {
  Interpreter interp;
  interp.Run();
  return 0;
}
