#define PROJECT 4
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <functional>
#include <sstream>

using namespace std;

// ===================== Nodes =====================

class Node {
public:
  enum Kind { INT, FLOAT, STRING, SYMBOL, NIL, T, CONS, PROC, ERROBJ };
  virtual ~Node() {}
  virtual Kind kind() const = 0;
  virtual string atomText() const { return ""; }
  bool isA(Kind k) const { return kind() == k; }
  bool isAtom() const { return kind() != CONS; }
  bool isNumber() const { return kind() == INT || kind() == FLOAT; }
};

class IntNode : public Node {
public:
  long long value;
  explicit IntNode(long long v) : value(v) {}
  Kind kind() const { return INT; }
  string atomText() const { return to_string(value); }
};

class FloatNode : public Node {
public:
  double value;
  explicit FloatNode(double v) : value(v) {}
  Kind kind() const { return FLOAT; }
  string atomText() const {
    char buf[512];
    snprintf(buf, sizeof(buf), "%.3f", value);
    return buf;
  }
};

class StringNode : public Node {
public:
  string value;
  explicit StringNode(const string &v) : value(v) {}
  Kind kind() const { return STRING; }
  string atomText() const { return "\"" + value + "\""; }
};

class SymbolNode : public Node {
public:
  string name;
  explicit SymbolNode(const string &n) : name(n) {}
  Kind kind() const { return SYMBOL; }
  string atomText() const { return name; }
};

class NilNode : public Node {
public:
  Kind kind() const { return NIL; }
  string atomText() const { return "nil"; }
  static NilNode *instance() { static NilNode n; return &n; }
};

class TrueNode : public Node {
public:
  Kind kind() const { return T; }
  string atomText() const { return "#t"; }
  static TrueNode *instance() { static TrueNode n; return &n; }
};

class ConsNode : public Node {
public:
  Node *car;
  Node *cdr;
  ConsNode(Node *a, Node *d) : car(a), cdr(d) {}
  Kind kind() const { return CONS; }
};

class ErrorObjNode : public Node {
public:
  string message;
  explicit ErrorObjNode(const string &m) : message(m) {}
  Kind kind() const { return ERROBJ; }
  string atomText() const { return "\"" + message + "\""; }
};

class Environment;

class ProcNode : public Node {
public:
  string name;
  explicit ProcNode(const string &n) : name(n) {}
  Kind kind() const { return PROC; }
  string atomText() const { return "#<procedure " + name + ">"; }
  virtual bool isPrimitive() const = 0;
};

class PrimitiveProc : public ProcNode {
public:
  int minArgs, maxArgs;
  bool special;
  function<Node *(vector<Node *> &)> impl;
  PrimitiveProc(const string &n, int mn, int mx, bool sp)
      : ProcNode(n), minArgs(mn), maxArgs(mx), special(sp) {}
  bool isPrimitive() const { return true; }
};

class LambdaProc : public ProcNode {
public:
  vector<string> params;
  vector<Node *> body;
  Environment *closure;
  LambdaProc(const string &n, const vector<string> &p, const vector<Node *> &b, Environment *env)
      : ProcNode(n), params(p), body(b), closure(env) {}
  bool isPrimitive() const { return false; }
};

// ===================== Errors =====================

class SchemeError {
public:
  string msg;
  explicit SchemeError(const string &m) : msg(m) {}
  virtual ~SchemeError() {}
};

class ParseError : public SchemeError {
public:
  explicit ParseError(const string &m) : SchemeError(m) {}
};

class NoMoreInput {};
class ExitSignal {};

// ===================== Printer =====================

class Printer {
public:
  static string pretty(Node *n) {
    string out;
    print(n, 0, out);
    return out;
  }

private:
  static void print(Node *n, int indent, string &out) {
    if (n->isAtom()) {
      out += n->atomText();
      out += "\n";
      return;
    }
    ConsNode *c = static_cast<ConsNode *>(n);
    out += "( ";
    print(c->car, indent + 2, out);
    Node *p = c->cdr;
    while (p->isA(Node::CONS)) {
      ConsNode *pc = static_cast<ConsNode *>(p);
      out += string(indent + 2, ' ');
      print(pc->car, indent + 2, out);
      p = pc->cdr;
    }
    if (!p->isA(Node::NIL)) {
      out += string(indent + 2, ' ');
      out += ".\n";
      out += string(indent + 2, ' ');
      print(p, indent + 2, out);
    }
    out += string(indent, ' ');
    out += ")\n";
  }
};

// ===================== Lexer =====================

class Token {
public:
  enum Type { LPAREN, RPAREN, DOT, QUOTE, INT, FLOAT, STRING, SYMBOL, NIL, T, END };
  Type type;
  string text;
  string value;
  int line, col;
  Token() : type(END), line(0), col(0) {}
};

class CharReader {
public:
  int line, col;
  CharReader() : line(1), col(0) {}
  int peek() { return cin.peek(); }
  int get() {
    int c = cin.get();
    if (c == '\n') { line++; col = 0; }
    else if (c != EOF) col++;
    return c;
  }
  void resetPos() { line = 1; col = 0; }
};

class Lexer {
public:
  CharReader in;
  bool hasPeek;
  Token peeked;
  Lexer() : hasPeek(false) {}

  Token next() {
    if (hasPeek) { hasPeek = false; return peeked; }
    return scan();
  }
  Token peek() {
    if (!hasPeek) { peeked = scan(); hasPeek = true; }
    return peeked;
  }

  void skipRestOfLine() {
    hasPeek = false;
    while (true) {
      int c = in.get();
      if (c == '\n' || c == EOF) break;
    }
    in.resetPos();
  }

  void finishSexp() {
    in.resetPos();
    while (true) {
      int c = in.peek();
      if (c == ' ' || c == '\t' || c == '\r') { in.get(); continue; }
      if (c == ';') {
        while (in.peek() != '\n' && in.peek() != EOF) in.get();
        c = in.peek();
      }
      if (c == '\n') { in.get(); in.resetPos(); }
      break;
    }
  }

private:
  static bool isSep(int c) {
    return c == EOF || isspace(c) || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';';
  }

  static bool isIntText(const string &s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    if (i >= s.size()) return false;
    for (; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
    return true;
  }

  static bool isFloatText(const string &s) {
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    int digits = 0, dots = 0;
    for (; i < s.size(); i++) {
      if (isdigit((unsigned char)s[i])) digits++;
      else if (s[i] == '.') dots++;
      else return false;
    }
    return digits > 0 && dots == 1;
  }

  Token scan() {
    while (true) {
      int c = in.peek();
      if (c == EOF) throw NoMoreInput();
      if (isspace(c)) { in.get(); continue; }
      if (c == ';') {
        while (in.peek() != '\n' && in.peek() != EOF) in.get();
        continue;
      }
      break;
    }
    Token t;
    t.line = in.line;
    t.col = in.col + 1;
    int c = in.get();
    if (c == '(') { t.type = Token::LPAREN; t.text = "("; return t; }
    if (c == ')') { t.type = Token::RPAREN; t.text = ")"; return t; }
    if (c == '\'') { t.type = Token::QUOTE; t.text = "'"; return t; }
    if (c == '"') {
      string val, raw = "\"";
      while (true) {
        int d = in.peek();
        if (d == '\n' || d == EOF) {
          char buf[200];
          snprintf(buf, sizeof(buf), "ERROR (no closing quote) : END-OF-LINE encountered at Line %d Column %d",
                   in.line, in.col + 1);
          throw ParseError(buf);
        }
        in.get();
        raw += (char)d;
        if (d == '"') break;
        if (d == '\\') {
          int e = in.peek();
          if (e == 'n') { in.get(); raw += 'n'; val += '\n'; }
          else if (e == 't') { in.get(); raw += 't'; val += '\t'; }
          else if (e == '"') { in.get(); raw += '"'; val += '"'; }
          else if (e == '\\') { in.get(); raw += '\\'; val += '\\'; }
          else val += '\\';
        } else {
          val += (char)d;
        }
      }
      t.type = Token::STRING;
      t.text = raw;
      t.value = val;
      return t;
    }
    string s(1, (char)c);
    while (!isSep(in.peek())) s += (char)in.get();
    t.text = s;
    if (s == ".") t.type = Token::DOT;
    else if (s == "#t" || s == "t") t.type = Token::T;
    else if (s == "#f" || s == "nil") t.type = Token::NIL;
    else if (isIntText(s)) t.type = Token::INT;
    else if (isFloatText(s)) t.type = Token::FLOAT;
    else t.type = Token::SYMBOL;
    return t;
  }
};

// ===================== Parser =====================

class Parser {
public:
  Lexer lexer;

  Node *readSexp() { return parse(lexer.next()); }

private:
  static string tokErr(const string &expect, const Token &t) {
    char buf[100];
    snprintf(buf, sizeof(buf), " when token at Line %d Column %d is >>", t.line, t.col);
    return "ERROR (unexpected token) : " + expect + buf + t.text + "<<";
  }

  Node *parse(const Token &t) {
    switch (t.type) {
    case Token::INT: return new IntNode(atoll(t.text.c_str()));
    case Token::FLOAT: return new FloatNode(atof(t.text.c_str()));
    case Token::STRING: return new StringNode(t.value);
    case Token::SYMBOL: return new SymbolNode(t.text);
    case Token::NIL: return NilNode::instance();
    case Token::T: return TrueNode::instance();
    case Token::QUOTE: {
      Node *inner = parse(lexer.next());
      return new ConsNode(new SymbolNode("quote"), new ConsNode(inner, NilNode::instance()));
    }
    case Token::LPAREN: {
      Token p = lexer.peek();
      if (p.type == Token::RPAREN) { lexer.next(); return NilNode::instance(); }
      ConsNode *head = new ConsNode(parse(lexer.next()), NilNode::instance());
      ConsNode *tail = head;
      while (true) {
        p = lexer.peek();
        if (p.type == Token::RPAREN) { lexer.next(); return head; }
        if (p.type == Token::DOT) {
          lexer.next();
          tail->cdr = parse(lexer.next());
          Token r = lexer.next();
          if (r.type != Token::RPAREN) throw ParseError(tokErr("')' expected", r));
          return head;
        }
        ConsNode *nc = new ConsNode(parse(lexer.next()), NilNode::instance());
        tail->cdr = nc;
        tail = nc;
      }
    }
    default:
      throw ParseError(tokErr("atom or '(' expected", t));
    }
  }
};

// ===================== Environment =====================

class Environment {
public:
  unordered_map<string, Node *> vars;
  Environment *parent;
  explicit Environment(Environment *p) : parent(p) {}
  Node *lookup(const string &name) {
    for (Environment *e = this; e; e = e->parent) {
      auto it = e->vars.find(name);
      if (it != e->vars.end()) return it->second;
    }
    return nullptr;
  }
  Environment *findOwner(const string &name) {
    for (Environment *e = this; e; e = e->parent)
      if (e->vars.count(name)) return e;
    return nullptr;
  }
  void define(const string &name, Node *v) { vars[name] = v; }
};

// ===================== Evaluator =====================

class Evaluator {
public:
  Evaluator(Parser &p) : parser(p), verbose(true) {
    primitives = new Environment(nullptr);
    global = new Environment(primitives);
    installPrimitives();
  }

  // returns printable output for top-level
  string evalTop(Node *expr) {
    Node *r = eval(expr, global, 0);
    if (r == nullptr) throw SchemeError("ERROR (no return value) : " + Printer::pretty(expr));
    if (r == &definedMarker) return "";
    return Printer::pretty(r);
  }

private:
  class MarkerNode : public Node {
  public:
    Kind kind() const { return SYMBOL; }
  };

  Parser &parser;
  Environment *primitives;
  Environment *global;
  bool verbose;
  MarkerNode definedMarker;
  void announce(const string &m) {
    if (verbose) cout << m << "\n";
  }

  // ---------- helpers ----------
  static bool isProperList(Node *n) {
    while (n->isA(Node::CONS)) n = static_cast<ConsNode *>(n)->cdr;
    return n->isA(Node::NIL);
  }
  static vector<Node *> toVector(Node *n) {
    vector<Node *> v;
    while (n->isA(Node::CONS)) {
      v.push_back(static_cast<ConsNode *>(n)->car);
      n = static_cast<ConsNode *>(n)->cdr;
    }
    return v;
  }
  static Node *boolNode(bool b) { return b ? (Node *)TrueNode::instance() : (Node *)NilNode::instance(); }
  static string symName(Node *n) { return static_cast<SymbolNode *>(n)->name; }
  bool isPrimitiveName(const string &name) { return primitives->vars.count(name) > 0; }
  static SchemeError err(const string &kind, Node *obj) {
    return SchemeError("ERROR (" + kind + ") : " + Printer::pretty(obj));
  }
  static SchemeError typeErr(const string &fn, Node *obj) {
    return err(fn + " with incorrect argument type", obj);
  }
  static SchemeError argNumErr(const string &fn) {
    return SchemeError("ERROR (incorrect number of arguments) : " + fn + "\n");
  }
  static double numVal(Node *n) {
    if (n->isA(Node::INT)) return (double)static_cast<IntNode *>(n)->value;
    return static_cast<FloatNode *>(n)->value;
  }

  static bool eqv(Node *a, Node *b) {
    if (a == b) return true;
    if (a->kind() != b->kind()) return false;
    switch (a->kind()) {
    case Node::INT: return static_cast<IntNode *>(a)->value == static_cast<IntNode *>(b)->value;
    case Node::FLOAT: return static_cast<FloatNode *>(a)->value == static_cast<FloatNode *>(b)->value;
    case Node::SYMBOL: return symName(a) == symName(b);
    case Node::NIL: case Node::T: return true;
    default: return false;
    }
  }
  static bool equal(Node *a, Node *b) {
    if (eqv(a, b)) return true;
    if (a->kind() != b->kind()) return false;
    if (a->isA(Node::STRING)) return static_cast<StringNode *>(a)->value == static_cast<StringNode *>(b)->value;
    if (a->isA(Node::ERROBJ)) return static_cast<ErrorObjNode *>(a)->message == static_cast<ErrorObjNode *>(b)->message;
    if (a->isA(Node::CONS)) {
      ConsNode *x = static_cast<ConsNode *>(a), *y = static_cast<ConsNode *>(b);
      return equal(x->car, y->car) && equal(x->cdr, y->cdr);
    }
    return false;
  }

  void addPrim(const string &name, int mn, int mx, function<Node *(vector<Node *> &)> f) {
    PrimitiveProc *p = new PrimitiveProc(name, mn, mx, false);
    p->impl = f;
    primitives->define(name, p);
  }
  void addSpecial(const string &name) {
    primitives->define(name, new PrimitiveProc(name, 0, -1, true));
  }

  void installPrimitives() {
    const char *specials[] = {"quote", "define", "if", "cond", "and", "or", "begin",
                              "clean-environment", "exit", "lambda", "let", "set!"};
    for (const char *s : specials) addSpecial(s);

    addPrim("cons", 2, 2, [](vector<Node *> &a) -> Node * { return new ConsNode(a[0], a[1]); });
    addPrim("list", 0, -1, [](vector<Node *> &a) -> Node * {
      Node *r = NilNode::instance();
      for (int i = (int)a.size() - 1; i >= 0; i--) r = new ConsNode(a[i], r);
      return r;
    });
    addPrim("car", 1, 1, [](vector<Node *> &a) -> Node * {
      if (!a[0]->isA(Node::CONS)) throw typeErr("car", a[0]);
      return static_cast<ConsNode *>(a[0])->car;
    });
    addPrim("cdr", 1, 1, [](vector<Node *> &a) -> Node * {
      if (!a[0]->isA(Node::CONS)) throw typeErr("cdr", a[0]);
      return static_cast<ConsNode *>(a[0])->cdr;
    });
    addPrim("atom?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isAtom()); });
    addPrim("pair?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::CONS)); });
    addPrim("list?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(isProperList(a[0])); });
    addPrim("null?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::NIL)); });
    addPrim("integer?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::INT)); });
    addPrim("real?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isNumber()); });
    addPrim("number?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isNumber()); });
    addPrim("string?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::STRING)); });
    addPrim("boolean?", 1, 1, [](vector<Node *> &a) -> Node * {
      return boolNode(a[0]->isA(Node::NIL) || a[0]->isA(Node::T));
    });
    addPrim("symbol?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::SYMBOL)); });

    addArith("+");
    addArith("-");
    addArith("*");
    addArith("/");

    addPrim("not", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::NIL)); });

    addCompare(">");
    addCompare(">=");
    addCompare("<");
    addCompare("<=");
    addCompare("=");

    addPrim("string-append", 2, -1, [](vector<Node *> &a) -> Node * {
      string s;
      for (Node *n : a) {
        if (!n->isA(Node::STRING)) throw typeErr("string-append", n);
        s += static_cast<StringNode *>(n)->value;
      }
      return new StringNode(s);
    });
    addStrCompare("string>?");
    addStrCompare("string<?");
    addStrCompare("string=?");

    addPrim("eqv?", 2, 2, [](vector<Node *> &a) -> Node * { return boolNode(eqv(a[0], a[1])); });
    addPrim("equal?", 2, 2, [](vector<Node *> &a) -> Node * { return boolNode(equal(a[0], a[1])); });

#if PROJECT >= 4
    addPrim("create-error-object", 1, 1, [](vector<Node *> &a) -> Node * {
      if (!a[0]->isA(Node::STRING)) throw typeErr("create-error-object", a[0]);
      return new ErrorObjNode(static_cast<StringNode *>(a[0])->value);
    });
    addPrim("error-object?", 1, 1, [](vector<Node *> &a) -> Node * { return boolNode(a[0]->isA(Node::ERROBJ)); });
    addPrim("read", 0, 0, [this](vector<Node *> &) -> Node * {
      try {
        Node *r = parser.readSexp();
        parser.lexer.finishSexp();
        return r;
      } catch (ParseError &e) {
        parser.lexer.skipRestOfLine();
        return new ErrorObjNode(e.msg);
      }
    });
    addPrim("write", 1, 1, [](vector<Node *> &a) -> Node * {
      string s = Printer::pretty(a[0]);
      if (!s.empty()) s.pop_back();
      cout << s;
      return a[0];
    });
    addPrim("display-string", 1, 1, [](vector<Node *> &a) -> Node * {
      if (a[0]->isA(Node::STRING)) cout << static_cast<StringNode *>(a[0])->value;
      else if (a[0]->isA(Node::ERROBJ)) cout << static_cast<ErrorObjNode *>(a[0])->message;
      else throw typeErr("display-string", a[0]);
      return a[0];
    });
    addPrim("newline", 0, 0, [](vector<Node *> &) -> Node * {
      cout << "\n";
      return NilNode::instance();
    });
    addPrim("symbol->string", 1, 1, [](vector<Node *> &a) -> Node * {
      if (!a[0]->isA(Node::SYMBOL)) throw typeErr("symbol->string", a[0]);
      return new StringNode(symName(a[0]));
    });
    addPrim("number->string", 1, 1, [](vector<Node *> &a) -> Node * {
      if (!a[0]->isNumber()) throw typeErr("number->string", a[0]);
      return new StringNode(a[0]->atomText());
    });
    addPrim("eval", 1, 1, [this](vector<Node *> &a) -> Node * { return eval(a[0], global, 0); });
    addPrim("verbose", 1, 1, [this](vector<Node *> &a) -> Node * {
      verbose = !a[0]->isA(Node::NIL);
      return boolNode(verbose);
    });
    addPrim("verbose?", 0, 0, [this](vector<Node *> &) -> Node * { return boolNode(verbose); });
#endif
  }

  void addArith(const string &op) {
    addPrim(op, 2, -1, [op](vector<Node *> &a) -> Node * {
      bool isFloat = false;
      for (Node *n : a) {
        if (!n->isNumber()) throw typeErr(op, n);
        if (n->isA(Node::FLOAT)) isFloat = true;
      }
      if (isFloat) {
        double r = numVal(a[0]);
        for (size_t i = 1; i < a.size(); i++) {
          double v = numVal(a[i]);
          if (op == "+") r += v;
          else if (op == "-") r -= v;
          else if (op == "*") r *= v;
          else {
            if (v == 0) throw SchemeError("ERROR (division by zero) : /\n");
            r /= v;
          }
        }
        return new FloatNode(r);
      }
      long long r = static_cast<IntNode *>(a[0])->value;
      for (size_t i = 1; i < a.size(); i++) {
        long long v = static_cast<IntNode *>(a[i])->value;
        if (op == "+") r += v;
        else if (op == "-") r -= v;
        else if (op == "*") r *= v;
        else {
          if (v == 0) throw SchemeError("ERROR (division by zero) : /\n");
          r /= v;
        }
      }
      return new IntNode(r);
    });
  }

  void addCompare(const string &op) {
    addPrim(op, 2, -1, [op](vector<Node *> &a) -> Node * {
      for (Node *n : a)
        if (!n->isNumber()) throw typeErr(op, n);
      bool ok = true;
      for (size_t i = 0; i + 1 < a.size(); i++) {
        double x = numVal(a[i]), y = numVal(a[i + 1]);
        bool r;
        if (op == ">") r = x > y;
        else if (op == ">=") r = x >= y;
        else if (op == "<") r = x < y;
        else if (op == "<=") r = x <= y;
        else r = x == y;
        if (!r) ok = false;
      }
      return boolNode(ok);
    });
  }

  void addStrCompare(const string &op) {
    addPrim(op, 2, -1, [op](vector<Node *> &a) -> Node * {
      for (Node *n : a)
        if (!n->isA(Node::STRING)) throw typeErr(op, n);
      bool ok = true;
      for (size_t i = 0; i + 1 < a.size(); i++) {
        const string &x = static_cast<StringNode *>(a[i])->value;
        const string &y = static_cast<StringNode *>(a[i + 1])->value;
        bool r;
        if (op == "string>?") r = x > y;
        else if (op == "string<?") r = x < y;
        else r = x == y;
        if (!r) ok = false;
      }
      return boolNode(ok);
    });
  }

  // ---------- eval ----------
public:
  Node *eval(Node *expr, Environment *env, int level) {
    if (expr->isA(Node::SYMBOL)) {
      Node *v = env->lookup(symName(expr));
      if (!v) throw SchemeError("ERROR (unbound symbol) : " + symName(expr) + "\n");
      return v;
    }
    if (expr->isAtom()) return expr;
    if (!isProperList(expr)) throw err("non-list", expr);

    ConsNode *c = static_cast<ConsNode *>(expr);
    Node *head = c->car;
    ProcNode *fn = nullptr;
    if (head->isA(Node::SYMBOL)) {
      Node *v = env->lookup(symName(head));
      if (!v) throw SchemeError("ERROR (unbound symbol) : " + symName(head) + "\n");
      if (!v->isA(Node::PROC)) throw err("attempt to apply non-function", v);
      fn = static_cast<ProcNode *>(v);
      if (fn->isPrimitive() && static_cast<PrimitiveProc *>(fn)->special)
        return evalSpecial(fn->name, expr, env, level);
    } else if (head->isA(Node::CONS)) {
      Node *v = eval(head, env, level + 1);
      if (!v) throw err("no return value", head);
      if (!v->isA(Node::PROC)) throw err("attempt to apply non-function", v);
      fn = static_cast<ProcNode *>(v);
      if (fn->isPrimitive() && static_cast<PrimitiveProc *>(fn)->special)
        return evalSpecial(fn->name, expr, env, level);
    } else {
      throw err("attempt to apply non-function", head);
    }

    vector<Node *> argExprs = toVector(c->cdr);
    checkArity(fn, (int)argExprs.size());
    vector<Node *> args;
    for (Node *ae : argExprs) {
      Node *v = eval(ae, env, level + 1);
      if (!v) throw err(PROJECT == 2 ? "no return value" : "unbound parameter", ae);
      args.push_back(v);
    }
    return apply(fn, args, env, level);
  }

  Node *apply(ProcNode *fn, vector<Node *> &args, Environment *callerEnv, int level) {
    if (fn->isPrimitive()) return static_cast<PrimitiveProc *>(fn)->impl(args);
    LambdaProc *lp = static_cast<LambdaProc *>(fn);
    Environment *env = new Environment(global);
    for (size_t i = 0; i < lp->params.size(); i++) env->define(lp->params[i], args[i]);
    Node *r = nullptr;
    for (Node *b : lp->body) r = eval(b, env, level + 1);
    return r;
  }

private:
  void checkArity(ProcNode *fn, int n) {
    if (fn->isPrimitive()) {
      PrimitiveProc *p = static_cast<PrimitiveProc *>(fn);
      if (n < p->minArgs || (p->maxArgs >= 0 && n > p->maxArgs)) throw argNumErr(p->name);
    } else {
      LambdaProc *lp = static_cast<LambdaProc *>(fn);
      if (n != (int)lp->params.size()) throw argNumErr(lp->name);
    }
  }

  Node *evalSpecial(const string &name, Node *expr, Environment *env, int level) {
    vector<Node *> parts = toVector(expr);
    int n = (int)parts.size() - 1;
    if (name == "quote") {
      if (n != 1) throw argNumErr("quote");
      return parts[1];
    }
    if (name == "define") {
      if (level != 0) throw SchemeError("ERROR (level of DEFINE)\n");
      return evalDefine(parts, expr, env, level);
    }
    if (name == "clean-environment") {
      if (level != 0) throw SchemeError("ERROR (level of CLEAN-ENVIRONMENT)\n");
      if (n != 0) throw argNumErr("clean-environment");
      global->vars.clear();
      announce("environment cleaned");
      return &definedMarker;
    }
    if (name == "exit") {
      if (level != 0) throw SchemeError("ERROR (level of EXIT)\n");
      if (n != 0) throw argNumErr("exit");
      throw ExitSignal();
    }
    if (name == "if") {
      if (n != 2 && n != 3) throw argNumErr("if");
      Node *t = eval(parts[1], env, level + 1);
      if (!t) throw err("unbound test-condition", parts[1]);
      if (!t->isA(Node::NIL)) return eval(parts[2], env, level + 1);
      if (n == 3) return eval(parts[3], env, level + 1);
      return nullptr;
    }
    if (name == "cond") {
      if (n < 1) throw err("COND format", expr);
      for (int i = 1; i <= n; i++) {
        if (!parts[i]->isA(Node::CONS) || !isProperList(parts[i]) || toVector(parts[i]).size() < 2)
          throw err("COND format", expr);
      }
      for (int i = 1; i <= n; i++) {
        vector<Node *> cl = toVector(parts[i]);
        bool take = false;
        if (i == n && cl[0]->isA(Node::SYMBOL) && symName(cl[0]) == "else") take = true;
        else {
          Node *t = eval(cl[0], env, level + 1);
          if (!t) throw err("unbound test-condition", cl[0]);
          take = !t->isA(Node::NIL);
        }
        if (take) {
          Node *r = nullptr;
          for (size_t j = 1; j < cl.size(); j++) r = eval(cl[j], env, level + 1);
          return r;
        }
      }
      return nullptr;
    }
    if (name == "and" || name == "or") {
      if (n < 2) throw argNumErr(name);
      Node *r = nullptr;
      for (int i = 1; i <= n; i++) {
        r = eval(parts[i], env, level + 1);
        if (!r) throw err("unbound condition", parts[i]);
        if (name == "and" && r->isA(Node::NIL)) return r;
        if (name == "or" && !r->isA(Node::NIL)) return r;
      }
      return r;
    }
    if (name == "begin") {
      if (n < 1) throw argNumErr("begin");
      Node *r = nullptr;
      for (int i = 1; i <= n; i++) r = eval(parts[i], env, level + 1);
      return r;
    }
    if (name == "lambda") {
      if (n < 2 || !isProperList(parts[1])) throw err("LAMBDA format", expr);
      vector<string> params;
      for (Node *p : toVector(parts[1])) {
        if (!p->isA(Node::SYMBOL)) throw err("LAMBDA format", expr);
        params.push_back(symName(p));
      }
      vector<Node *> body(parts.begin() + 2, parts.end());
      return new LambdaProc("lambda", params, body, env);
    }
    if (name == "let") {
      if (n < 2 || !isProperList(parts[1])) throw err("LET format", expr);
      vector<Node *> binds = toVector(parts[1]);
      for (Node *b : binds) {
        if (!b->isA(Node::CONS) || !isProperList(b)) throw err("LET format", expr);
        vector<Node *> bv = toVector(b);
        if (bv.size() != 2 || !bv[0]->isA(Node::SYMBOL) || isPrimitiveName(symName(bv[0])))
          throw err("LET format", expr);
      }
      Environment *ne = new Environment(env);
      for (Node *b : binds) {
        vector<Node *> bv = toVector(b);
        Node *v = eval(bv[1], env, level + 1);
        if (!v) throw err("no return value", bv[1]);
        ne->define(symName(bv[0]), v);
      }
      Node *r = nullptr;
      for (int i = 2; i <= n; i++) r = eval(parts[i], ne, level + 1);
      return r;
    }
    if (name == "set!") {
      if (n != 2 || !parts[1]->isA(Node::SYMBOL)) throw err("SET! format", expr);
      Node *v = eval(parts[2], env, level + 1);
      if (!v) throw err("no return value", parts[2]);
      Environment *owner = env->findOwner(symName(parts[1]));
      if (!owner || owner == primitives) owner = global;
      owner->define(symName(parts[1]), v);
      return v;
    }
    throw SchemeError("ERROR (internal)\n");
  }

  Node *evalDefine(vector<Node *> &parts, Node *expr, Environment *env, int level) {
    int n = (int)parts.size() - 1;
    if (n < 2) throw err("DEFINE format", expr);
    Node *target = parts[1];
    if (target->isA(Node::SYMBOL)) {
      if (n != 2 || isPrimitiveName(symName(target))) throw err("DEFINE format", expr);
      Node *v = eval(parts[2], env, level + 1);
      if (!v) throw err("no return value", parts[2]);
      global->define(symName(target), v);
      announce(symName(target) + " defined");
      return &definedMarker;
    }
    if (target->isA(Node::CONS) && isProperList(target)) {
      vector<Node *> sig = toVector(target);
      for (Node *s : sig)
        if (!s->isA(Node::SYMBOL)) throw err("DEFINE format", expr);
      string fname = symName(sig[0]);
      if (isPrimitiveName(fname)) throw err("DEFINE format", expr);
      vector<string> params;
      for (size_t i = 1; i < sig.size(); i++) params.push_back(symName(sig[i]));
      vector<Node *> body(parts.begin() + 2, parts.end());
      global->define(fname, new LambdaProc(fname, params, body, env));
      announce(fname + " defined");
      return &definedMarker;
    }
    throw err("DEFINE format", expr);
  }
};

// ===================== Interpreter =====================

class Interpreter {
public:
  void run() {
    string firstLine;
    getline(cin, firstLine);
    cout << "Welcome to OurScheme!\n\n";
    Evaluator evaluator(parser);
    while (true) {
      cout << "> ";
      Node *expr;
      try {
        expr = parser.readSexp();
        parser.lexer.finishSexp();
      } catch (ParseError &e) {
        parser.lexer.skipRestOfLine();
        cout << e.msg << "\n\n";
        continue;
      } catch (NoMoreInput &) {
        cout << "ERROR (no more input) : END-OF-FILE encountered";
        break;
      }
#if PROJECT == 1
      if (isExit(expr)) break;
      cout << Printer::pretty(expr) << "\n";
#else
      try {
        cout << evaluator.evalTop(expr) << "\n";
      } catch (SchemeError &e) {
        cout << e.msg << "\n";
      } catch (ExitSignal &) {
        break;
      }
#endif
    }
    cout << "\nThanks for using OurScheme!";
  }

private:
  Parser parser;
  static bool isExit(Node *e) {
    if (!e->isA(Node::CONS)) return false;
    ConsNode *c = static_cast<ConsNode *>(e);
    return c->car->isA(Node::SYMBOL) && static_cast<SymbolNode *>(c->car)->name == "exit" &&
           c->cdr->isA(Node::NIL);
  }
};

int main() {
  ios::sync_with_stdio(false);
  Interpreter interp;
  interp.run();
  return 0;
}
