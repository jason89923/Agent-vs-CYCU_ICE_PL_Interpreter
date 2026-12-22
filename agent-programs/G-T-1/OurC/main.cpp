// Select the PAL project: 1 = calculator, 2 = parse-only Our-C, 3/4 = interpreter.
#define PROJECT 4

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace std;

enum class Kind { End, Bad, Id, Keyword, Number, String, Char, Bool, Symbol };
struct Token {
  Kind kind;
  string text;
  int line;
};

class Lexer {
 public:
  static vector<Token> scan(const string& s, bool calc) {
    vector<Token> out;
    const set<string> keys{"int", "float", "bool", "char", "string", "void",
                           "if", "else", "while", "do", "return"};
    const set<string> doubles = calc
        ? set<string>{":=", "<=", ">=", "<>"}
        : set<string>{"++", "--", "+=", "-=", "*=", "/=", "%=", "==", "!=",
                      "<=", ">=", "<<", ">>", "&&", "||"};
    const string singles = calc ? "+-*/=<>();" : "+-*/%<>=!&|^(){},;?:[]";
    const auto alpha = [](char c) { return isalpha(static_cast<unsigned char>(c)) != 0; };
    const auto digit = [](char c) { return isdigit(static_cast<unsigned char>(c)) != 0; };
    int line = 1;
    for (size_t i = 0; i < s.size();) {
      char c = s[i];
      if (isspace(static_cast<unsigned char>(c))) {
        line += c == '\n';
        ++i;
        continue;
      }
      if (s.compare(i, 2, "//") == 0) {
        while (i < s.size() && s[i] != '\n') ++i;
        continue;
      }
      const size_t start = i++;
      Kind kind = Kind::Bad;
      if (alpha(c) || (!calc && c == '_')) {
        while (i < s.size() && (alpha(s[i]) || digit(s[i]) || s[i] == '_')) ++i;
        string word = s.substr(start, i - start);
        kind = !calc && keys.count(word) ? Kind::Keyword : !calc &&
            (word == "true" || word == "false") ? Kind::Bool : Kind::Id;
      } else if (digit(c) || (c == '.' && i < s.size() && digit(s[i]))) {
        while (i < s.size() && digit(s[i])) ++i;
        if (c != '.' && i < s.size() && s[i] == '.') {
          ++i;
          while (i < s.size() && digit(s[i])) ++i;
        }
        kind = Kind::Number;
      } else if (!calc && (c == '"' || c == '\'')) {
        while (i < s.size() && s[i] != '\n' && s[i] != c) {
          if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] != '\n') ++i;
          ++i;
        }
        if (i < s.size() && s[i] == c) {
          ++i;
          kind = c == '"' ? Kind::String : Kind::Char;
        } else i = start + 1;
      } else if (doubles.count(s.substr(start, 2))) {
        ++i;
        kind = Kind::Symbol;
      } else if (singles.find(c) != string::npos) {
        kind = Kind::Symbol;
      }
      out.push_back({kind, s.substr(start, i - start), line});
    }
    out.push_back({Kind::End, "", line});
    return out;
  }
};

struct ParseError {
  enum Reason { Unexpected, Unknown, Undefined, Runtime } reason;
  Token token;
};

class TokenStream {
 protected:
  vector<Token> tokens;
  size_t pos = 0;
  explicit TokenStream(vector<Token> t) : tokens(move(t)) {}
  const Token& peek(size_t offset = 0) const {
    return tokens[min(pos + offset, tokens.size() - 1)];
  }
  bool at(const string& s) const { return peek().text == s; }
  bool end() const { return peek().kind == Kind::End; }
  Token take() {
    Token t = peek();
    if (!end()) ++pos;
    return t;
  }
  bool eat(const string& s) {
    if (!at(s)) return false;
    take();
    return true;
  }
  [[noreturn]] void unexpected() const {
    throw ParseError{peek().kind == Kind::Bad ? ParseError::Unknown : ParseError::Unexpected, peek()};
  }
  void need(const string& s) { if (!eat(s)) unexpected(); }
  Token needKind(Kind type) {
    if (peek().kind != type) unexpected();
    return take();
  }
  void discardLine(int line) {
    while (!end() && peek().line <= line) take();
  }
};

class Calculator : private TokenStream {
  struct Number { double value; bool real; };
  map<string, Number> vars;

  Number factor() {
    if (eat("(")) {
      Number value = arithmetic();
      need(")");
      return value;
    }
    if (peek().kind == Kind::Id) {
      Token token = take();
      auto found = vars.find(token.text);
      if (found == vars.end()) throw ParseError{ParseError::Undefined, token};
      return found->second;
    }
    int sign = eat("-") ? -1 : (eat("+"), 1);
    auto text = needKind(Kind::Number).text;
    return {sign * strtod(text.c_str(), nullptr), text.find('.') != string::npos};
  }
  Number term() {
    Number a = factor();
    while (at("*") || at("/")) {
      Token op = take();
      Number b = factor();
      a.real |= b.real;
      if (op.text == "*") a.value *= b.value;
      else {
        if (b.value == 0) throw ParseError{ParseError::Runtime, op};
        a.value /= b.value;
        if (!a.real) a.value = trunc(a.value);
      }
    }
    return a;
  }
  Number arithmetic() {
    Number a = term();
    while (at("+") || at("-")) {
      bool plus = take().text == "+";
      Number b = term();
      a = {plus ? a.value + b.value : a.value - b.value, a.real || b.real};
    }
    return a;
  }
  void print(Number a) const {
    cout << "> " << fixed << setprecision(a.real ? 3 : 0)
         << (a.value == 0 ? 0 : a.value) << '\n';
  }
 public:
  explicit Calculator(const string& source) : TokenStream(Lexer::scan(source, true)) {}
  void run() {
    cout << "Program starts...\n";
    while (!end()) {
      if (at("quit")) break;
      try {
        if (peek().kind == Kind::Id && peek(1).text == ":=") {
          string name = take().text;
          take();
          Number result = arithmetic();
          need(";");
          vars[name] = result;
          print(result);
        } else {
          if (peek().kind == Kind::Id && !vars.count(peek().text)) {
            static const set<string> followers{"+", "-", "*", "/", "=", "<>", "<", ">", "<=", ">=", ";"};
            if (!followers.count(peek(1).text)) {
              take();
              unexpected();
            }
          }
          Number a = arithmetic();
          if (at("=") || at("<>") || at("<") || at(">") || at("<=") || at(">=")) {
            string op = take().text;
            Number b = arithmetic();
            need(";");
            double diff = a.value - b.value;
            constexpr double eps = 0.0001;
            bool equal = abs(diff) <= eps;
            bool result = op == "=" ? equal : op == "<>" ? !equal :
                op == ">" ? diff > eps : op == "<" ? diff < -eps :
                op == ">=" ? diff >= -eps : diff <= eps;
            cout << "> " << (result ? "true" : "false") << '\n';
          } else {
            need(";");
            print(a);
          }
        }
      } catch (const ParseError& e) {
        if (e.token.kind == Kind::End) break;
        if (e.reason == ParseError::Runtime) cout << "> Error\n";
        else {
          cout << "> " << (e.reason == ParseError::Unexpected ? "Unexpected token :" :
              e.reason == ParseError::Unknown ? "Unrecognized token with first char :" :
              "Undefined identifier :") << " '" << e.token.text << "'\n";
        }
        discardLine(e.token.line);
      }
    }
    cout << "> Program exits...\n";
  }
};

enum class Type { Void, Int, Float, Bool, Char, String, Out, In };

struct Decl {
  Type type;
  string name;
  int length = -1;
  string extent;
  bool ref = false;
};

struct Expr;
using E = shared_ptr<Expr>;
struct Expr {
  enum Tag { Literal, Name, Index, Call, Unary, Postfix, Binary, Pick, Group } tag;
  Token token;
  vector<E> args;
  Expr(Tag tag, Token token, vector<E> args)
      : tag(tag), token(move(token)), args(move(args)) {}
};

struct Stmt;
using S = shared_ptr<Stmt>;
struct Stmt {
  enum Tag { Expression, Block, Declaration, If, While, Do, Return } tag;
  E expr;
  vector<S> body;
  vector<Decl> declarations;
  explicit Stmt(Tag tag, E expr = nullptr) : tag(tag), expr(move(expr)) {}
};

struct Function {
  Type result;
  vector<Decl> params;
  S body;
  vector<Token> source;
};

class Parser : private TokenStream {
  const set<string> builtins{"cin", "cout", "Done", "ListAllVariables", "ListAllFunctions",
                              "ListVariable", "ListFunction"};
  vector<set<string>> names{1};

  static E node(Expr::Tag tag, Token t, vector<E> args = {}) {
    return make_shared<Expr>(tag, move(t), move(args));
  }
  bool known(const string& s) const {
    for (const auto& scope : names) if (scope.count(s)) return true;
    return builtins.count(s) != 0;
  }
  static bool variableType(const string& s) {
    return s == "int" || s == "float" || s == "bool" || s == "char" || s == "string";
  }
  static Type typeOf(const string& s) {
    if (s == "int") return Type::Int;
    if (s == "float") return Type::Float;
    if (s == "bool") return Type::Bool;
    if (s == "char") return Type::Char;
    if (s == "string") return Type::String;
    return Type::Void;
  }
  static int precedence(const string& op) {
    if (op == ",") return 1;
    if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=") return 2;
    if (op == "?") return 3;
    if (op == "||") return 4;
    if (op == "&&") return 5;
    if (op == "|") return 6;
    if (op == "^") return 7;
    if (op == "&") return 8;
    if (op == "==" || op == "!=") return 9;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return 10;
    if (op == "<<" || op == ">>") return 11;
    if (op == "+" || op == "-") return 12;
    if (op == "*" || op == "/" || op == "%") return 13;
    return 0;
  }
  E identifier(bool allowCall, bool allowPostfix) {
    Token name = needKind(Kind::Id);
    if (!known(name.text)) throw ParseError{ParseError::Undefined, name};
    if (allowCall && eat("(")) {
      vector<E> args;
      if (!at(")")) {
        do { args.push_back(expr(2)); } while (eat(","));
      }
      need(")");
      return node(Expr::Call, name, move(args));
    }
    E result = node(Expr::Name, name);
    if (eat("[")) {
      result = node(Expr::Index, name, {expr()});
      need("]");
    }
    if (allowPostfix && (at("++") || at("--"))) result = node(Expr::Postfix, take(), {result});
    return result;
  }
  E primary(bool allowPostfix = true) {
    if (peek().kind == Kind::Id) return identifier(true, allowPostfix);
    if (peek().kind == Kind::Number || peek().kind == Kind::Bool ||
        peek().kind == Kind::String || peek().kind == Kind::Char) return node(Expr::Literal, take());
    if (at("(")) {
      Token open = take();
      E inner = expr();
      need(")");
      return node(Expr::Group, open, {inner});
    }
    unexpected();
  }
  E unary(bool signedOperand = false) {
    if (at("+") || at("-") || at("!")) {
      Token sign = take();
      return node(Expr::Unary, sign, {unary(true)});
    }
    if (!signedOperand && (at("++") || at("--"))) {
      Token sign = take();
      return node(Expr::Unary, sign, {identifier(false, false)});
    }
    return primary(!signedOperand);
  }
  E expr(int minPrec = 1) {
    E left = unary();
    for (;;) {
      if (peek().kind != Kind::Symbol) break;
      int prec = precedence(peek().text);
      if (prec < minPrec) break;
      if (prec == 2 && left->tag != Expr::Name && left->tag != Expr::Index) unexpected();
      Token op = take();
      if (op.text == "?") {
        E yes = expr(2);
        need(":");
        E no = expr(2);
        left = node(Expr::Pick, op, {left, yes, no});
      } else {
        E right = expr(prec == 2 ? prec : prec + 1);
        left = node(Expr::Binary, op, {left, right});
      }
    }
    return left;
  }
  Decl declarator(Type type, Token name, bool ref = false) {
    Decl d{type, move(name.text), -1, "", ref};
    if (eat("[")) {
      Token n = peek();
      if (n.kind != Kind::Number && n.kind != Kind::Bool &&
          n.kind != Kind::String && n.kind != Kind::Char) unexpected();
      d.extent = take().text;
      d.length = static_cast<int>(min(100000.0, max(0.0, strtod(d.extent.c_str(), nullptr))));
      need("]");
    }
    return d;
  }
  vector<Decl> varDecls(Type type, Token first) {
    vector<Decl> decls;
    decls.push_back(declarator(type, move(first)));
    while (eat(",")) decls.push_back(declarator(type, needKind(Kind::Id)));
    need(";");
    return decls;
  }
  S block() {
    auto s = make_shared<Stmt>(Stmt::Block);
    need("{");
    names.emplace_back();
    while (!eat("}")) {
      if (variableType(peek().text)) {
        Type type = typeOf(take().text);
        auto d = make_shared<Stmt>(Stmt::Declaration);
        d->declarations = varDecls(type, needKind(Kind::Id));
        for (const Decl& decl : d->declarations) names.back().insert(decl.name);
        s->body.push_back(d);
      } else s->body.push_back(statement());
    }
    names.pop_back();
    return s;
  }
  S statement() {
    if (at("{")) return block();
    if (eat(";")) return make_shared<Stmt>(Stmt::Expression);
    if (eat("if")) {
      need("(");
      auto s = make_shared<Stmt>(Stmt::If, expr());
      need(")");
      s->body.push_back(statement());
      if (eat("else")) s->body.push_back(statement());
      return s;
    }
    if (eat("while")) {
      need("(");
      auto s = make_shared<Stmt>(Stmt::While, expr());
      need(")");
      s->body.push_back(statement());
      return s;
    }
    if (eat("do")) {
      auto s = make_shared<Stmt>(Stmt::Do);
      s->body.push_back(statement());
      need("while");
      need("(");
      s->expr = expr();
      need(")");
      need(";");
      return s;
    }
    if (eat("return")) {
      auto s = make_shared<Stmt>(Stmt::Return);
      if (!at(";")) s->expr = expr();
      need(";");
      return s;
    }
    auto s = make_shared<Stmt>(Stmt::Expression, expr());
    need(";");
    return s;
  }
 public:
  struct Unit {
    vector<Decl> vars;
    string fnName;
    shared_ptr<Function> fn;
    S stmt;
  };
  explicit Parser(vector<Token> t) : TokenStream(move(t)) {}
  bool finished() const { return end(); }
  int currentLine() const { return peek().line; }
  int lastLine() const { return pos ? tokens[pos - 1].line : 0; }
  void recover(int line) {
    names.resize(1);
    discardLine(line);
  }
  Unit next() {
    const size_t start = pos;
    if (!variableType(peek().text) && !at("void")) return {{}, {}, {}, statement()};
    Type type = typeOf(take().text);
    Token name = needKind(Kind::Id);
    if (!at("(") && type != Type::Void) {
      auto vars = varDecls(type, name);
      for (const auto& d : vars) names.front().insert(d.name);
      return {move(vars), {}, {}, {}};
    }
    need("(");
    auto fn = make_shared<Function>();
    fn->result = type;
    names.emplace_back();
    names.back().insert(name.text);
    if (!eat("void") && !at(")")) {
      do {
        if (!variableType(peek().text)) unexpected();
        Type paramType = typeOf(take().text);
        bool ref = eat("&");
        fn->params.push_back(declarator(paramType, needKind(Kind::Id), ref));
        names.back().insert(fn->params.back().name);
      } while (eat(","));
    }
    need(")");
    fn->body = block();
    names.pop_back();
    names.front().insert(name.text);
    fn->source.assign(tokens.begin() + start, tokens.begin() + pos);
    return {{}, name.text, fn, {}};
  }
};

static string typeText(Type type) {
  switch (type) {
    case Type::Int: return "int";
    case Type::Float: return "float";
    case Type::Bool: return "bool";
    case Type::Char: return "char";
    case Type::String: return "string";
    default: return "void";
  }
}

static string unquote(const string& text) {
  string result;
  for (size_t i = 1; i + 1 < text.size(); ++i) {
    char ch = text[i];
    if (ch == '\\' && i + 2 < text.size()) {
      ch = text[++i];
      if (ch == 'n') ch = '\n';
      else if (ch == 't') ch = '\t';
      else if (ch == 'r') ch = '\r';
      else if (ch == '0') ch = '\0';
    }
    result += ch;
  }
  return result;
}

struct Value {
  Type type = Type::Void;
  double n = 0;
  string s;
  double number() const { return type == Type::String ? strtod(s.c_str(), nullptr) : n; }
  int32_t integer() const {
    double num = number();
    if (!isfinite(num)) return 0;
    if (num >= -2147483648.0 && num < 2147483648.0) return static_cast<int32_t>(num);
    double wrapped = fmod(trunc(num), 4294967296.0);
    if (wrapped < 0) wrapped += 4294967296.0;
    return static_cast<int32_t>(static_cast<uint32_t>(wrapped));
  }
  bool truth() const { return type == Type::String ? !s.empty() : number() != 0; }
  string text() const {
    if (type == Type::String) return s;
    if (type == Type::Char) return string(1, static_cast<char>(integer()));
    if (type == Type::Bool) return truth() ? "true" : "false";
    if (type == Type::Int) return to_string(integer());
    if (type == Type::Float) {
      ostringstream os;
      os << n;
      return os.str();
    }
    return "";
  }
  Value convert(Type target) const {
    if (target == Type::String) return {target, 0, text()};
    if (target == Type::Bool) return {target, truth() ? 1.0 : 0.0, {}};
    if (target == Type::Char) return {target, static_cast<double>(type == Type::String ?
        (s.empty() ? '\0' : s[0]) : static_cast<char>(integer())), {}};
    if (target == Type::Int) return {target, static_cast<double>(integer()), {}};
    if (target == Type::Float) return {target, number(), {}};
    return {target, 0, {}};
  }
  static Value fromToken(const Token& t) {
    if (t.kind == Kind::String) return {Type::String, 0, unquote(t.text)};
    if (t.kind == Kind::Char) {
      auto chars = unquote(t.text);
      return {Type::Char, chars.empty() ? 0.0 : static_cast<double>(chars[0]), {}};
    }
    if (t.kind == Kind::Bool) return {Type::Bool, t.text == "true" ? 1.0 : 0.0, {}};
    return {t.text.find('.') == string::npos ? Type::Int : Type::Float, strtod(t.text.c_str(), nullptr), {}};
  }
};

class Interpreter {
  struct Cell {
    vector<Value> values;
    explicit Cell(const Decl& d) : values(max(1, d.length), Value{d.type, 0, {}}) {}
  };
  struct Ref {
    shared_ptr<Cell> cell;
    size_t index = 0;
    Value get() const {
      return cell && index < cell->values.size() ? cell->values[index] : Value{};
    }
    void set(Value v) const {
      if (cell && index < cell->values.size()) cell->values[index] = move(v);
    }
  };
  using Scope = map<string, Ref>;
  using Frame = vector<Scope>;
  Scope global;
  vector<Frame> frames{Frame{Scope{}}};
  map<string, Decl> declared;
  map<string, shared_ptr<Function>> functions;
  bool executing, done = false;
  size_t fuel = 0;
  ostringstream output;
  struct Return { Value value; };
  struct Limit {};
  struct Stop {};

  void tick() {
    if (!fuel--) throw Limit{};
  }
  Ref find(const string& name) {
    for (auto it = frames.back().rbegin(); it != frames.back().rend(); ++it) {
      if (it->count(name)) return it->at(name);
    }
    auto it = global.find(name);
    return it == global.end() ? Ref{} : it->second;
  }
  Ref reference(const E& e) {
    if (e->tag == Expr::Group) return reference(e->args[0]);
    Ref r = find(e->token.text);
    if (e->tag == Expr::Index) r.index += static_cast<size_t>(eval(e->args[0]).integer());
    return r;
  }
  static Value flag(bool b) { return {Type::Bool, b ? 1.0 : 0.0, {}}; }
  static Value integer(int32_t x) { return {Type::Int, static_cast<double>(x), {}}; }
  static Value binary(const string& op, Value a, Value b) {
    if (op == "+" && (a.type == Type::String || b.type == Type::String ||
                      (a.type == Type::Char && b.type == Type::Char)))
      return {Type::String, 0, a.text() + b.text()};
    const double x = a.number(), y = b.number();
    const int32_t i = a.integer(), j = b.integer();
    if (op == "<<") return integer(static_cast<int32_t>(static_cast<uint32_t>(i) << (j & 31)));
    if (op == ">>") return integer(i >> (j & 31));
    if (op == "&") return integer(i & j);
    if (op == "|") return integer(i | j);
    if (op == "^") return integer(i ^ j);
    if (op == "%") return integer(j == 0 ? 0 : static_cast<int32_t>(static_cast<int64_t>(i) % j));
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
      bool asText = a.type == Type::String || b.type == Type::String;
      int compare = asText ? a.text().compare(b.text()) : (x < y ? -1 : x > y ? 1 : 0);
      return flag(op == "==" ? compare == 0 : op == "!=" ? compare != 0 :
                  op == "<" ? compare < 0 : op == ">" ? compare > 0 :
                  op == "<=" ? compare <= 0 : compare >= 0);
    }
    double n = op == "+" ? x + y : op == "-" ? x - y :
        op == "*" ? x * y : y != 0 ? x / y : 0;
    if (a.type == Type::Float || b.type == Type::Float) return {Type::Float, n, {}};
    return Value{Type::Int, n, {}}.convert(Type::Int);
  }
  void formatFunction(const Function& fn) {
    int indent = 0;
    int parens = 0;
    bool start = true;
    string prev;
    for (size_t i = 0; i < fn.source.size(); ++i) {
      const Token& t = fn.source[i];
      string s = t.text;
      if (s == "}") indent = max(0, indent - 1);
      if (start) {
        output << string(2 * indent, ' ');
        start = false;
      } else if (s != "," && s != "[" &&
                 !(s == "(" && (fn.source[i - 1].kind == Kind::Id ||
                                fn.source[i - 1].text == "++" || fn.source[i - 1].text == "--")) &&
                 !(s == ")" && prev == "(") && s != "++" && s != "--") {
        output << ' ';
      }
      output << s;
      if (s == "(") ++parens;
      if (s == ")") --parens;
      if (s == "{") ++indent;
      if (s == "{" || s == "}" || (s == ";" && parens == 0)) {
        output << '\n';
        start = true;
      }
      prev = move(s);
    }
    if (!start) output << '\n';
  }
  Value call(const E& e) {
    const string& name = e->token.text;
    if (name == "Done") { done = true; throw Stop{}; }
    if (name == "ListAllVariables") {
      for (const auto& item : declared) output << item.first << '\n';
      return {};
    }
    if (name == "ListAllFunctions") {
      for (const auto& item : functions) output << item.first << "()\n";
      return {};
    }
    if (name == "ListVariable" || name == "ListFunction") {
      if (e->args.empty()) return {};
      string key = eval(e->args[0]).text();
      if (name == "ListVariable") {
        if (declared.count(key)) {
          const Decl& d = declared.at(key);
          output << typeText(d.type) << ' ' << d.name;
          if (d.length >= 0) output << "[ " << d.extent << " ]";
          output << " ;\n";
        }
      } else if (functions.count(key)) formatFunction(*functions.at(key));
      return {};
    }
    auto it = functions.find(name);
    if (it == functions.end() || frames.size() >= 512) return {};
    const auto& fn = *it->second;
    Frame frame{Scope{}};
    for (size_t i = 0; i < fn.params.size(); ++i) {
      const Decl& d = fn.params[i];
      Ref dest{make_shared<Cell>(d), 0};
      if (i < e->args.size()) {
        const E& arg = e->args[i];
        if ((d.ref || d.length >= 0) &&
            (arg->tag == Expr::Name || arg->tag == Expr::Index || arg->tag == Expr::Group)) {
          Ref src = reference(arg);
          if (src.cell) dest = src;
        } else dest.set(eval(arg).convert(d.type));
      }
      frame.back()[d.name] = move(dest);
    }
    for (size_t i = fn.params.size(); i < e->args.size(); ++i) eval(e->args[i]);
    frames.push_back(move(frame));
    Value result;
    try { exec(fn.body); }
    catch (const Return& r) { result = r.value; }
    catch (...) { frames.pop_back(); throw; }
    frames.pop_back();
    return result.convert(fn.result);
  }
  Value eval(const E& e) {
    if (!e) return {};
    tick();
    const string& op = e->token.text;
    switch (e->tag) {
      case Expr::Literal: return Value::fromToken(e->token);
      case Expr::Group: return eval(e->args[0]);
      case Expr::Call: return call(e);
      case Expr::Name:
        if (op == "cout") return {Type::Out, 0, {}};
        if (op == "cin") return {Type::In, 0, {}};
        return reference(e).get();
      case Expr::Index: return reference(e).get();
      case Expr::Pick: return eval(e->args[eval(e->args[0]).truth() ? 1 : 2]);
      case Expr::Unary:
      case Expr::Postfix: {
        if (op == "++" || op == "--") {
          Ref r = reference(e->args[0]);
          Value old = r.get();
          Value val = binary(op.substr(0, 1), old, integer(1)).convert(old.type);
          r.set(val);
          return e->tag == Expr::Postfix ? old : val;
        }
        Value v = eval(e->args[0]);
        if (op == "!") return flag(!v.truth());
        Type t = v.type == Type::Float ? Type::Float : Type::Int;
        return Value{t, op == "-" ? -v.number() : v.number(), {}}.convert(t);
      }
      case Expr::Binary: break;
    }
    if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=") {
      Ref r = reference(e->args[0]);
      Value right = eval(e->args[1]);
      Value left = r.get();
      Value v = (op == "=" ? right : binary(op.substr(0, 1), left, right)).convert(left.type);
      r.set(v);
      return v;
    }
    Value left = eval(e->args[0]);
    if (op == "&&") return flag(left.truth() && eval(e->args[1]).truth());
    if (op == "||") return flag(left.truth() || eval(e->args[1]).truth());
    if (left.type == Type::In && op == ">>") return left;
    Value right = eval(e->args[1]);
    if (left.type == Type::Out && op == "<<") {
      output << right.text();
      if (output.tellp() > 1000000) throw Limit{};
      return left;
    }
    if (op == ",") return right;
    return binary(op, left, right);
  }
  void exec(const S& s) {
    tick();
    switch (s->tag) {
      case Stmt::Expression: eval(s->expr); break;
      case Stmt::Return: throw Return{eval(s->expr)};
      case Stmt::If:
        if (eval(s->expr).truth()) exec(s->body[0]);
        else if (s->body.size() > 1) exec(s->body[1]);
        break;
      case Stmt::While:
        while (eval(s->expr).truth()) exec(s->body[0]);
        break;
      case Stmt::Do:
        do { exec(s->body[0]); } while (eval(s->expr).truth());
        break;
      case Stmt::Declaration:
        for (const auto& d : s->declarations) frames.back().back()[d.name] = {make_shared<Cell>(d), 0};
        break;
      case Stmt::Block:
        frames.back().emplace_back();
        try { for (const auto& item : s->body) exec(item); }
        catch (...) { frames.back().pop_back(); throw; }
        frames.back().pop_back();
        break;
    }
  }
  static bool command(const E& e) {
    if (!e || e->tag != Expr::Call) return false;
    const string& name = e->token.text;
    return name == "Done" || name == "ListAllVariables" || name == "ListAllFunctions" ||
        name == "ListVariable" || name == "ListFunction";
  }
 public:
  explicit Interpreter(bool executing) : executing(executing) {}
  void run(Parser& parser) {
    cout << "Our-C running ...\n";
    int prior = 0;
    while (!parser.finished() && !done) {
      int origin = min(prior + 1, parser.currentLine());
      try {
        auto u = parser.next();
        prior = parser.lastLine();
        if (u.fn) {
          bool known = functions.count(u.fnName) != 0;
          functions[u.fnName] = u.fn;
          cout << "> " << (known ? "New definition of " : "Definition of ")
               << u.fnName << "() entered ...\n";
        } else if (!u.vars.empty()) {
          cout << "> ";
          for (const auto& d : u.vars) {
            bool known = declared.count(d.name) != 0;
            declared[d.name] = d;
            global[d.name] = {make_shared<Cell>(d), 0};
            cout << (known ? "New definition of " : "Definition of ") << d.name << " entered ...\n";
          }
        } else {
          output.str("");
          output.clear();
          fuel = 2000000;
          try {
            if (executing) exec(u.stmt);
            else if (u.stmt->tag == Stmt::Expression && command(u.stmt->expr)) call(u.stmt->expr);
          } catch (const Stop&) {
            break;
          } catch (const Return&) {
          } catch (const Limit&) {
            output.str("");
          }
          cout << "> " << output.str() << "Statement executed ...\n";
        }
      } catch (const ParseError& e) {
        if (e.token.kind == Kind::End) break;
        cout << "> Line " << e.token.line - origin + 1 << " : "
             << (e.reason == ParseError::Unexpected ? (executing ? "unexpected token" : "unexpected token :") :
                 e.reason == ParseError::Unknown ? "unrecognized token with first char :" :
                 executing ? "undefined identifier" : "undefined identifier :")
             << " '" << e.token.text << "'\n";
        parser.recover(e.token.line);
        prior = e.token.line;
      }
    }
    cout << "> Our-C exited ...\n";
  }
};

int main() {
  ios::sync_with_stdio(false);
  cin.tie(nullptr);
  string header;
  getline(cin, header);
  string source((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
  if (PROJECT == 1) {
    Calculator(source).run();
    return 0;
  }
  Parser parser(Lexer::scan(source, false));
  Interpreter(PROJECT != 2).run(parser);
}
