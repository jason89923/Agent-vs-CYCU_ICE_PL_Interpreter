// Select the PAL Project (1: reader, 2: evaluator, 3: functions, 4: I/O).
#define PROJECT 3

#include <cmath>
#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace scheme {
using std::string;
using std::vector;
struct Value;
struct Frame;
using V = std::shared_ptr<Value>;
using Env = std::shared_ptr<Frame>;

enum class Kind { Nil, True, Integer, Real, String, Symbol, Pair, Primitive, Closure, Error };

struct Value {
  Kind kind;
  string text;
  double number = 0;
  V car, cdr;
  vector<string> params;
  vector<V> body;

  explicit Value(Kind kind, string text = {}) : kind(kind), text(std::move(text)) {}
  static V atom(Kind kind, string text = {}) {
    return std::make_shared<Value>(kind, std::move(text));
  }
  static V pair(V left, V right) {
    V v = atom(Kind::Pair);
    v->car = std::move(left);
    v->cdr = std::move(right);
    return v;
  }
  static V list(const vector<V>& items, V tail = atom(Kind::Nil)) {
    for (auto i = items.rbegin(); i != items.rend(); ++i) tail = pair(*i, tail);
    return tail;
  }
  static V numeric(double number, bool real) {
    V v = atom(real ? Kind::Real : Kind::Integer);
    v->number = number;
    return v;
  }
  static V boolean(bool b) { return atom(b ? Kind::True : Kind::Nil); }
  bool numeric() const { return kind == Kind::Integer || kind == Kind::Real; }
  bool sym(const string& s) const { return kind == Kind::Symbol && text == s; }
  bool proper() const {
    const Value* p = this;
    while (p->kind == Kind::Pair) p = p->cdr.get();
    return p->kind == Kind::Nil;
  }
  vector<V> elements() const {
    vector<V> result;
    for (auto p = this; p->kind == Kind::Pair; p = p->cdr.get()) result.push_back(p->car);
    return result;
  }
};

struct Frame {
  Env parent;
  std::unordered_map<string, V> bindings;
  explicit Frame(Env parent = {}) : parent(std::move(parent)) {}
  V lookup(const string& name) const {
    for (auto f = this; f; f = f->parent.get()) {
      auto i = f->bindings.find(name);
      if (i != f->bindings.end()) return i->second;
    }
    return {};
  }
};

class Printer {
 public:
  static string format(const V& v, int indent = 0) {
    switch (v->kind) {
      case Kind::Nil: return "nil";
      case Kind::True: return "#t";
      case Kind::String: return '"' + v->text + '"';
      case Kind::Error: return v->text;
      case Kind::Symbol: return v->text;
      case Kind::Primitive:
      case Kind::Closure: return "#<procedure " + v->text + '>';
      case Kind::Integer:
      case Kind::Real: {
        std::ostringstream s;
        s << std::fixed << std::setprecision(v->kind == Kind::Real ? 3 : 0) << v->number;
        return s.str();
      }
      case Kind::Pair: {
        string out = "( " + format(v->car, indent + 2);
        const string separator = '\n' + string(indent + 2, ' ');
        V p = v->cdr;
        while (p->kind == Kind::Pair) {
          out += separator + format(p->car, indent + 2);
          p = p->cdr;
        }
        if (p->kind != Kind::Nil) out += separator + "." + separator + format(p, indent + 2);
        return out + '\n' + string(indent, ' ') + ')';
      }
    }
    return {};
  }
};

struct ReadError : std::runtime_error {
  bool eof;
  explicit ReadError(const string& s, bool eof = false) : std::runtime_error(s), eof(eof) {}
};

class Reader {
  enum class Type { Left, Right, Quote, Dot, Atom, String };
  struct Token { Type type; string text; int line, column; };
  std::istream& in;
  int line = 1, column = 1;
  bool atBoundary = false;

  int peek() { return in.peek(); }
  int take() {
    int c = in.get();
    if (c == '\n') { ++line; column = 1; }
    else if (c != EOF) ++column;
    return c;
  }
  static bool separator(int c) {
    return c == EOF || std::isspace(c) || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';';
  }
  void skipLine() {
    while (peek() != EOF && peek() != '\n') take();
  }
  static string location(int l, int c) {
    return " at Line " + std::to_string(l) + " Column " + std::to_string(c);
  }
  static ReadError end() {
    return ReadError("ERROR (no more input) : END-OF-FILE encountered", true);
  }
  Token scan() {
    while (std::isspace(peek()) || peek() == ';') {
      if (peek() == ';') skipLine();
      else take();
    }
    int c = peek();
    Token t{Type::Atom, {}, line, column};
    if (c == EOF) throw end();
    take();
    if (c == '(' || c == ')' || c == '\'') {
      t.type = c == '(' ? Type::Left : c == ')' ? Type::Right : Type::Quote;
      t.text += static_cast<char>(c);
    } else if (c == '"') {
      t.type = Type::String;
      while (true) {
        c = peek();
        if (c == EOF || c == '\n' || c == '\r')
          throw ReadError("ERROR (no closing quote) : END-OF-LINE encountered" + location(line, column));
        take();
        if (c == '"') break;
        if (c == '\\') {
          int next = peek();
          if (next == 'n' || next == 't' || next == '"' || next == '\\') {
            take();
            c = next == 'n' ? '\n' : next == 't' ? '\t' : next;
          }
        }
        t.text += static_cast<char>(c);
      }
    } else {
      t.text += static_cast<char>(c);
      while (!separator(peek())) t.text += static_cast<char>(take());
      if (t.text == ".") t.type = Type::Dot;
    }
    return t;
  }
  static V atom(const string& s) {
    if (s == "nil" || s == "#f") return Value::atom(Kind::Nil);
    if (s == "t" || s == "#t") return Value::atom(Kind::True);
    bool dot = false, digit = false, valid = true;
    for (size_t i = (s[0] == '+' || s[0] == '-') ? 1 : 0; i < s.size(); ++i) {
      if (s[i] >= '0' && s[i] <= '9') digit = true;
      else if (s[i] == '.' && !dot) dot = true;
      else valid = false;
    }
    if (!valid || !digit) return Value::atom(Kind::Symbol, s);
    double n = std::strtod(s.c_str(), nullptr);
    return Value::numeric(n == 0 ? 0 : n, dot);
  }
  static ReadError unexpected(const Token& t, const string& expected) {
    return ReadError("ERROR (unexpected token) : " + expected + " expected when token" +
                     location(t.line, t.column) + " is >>" +
                     (t.type == Type::String ? '"' + t.text + '"' : t.text) + "<<");
  }
  V parse(const Token& t) {
    switch (t.type) {
      case Type::Atom: return atom(t.text);
      case Type::String: return Value::atom(Kind::String, t.text);
      case Type::Quote: return Value::list({Value::atom(Kind::Symbol, "quote"), parse(scan())});
      case Type::Left: {
        vector<V> items;
        Token next = scan();
        while (next.type != Type::Right) {
          if (next.type == Type::Dot && !items.empty()) {
            V tail = parse(scan());
            next = scan();
            if (next.type != Type::Right) throw unexpected(next, "')'");
            return Value::list(items, tail);
          }
          items.push_back(parse(next));
          next = scan();
        }
        return Value::list(items);
      }
      default: throw unexpected(t, "atom or '('");
    }
  }

 public:
  explicit Reader(std::istream& in) : in(in) {}
  V read() {
    atBoundary = false;
    return parse(scan());
  }
  void nextExpression(bool recover = false) {
    if (atBoundary) return;
    atBoundary = true;
    if (recover) skipLine();
    line = 1;
    column = 1;
    int c;
    while ((c = peek()) == ' ' || c == '\t' || c == '\r') take();
    if (peek() == ';') skipLine();
    if (peek() == '\n') { take(); line = 1; }
  }
};

struct EvalError : std::runtime_error {
  using std::runtime_error::runtime_error;
};
struct Stop {};
struct Result {
  V value;
  V missing;
  Result(V v = {}, V m = {}) : value(std::move(v)), missing(std::move(m)) {}
};

class Interpreter {
  Reader reader;
  std::ostream& out;
  Env primitives = std::make_shared<Frame>();
  Env global = std::make_shared<Frame>(primitives);
  bool verbose = true;

  [[noreturn]] static void error(const string& message) { throw EvalError("ERROR (" + message + ")"); }
  [[noreturn]] static void error(const string& message, const string& detail) {
    throw EvalError("ERROR (" + message + ") : " + detail);
  }
  [[noreturn]] static void error(const string& message, const V& detail) {
    error(message, Printer::format(detail));
  }
  static void arity(const string& name, size_t count, size_t min, size_t max = size_t(-1)) {
    if (count < min || count > max) error("incorrect number of arguments", name);
  }
  static void exact(const string& name, size_t count, size_t expected) {
    arity(name, count, expected, expected);
  }
  static void type(const string& name, bool ok, const V& v) {
    if (!ok) error(name + " with incorrect argument type", v);
  }
  static bool equal(const V& a, const V& b, bool structural) {
    if (a == b) return true;
    if (a->kind != b->kind) return false;
    switch (a->kind) {
      case Kind::Pair: return structural && equal(a->car, b->car, true) && equal(a->cdr, b->cdr, true);
      case Kind::String:
      case Kind::Error: return structural && a->text == b->text;
      case Kind::Symbol:
      case Kind::Primitive: return a->text == b->text;
      case Kind::Integer:
      case Kind::Real: return a->number == b->number;
      case Kind::Nil:
      case Kind::True: return true;
      default: return false;
    }
  }
  bool validName(const V& v, bool reserved = true) const {
    return v->kind == Kind::Symbol && (!reserved || !primitives->lookup(v->text));
  }
  V closure(const string& name, const vector<V>& params, const vector<V>& exprs,
            size_t start, const string& form, const V& call) {
    V f = Value::atom(Kind::Closure, name);
    for (const V& p : params) {
      if (!validName(p, false)) error(form + " format", call);
      f->params.push_back(p->text);
    }
    f->body.assign(exprs.begin() + start, exprs.end());
    return f;
  }
  Result sequence(const vector<V>& exprs, size_t start, const Env& env) {
    Result r;
    for (size_t i = start; i < exprs.size(); ++i) r = eval(exprs[i], env);
    return r;
  }
  V require(const V& expr, const Env& env, const string& context) {
    Result r = eval(expr, env);
    if (!r.value) error(PROJECT == 2 ? "no return value" : context, r.missing ? r.missing : expr);
    return r.value;
  }
  static bool is(const string& name, const string& options) {
    return options.find(' ' + name + ' ') != string::npos;
  }
  Result eval(const V& expr, const Env& env, bool top = false) {
    if (expr->kind == Kind::Symbol) {
      V v = env->lookup(expr->text);
      if (!v) error("unbound symbol", expr->text);
      return v;
    }
    if (expr->kind != Kind::Pair) return expr;
    if (!expr->proper()) error("non-list", expr);
    Result callee = eval(expr->car, env);
    if (!callee.value) error("no return value", callee.missing);
    V f = callee.value;
    if (f->kind != Kind::Primitive && f->kind != Kind::Closure)
      error("attempt to apply non-function", f);
    vector<V> args = expr->cdr->elements();
    const size_t n = args.size();
    const string& op = f->text;
    if (f->kind == Kind::Closure) {
      exact(op, n, f->params.size());
      Env local = std::make_shared<Frame>(global);
      for (size_t i = 0; i < n; ++i) local->bindings[f->params[i]] = require(args[i], env, "unbound parameter");
      Result result = sequence(f->body, 0, local);
      return result.value ? result : Result({}, expr);
    }
    if (is(op, " define clean-environment exit ") && !top) {
      string upper = op;
      for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
      error("level of " + upper);
    }
    if (op == "exit") {
      exact(op, n, 0);
      throw Stop{};
    }
    if (op == "clean-environment") {
      exact(op, n, 0);
      global->bindings.clear();
      if (verbose) out << "environment cleaned\n";
      return {};
    }
    if (op == "quote") {
      exact(op, n, 1);
      return args[0];
    }
    if (op == "define") {
      if (n < 2) error("DEFINE format", expr);
      string name;
      V value;
      if (validName(args[0]) && n == 2) {
        name = args[0]->text;
        value = require(args[1], env, "no return value");
      } else if (PROJECT >= 3 && args[0]->kind == Kind::Pair && args[0]->proper() && validName(args[0]->car)) {
        name = args[0]->car->text;
        value = closure(name, args[0]->cdr->elements(), args, 1, "DEFINE", expr);
      } else error("DEFINE format", expr);
      global->bindings[name] = value;
      if (verbose) out << name << " defined\n";
      return {};
    }
    if (op == "lambda") {
      if (n < 2 || !args[0]->proper()) error("LAMBDA format", expr);
      return closure(op, args[0]->elements(), args, 1, "LAMBDA", expr);
    }
    if (op == "let") {
      if (n < 2 || !args[0]->proper()) error("LET format", expr);
      auto bindings = args[0]->elements();
      for (const V& binding : bindings) {
        auto fields = binding->elements();
        if (!binding->proper() || fields.size() != 2 || !validName(fields[0], PROJECT == 4))
          error("LET format", expr);
      }
      Env local = std::make_shared<Frame>(env);
      for (const V& binding : bindings)
        local->bindings[binding->car->text] = require(binding->cdr->car, env, "no return value");
      Result r = sequence(args, 1, local);
      return r.value ? r : Result({}, expr);
    }
    if (op == "set!") {
      if (n != 2 || !validName(args[0])) error("SET! format", expr);
      V val = require(args[1], env, "no return value");
      for (auto f = env; f; f = f->parent) {
        auto i = f->bindings.find(args[0]->text);
        if (i != f->bindings.end()) { i->second = val; return val; }
      }
      global->bindings[args[0]->text] = val;
      return val;
    }
    if (op == "if") {
      arity(op, n, 2, 3);
      if (require(args[0], env, "unbound test-condition")->kind != Kind::Nil) return eval(args[1], env);
      if (n == 3) return eval(args[2], env);
      if (PROJECT == 2) error("no return value", expr);
      return Result({}, expr);
    }
    if (op == "cond") {
      if (!n) error("COND format", expr);
      for (const V& clause : args)
        if (!clause->proper() || clause->kind != Kind::Pair || clause->cdr->kind != Kind::Pair)
          error("COND format", expr);
      for (size_t i = 0; i < n; ++i) {
        auto clause = args[i]->elements();
        if ((i + 1 == n && clause[0]->sym("else")) ||
            require(clause[0], env, "unbound test-condition")->kind != Kind::Nil)
          return sequence(clause, 1, env);
      }
      if (PROJECT == 2) error("no return value", expr);
      return Result({}, expr);
    }
    if (op == "begin") {
      arity(op, n, 1);
      return sequence(args, 0, env);
    }
    if (op == "and" || op == "or") {
      arity(op, n, 2);
      V r;
      for (const V& arg : args) {
        r = require(arg, env, "unbound condition");
        if ((r->kind != Kind::Nil) == (op == "or")) break;
      }
      return r;
    }
    return primitive(op, args, env);
  }

  Result primitive(const string& op, vector<V> args, const Env& env) {
    const size_t n = args.size();
    const bool arithmetic = is(op, " + - * / ");
    const bool comparison = is(op, " > >= < <= = ");
    const bool strings = is(op, " string-append string>? string<? string=? ");
    if (arithmetic || comparison || strings) arity(op, n, 2);
    else if (is(op, " cons eqv? equal? ")) exact(op, n, 2);
    else if (is(op, " read newline ")) exact(op, n, 0);
    else if (op != "list" && op != "verbose?") exact(op, n, 1);
    else if (op == "verbose?") exact(op, n, 0);
    for (V& arg : args) {
      arg = require(arg, env, "unbound parameter");
      if (arithmetic || comparison) type(op, arg->numeric(), arg);
      if (strings) type(op, arg->kind == Kind::String, arg);
    }
    if (op == "cons") return Value::pair(args[0], args[1]);
    if (op == "list") return Value::list(args);
    if (op == "car" || op == "cdr") {
      type(op, args[0]->kind == Kind::Pair, args[0]);
      return op == "car" ? args[0]->car : args[0]->cdr;
    }
    if (op == "eqv?" || op == "equal?") return Value::boolean(equal(args[0], args[1], op == "equal?"));
    if (arithmetic) {
      double val = args[0]->number;
      bool real = false;
      for (const V& a : args) real |= a->kind == Kind::Real;
      for (size_t i = 1; i < n; ++i) {
        double x = args[i]->number;
        if (op == "+") val += x;
        if (op == "-") val -= x;
        if (op == "*") val *= x;
        if (op == "/") {
          if (!x) error("division by zero", op);
          val /= x;
          if (!real) val = std::trunc(val);
        }
      }
      return Value::numeric(val == 0 ? 0 : val, real);
    }
    if (comparison || (strings && op != "string-append")) {
      bool ok = true;
      for (size_t i = 1; i < n; ++i) {
        const V& x = args[i - 1];
        const V& y = args[i];
        if (op == ">") ok &= x->number > y->number;
        if (op == ">=") ok &= x->number >= y->number;
        if (op == "<") ok &= x->number < y->number;
        if (op == "<=") ok &= x->number <= y->number;
        if (op == "=") ok &= x->number == y->number;
        if (op == "string>?") ok &= x->text > y->text;
        if (op == "string<?") ok &= x->text < y->text;
        if (op == "string=?") ok &= x->text == y->text;
      }
      return Value::boolean(ok);
    }
    if (op == "string-append") {
      string s;
      for (const V& v : args) s += v->text;
      return Value::atom(Kind::String, s);
    }
    if (op == "read") {
      reader.nextExpression();
      try { return reader.read(); }
      catch (const ReadError& e) {
        if (!e.eof) reader.nextExpression(true);
        return Value::atom(Kind::Error, '"' + string(e.what()) + '"');
      }
    }
    if (op == "newline") { out << '\n'; return Value::atom(Kind::Nil); }
    if (op == "verbose?") return Value::boolean(verbose);
    const V& v = args[0];
    Kind k = v->kind;
    if (op == "display-string") {
      type(op, k == Kind::String, v);
      out << v->text;
      return v;
    }
    if (op == "write") { out << Printer::format(v); return v; }
    if (op == "eval") return eval(v, global, true);
    if (op == "create-error-object") {
      type(op, k == Kind::String, v);
      return Value::atom(Kind::Error, Printer::format(v));
    }
    if (op == "symbol->string") {
      type(op, k == Kind::Symbol, v);
      return Value::atom(Kind::String, v->text);
    }
    if (op == "number->string") {
      type(op, v->numeric(), v);
      return Value::atom(Kind::String, Printer::format(v));
    }
    if (op == "verbose") { verbose = k != Kind::Nil; return Value::boolean(verbose); }
    bool b = false;
    if (op == "atom?") b = k != Kind::Pair && k != Kind::Primitive && k != Kind::Closure;
    if (op == "pair?") b = k == Kind::Pair;
    if (op == "list?") b = v->proper();
    if (op == "null?" || op == "not") b = k == Kind::Nil;
    if (op == "integer?") b = k == Kind::Integer;
    if (op == "real?" || op == "number?") b = v->numeric();
    if (op == "string?") b = k == Kind::String;
    if (op == "boolean?") b = k == Kind::Nil || k == Kind::True;
    if (op == "symbol?") b = k == Kind::Symbol;
    if (op == "error-object?") b = k == Kind::Error;
    if (op == "procedure?") b = k == Kind::Primitive || k == Kind::Closure;
    return Value::boolean(b);
  }

 public:
  Interpreter(std::istream& in, std::ostream& out) : reader(in), out(out) {
    string names = "cons list quote define car cdr atom? pair? list? null? integer? real? number? "
                   "string? boolean? symbol? + - * / not and or > >= < <= = string-append string>? "
                   "string<? string=? eqv? equal? begin if cond clean-environment exit";
    if (PROJECT >= 3) names += " lambda let";
    if (PROJECT >= 4) names += " set! read write display-string newline eval create-error-object "
                              "error-object? symbol->string number->string verbose verbose?";
    std::istringstream words(names);
    for (string name; words >> name;) primitives->bindings[name] = Value::atom(Kind::Primitive, name);
  }
  void run() {
    out << "Welcome to OurScheme!\n\n";
    while (true) {
      out << "> ";
      try {
        V expr = reader.read();
        if (PROJECT == 1) {
          if (expr->kind == Kind::Pair && expr->car->sym("exit") && expr->cdr->kind == Kind::Nil)
            throw Stop{};
          out << Printer::format(expr) << "\n\n";
        } else {
          Result r = eval(expr, global, true);
          if (r.value) out << Printer::format(r.value) << "\n\n";
          else if (r.missing) error("no return value", r.missing);
          else out << '\n';
        }
        reader.nextExpression();
      } catch (const Stop&) {
        out << '\n';
        break;
      } catch (const ReadError& e) {
        out << e.what() << '\n';
        if (e.eof) break;
        out << '\n';
        reader.nextExpression(true);
      } catch (const EvalError& e) {
        out << e.what() << "\n\n";
        reader.nextExpression();
      }
    }
    out << "Thanks for using OurScheme!\n";
  }
};
}

int main() {
  int test;
  if (!(std::cin >> test)) return 0;
  std::cin.ignore(1000000, '\n');
  scheme::Interpreter(std::cin, std::cout).run();
}
