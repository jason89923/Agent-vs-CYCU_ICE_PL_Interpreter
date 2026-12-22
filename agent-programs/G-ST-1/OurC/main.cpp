#define PROJECT 4

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

enum class Kind { End, Bad, Id, Keyword, Number, String, Char, Bool, Symbol };

struct Token {
  Kind kind;
  std::string text;
  int line;
};

struct ParseError {
  enum Type { Lexical, Syntax, Undefined };
  Type type;
  Token token;
};

class Lexer {
  std::istream& input;
  int line = 1;
  bool calculator;

  int get() {
    int c = input.get();
    if (c == '\n') ++line;
    return c;
  }

  static bool digit(int c) { return c != EOF && std::isdigit(c); }
  static bool letter(int c) { return c != EOF && std::isalpha(c); }

public:
  Lexer(std::istream& input, bool calculator) : input(input), calculator(calculator) {}

  Token next() {
    for (;;) {
      int c = input.peek();
      if (c == EOF) return {Kind::End, "", line};
      if (std::isspace(c)) { get(); continue; }
      const int start = line;
      std::string text(1, char(get()));
      if (c == '/' && input.peek() == '/') {
        discardLine();
        continue;
      }
      if (letter(c) || (!calculator && c == '_')) {
        while (letter(input.peek()) || digit(input.peek()) || input.peek() == '_')
          text += char(get());
        if (!calculator) {
          if (text == "true" || text == "false") return {Kind::Bool, text, start};
          static const std::set<std::string> words = {
            "int", "float", "char", "bool", "string", "void", "return",
            "if", "else", "while", "do"
          };
          if (words.count(text)) return {Kind::Keyword, text, start};
        }
        return {Kind::Id, text, start};
      }
      if (digit(c) || (c == '.' && digit(input.peek()))) {
        while (digit(input.peek())) text += char(get());
        if (c != '.' && input.peek() == '.') {
          text += char(get());
          while (digit(input.peek())) text += char(get());
        }
        return {Kind::Number, text, start};
      }
      if (!calculator && (c == '\'' || c == '"')) {
        while (input.peek() != EOF && input.peek() != '\n') {
          int d = get();
          text += char(d);
          if (d == c) return {c == '"' ? Kind::String : Kind::Char, text, start};
          if (d == '\\' && input.peek() != EOF && input.peek() != '\n') text += char(get());
        }
        return {Kind::Bad, text.substr(0, 1), start};
      }
      if (input.peek() != EOF) {
        std::string both = text + char(input.peek());
        static const std::set<std::string> small = {":=", "<>", ">=", "<="};
        static const std::set<std::string> full = {
          "++", "--", "+=", "-=", "*=", "/=", "%=", ">=", "<=", "==",
          "!=", "&&", "||", "<<", ">>"
        };
        if ((calculator ? small : full).count(both)) {
          get();
          return {Kind::Symbol, both, start};
        }
      }
      const std::string symbols = calculator ? "+-*/=<>();" : "+-*/%^><&|=!;,?:()[]{}";
      return {symbols.find(char(c)) == std::string::npos ? Kind::Bad : Kind::Symbol,
              text, start};
    }
  }

  void discardLine() {
    while (input.peek() != EOF && get() != '\n') {}
  }
};

class Tokens {
  Lexer lexer;
  Token pending{Kind::End, "", 1};
  bool ready = false;

public:
  std::vector<Token> consumed;
  explicit Tokens(std::istream& in, bool calculator) : lexer(in, calculator) {}

  const Token& raw() {
    if (!ready) {
      pending = lexer.next();
      ready = true;
    }
    return pending;
  }

  const Token& peek() {
    if (raw().kind == Kind::Bad) throw ParseError{ParseError::Lexical, pending};
    return pending;
  }

  Token take() {
    Token t = peek();
    consumed.push_back(t);
    ready = false;
    return t;
  }

  bool accept(const std::string& text) {
    if (peek().text != text) return false;
    take();
    return true;
  }

  Token expect(const std::string& text) {
    if (peek().text != text) throw ParseError{ParseError::Syntax, peek()};
    return take();
  }

  Token expect(Kind kind) {
    if (peek().kind != kind) throw ParseError{ParseError::Syntax, peek()};
    return take();
  }

  void recover(int line) {
    if (ready && pending.line > line) return;
    if (!ready || pending.kind != Kind::End) lexer.discardLine();
    ready = false;
  }
};

class Session {
public:
  virtual ~Session() = default;
  virtual void run() = 0;
};

class Calculator final : public Session {
  struct Number {
    double value;
    bool decimal;
  };
  struct DivisionByZero {};
  Tokens tokens;
  std::map<std::string, Number> variables;
  bool dividedByZero = false;

  Number lookup(const Token& t) const {
    auto it = variables.find(t.text);
    if (it == variables.end()) throw ParseError{ParseError::Undefined, t};
    return it->second;
  }

  static Number operate(Number left, const std::string& op, Number right) {
    bool decimal = left.decimal || right.decimal;
    if (op == "+") return {left.value + right.value, decimal};
    if (op == "-") return {left.value - right.value, decimal};
    if (op == "*") return {left.value * right.value, decimal};
    double result = left.value / right.value;
    return {decimal ? result : std::trunc(result), decimal};
  }

  Number factor() {
    auto t = tokens.peek();
    if (t.kind == Kind::Id) {
      tokens.take();
      return lookup(t);
    }
    if (tokens.accept("(")) {
      auto n = arithmetic();
      tokens.expect(")");
      return n;
    }
    bool negative = tokens.accept("-");
    if (!negative) tokens.accept("+");
    t = tokens.expect(Kind::Number);
    return {std::strtod(t.text.c_str(), nullptr) * (negative ? -1 : 1),
            t.text.find('.') != std::string::npos};
  }

  Number termTail(Number left) {
    while (tokens.peek().text == "*" || tokens.peek().text == "/") {
      auto op = tokens.take().text;
      auto right = factor();
      if (op == "/" && right.value == 0) dividedByZero = true;
      left = operate(left, op, right);
    }
    return left;
  }

  Number arithmeticTail(Number left) {
    while (tokens.peek().text == "+" || tokens.peek().text == "-") {
      auto op = tokens.take().text;
      left = operate(left, op, termTail(factor()));
    }
    return left;
  }

  Number arithmetic() { return arithmeticTail(termTail(factor())); }

  static bool comparison(const std::string& s) {
    return s == "=" || s == "<>" || s == ">" || s == "<" || s == ">=" || s == "<=";
  }

  static bool compare(Number left, const std::string& op, Number right) {
    double diff = left.value - right.value;
    bool equal = std::fabs(diff) < 0.0001;
    if (op == "=") return equal;
    if (op == "<>") return !equal;
    if (op == ">") return !equal && diff > 0;
    if (op == "<") return !equal && diff < 0;
    if (op == ">=") return equal || diff > 0;
    return equal || diff < 0;
  }

  static void print(Number n) {
    if (n.decimal) {
      double rounded = std::round(n.value * 1000) / 1000;
      std::cout << std::fixed << std::setprecision(3) << rounded << '\n';
    } else std::cout << std::fixed << std::setprecision(0) << n.value + 0.0 << '\n';
  }

  void command() {
    dividedByZero = false;
    Number n{};
    std::string assignment;
    if (tokens.peek().kind == Kind::Id) {
      auto id = tokens.take();
      if (tokens.accept(":=")) {
        assignment = id.text;
        n = arithmetic();
      } else {
        static const std::set<std::string> follow = {
          "+", "-", "*", "/", ";", "=", "<>", ">", "<", ">=", "<="
        };
        if (!follow.count(tokens.peek().text)) throw ParseError{ParseError::Syntax, tokens.peek()};
        n = arithmeticTail(termTail(lookup(id)));
      }
    } else n = arithmetic();
    bool boolean = assignment.empty() && comparison(tokens.peek().text);
    bool result = false;
    if (boolean) {
      auto op = tokens.take().text;
      result = compare(n, op, arithmetic());
    }
    tokens.expect(";");
    if (dividedByZero) throw DivisionByZero{};
    if (!assignment.empty()) variables[assignment] = n;
    if (boolean) std::cout << (result ? "true\n" : "false\n");
    else print(n);
  }

public:
  explicit Calculator(std::istream& in) : tokens(in, true) {}

  void run() override {
    std::cout << "Program starts...\n";
    for (;;) {
      tokens.consumed.clear();
      const auto first = tokens.raw();
      if (first.kind == Kind::End) break;
      std::cout << "> ";
      if (first.text == "quit") {
        std::cout << "Program exits...\n";
        break;
      }
      try {
        command();
      } catch (const ParseError& e) {
        if (e.type == ParseError::Lexical)
          std::cout << "Unrecognized token with first char";
        else if (e.type == ParseError::Syntax) std::cout << "Unexpected token";
        else std::cout << "Undefined identifier";
        std::cout << " : '" << e.token.text << "'\n";
        tokens.recover(e.token.line);
      } catch (const DivisionByZero&) {
        std::cout << "Error\n";
        tokens.recover(tokens.consumed.back().line);
      }
    }
  }
};

enum class Type { Int, Float, Char, Bool, String, Void };

struct Value {
  Type type = Type::Void;
  double number = 0;
  std::string text;

  static Value numeric(Type t, double n) {
    Value v;
    v.type = t;
    v.number = t == Type::Int ? std::trunc(n) : t == Type::Bool ? (n != 0) : n;
    return v;
  }

  static Value string(std::string s) {
    Value v;
    v.type = Type::String;
    v.text = std::move(s);
    return v;
  }

  bool truth() const { return type == Type::String ? !text.empty() : number != 0; }
  long long integer() const { return static_cast<long long>(number); }

  std::string str() const {
    switch (type) {
      case Type::Char: return std::string(1, char(integer()));
      case Type::String: return text;
      case Type::Bool: return truth() ? "true" : "false";
      case Type::Int: return std::to_string(integer());
      case Type::Float: {
        std::ostringstream out;
        out << number;
        return out.str();
      }
      case Type::Void: return "";
    }
    return "";
  }

  Value as(Type t) const {
    if (t == type) return *this;
    if (t == Type::String) return string(str());
    return numeric(t, number);
  }
};

struct Declaration {
  Type type;
  std::string spelling;
  std::string name;
  std::string extent;
  bool reference = false;

  bool array() const { return !extent.empty(); }
  std::string display() const {
    return spelling + " " + name + (array() ? "[ " + extent + " ]" : "") + " ;";
  }
};

struct Expr {
  enum Form { Literal, Variable, Index, Call, Group, Unary, Postfix, Binary, Assign, Conditional };
  Form form;
  Token token;
  std::vector<std::unique_ptr<Expr>> args;

  Expr(Form form, Token token) : form(form), token(std::move(token)) {}
};

using Expression = std::unique_ptr<Expr>;

struct Statement {
  enum Form { Empty, Expression, Block, Decl, Return, If, While, Do };
  Form form;
  ::Expression expression;
  std::vector<std::unique_ptr<Statement>> children;
  std::vector<Declaration> declarations;
  std::size_t begin, end = 0, headEnd = 0;

  Statement(Form form, std::size_t begin) : form(form), begin(begin) {}
};

struct Function {
  Declaration declaration;
  std::vector<Declaration> parameters;
  std::unique_ptr<Statement> body;
  std::vector<Token> source;
};

struct Command {
  std::vector<Declaration> globals;
  std::unique_ptr<Function> function;
  std::unique_ptr<Statement> statement;
};

class Parser {
  Tokens& tokens;
  const std::map<std::string, Declaration>& globals;
  const std::map<std::string, std::unique_ptr<Function>>& functions;
  std::vector<std::set<std::string>> scopes;
  std::string definingFunction;

  static bool isType(const Token& t) {
    return t.text == "int" || t.text == "float" || t.text == "char"
           || t.text == "bool" || t.text == "string";
  }

  static Type typeOf(const std::string& s) {
    if (s == "int") return Type::Int;
    if (s == "float") return Type::Float;
    if (s == "char") return Type::Char;
    if (s == "bool") return Type::Bool;
    if (s == "string") return Type::String;
    return Type::Void;
  }

  bool knownVariable(const std::string& name) const {
    if (name == "cin" || name == "cout" || globals.count(name)) return true;
    for (const auto& scope : scopes) if (scope.count(name)) return true;
    return false;
  }

  bool knownFunction(const std::string& name) const {
    static const std::set<std::string> builtin = {
      "Done", "ListAllVariables", "ListAllFunctions", "ListVariable", "ListFunction"
    };
    return name == definingFunction || functions.count(name) || builtin.count(name);
  }

  static bool literal(const Token& t) {
    return t.kind == Kind::Number || t.kind == Kind::String || t.kind == Kind::Char ||
           t.kind == Kind::Bool;
  }

  bool extent(Declaration& d) {
    if (!tokens.accept("[")) return false;
    if (!literal(tokens.peek())) throw ParseError{ParseError::Syntax, tokens.peek()};
    d.extent = tokens.take().text;
    tokens.expect("]");
    return true;
  }

  std::vector<Declaration> declarators(Declaration d) {
    std::vector<Declaration> result;
    for (;;) {
      extent(d);
      result.push_back(d);
      if (!tokens.accept(",")) break;
      d.name = tokens.expect(Kind::Id).text;
      d.extent.clear();
    }
    tokens.expect(";");
    return result;
  }

  static Expression make(Expr::Form form, Token op, Expression a, Expression b = nullptr) {
    auto n = std::make_unique<Expr>(form, std::move(op));
    n->args.push_back(std::move(a));
    if (b) n->args.push_back(std::move(b));
    return n;
  }

  Expression name(const Token& id, bool callAllowed, bool postfixAllowed) {
    if (callAllowed && tokens.raw().text == "(") {
      if (!knownFunction(id.text)) throw ParseError{ParseError::Undefined, id};
      tokens.take();
      auto n = std::make_unique<Expr>(Expr::Call, id);
      if (!tokens.accept(")")) {
        do { n->args.push_back(basic()); } while (tokens.accept(","));
        tokens.expect(")");
      }
      return n;
    }
    if (!knownVariable(id.text)) throw ParseError{ParseError::Undefined, id};
    auto n = std::make_unique<Expr>(Expr::Variable, id);
    if (tokens.accept("[")) {
      n->form = Expr::Index;
      n->args.push_back(expression());
      tokens.expect("]");
    }
    if (postfixAllowed && (tokens.peek().text == "++" || tokens.peek().text == "--"))
      return make(Expr::Postfix, tokens.take(), std::move(n));
    return n;
  }

  Expression primary(bool postfixAllowed) {
    const Token t = tokens.take();
    if (t.kind == Kind::Id) return name(t, true, postfixAllowed);
    if (literal(t)) return std::make_unique<Expr>(Expr::Literal, t);
    if (t.text == "(") {
      auto n = make(Expr::Group, t, expression());
      tokens.expect(")");
      return n;
    }
    throw ParseError{ParseError::Syntax, t};
  }

  static bool sign(const std::string& s) { return s == "+" || s == "-" || s == "!"; }

  Expression signedUnary() {
    if (!sign(tokens.peek().text)) return primary(false);
    auto t = tokens.take();
    return make(Expr::Unary, t, signedUnary());
  }

  Expression unary() {
    if (sign(tokens.peek().text)) return signedUnary();
    if (tokens.peek().text == "++" || tokens.peek().text == "--") {
      auto op = tokens.take();
      return make(Expr::Unary, op, name(tokens.expect(Kind::Id), false, false));
    }
    return primary(true);
  }

  static int precedence(const std::string& op) {
    static const std::map<std::string, int> levels = {
      {"||", 1}, {"&&", 2}, {"|", 3}, {"^", 4}, {"&", 5},
      {"==", 6}, {"!=", 6}, {"<", 7}, {">", 7}, {"<=", 7}, {">=", 7},
      {"<<", 8}, {">>", 8}, {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10}
    };
    auto found = levels.find(op);
    return found == levels.end() ? 0 : found->second;
  }

  Expression operators(Expression left, int min) {
    while (precedence(tokens.peek().text) >= min) {
      auto op = tokens.take();
      auto right = unary();
      right = operators(std::move(right), precedence(op.text) + 1);
      left = make(Expr::Binary, op, std::move(left), std::move(right));
    }
    return left;
  }

  Expression basic() {
    auto n = unary();
    const auto op = tokens.peek();
    if ((n->form == Expr::Variable || n->form == Expr::Index) &&
        (op.text == "=" || op.text == "+=" || op.text == "-=" ||
         op.text == "*=" || op.text == "/=" || op.text == "%=")) {
      tokens.take();
      return make(Expr::Assign, op, std::move(n), basic());
    }
    n = operators(std::move(n), 1);
    if (tokens.peek().text == "?") {
      auto op = tokens.take();
      auto conditional = make(Expr::Conditional, op, std::move(n), basic());
      tokens.expect(":");
      conditional->args.push_back(basic());
      return conditional;
    }
    return n;
  }

  Expression expression() {
    auto n = basic();
    while (tokens.peek().text == ",") {
      auto op = tokens.take();
      auto right = basic();
      n = make(Expr::Binary, op, std::move(n), std::move(right));
    }
    return n;
  }

  Expression condition() {
    tokens.expect("(");
    auto n = expression();
    tokens.expect(")");
    return n;
  }

  std::unique_ptr<Statement> statement() {
    auto s = std::make_unique<Statement>(Statement::Empty, tokens.consumed.size());
    if (tokens.accept(";")) {
      s->form = Statement::Empty;
    } else if (tokens.accept("{")) {
      s->form = Statement::Block;
      scopes.emplace_back();
      while (!tokens.accept("}")) {
        if (isType(tokens.peek())) {
          auto d = std::make_unique<Statement>(Statement::Decl, tokens.consumed.size());
          auto spelling = tokens.take().text;
          auto id = tokens.expect(Kind::Id);
          d->declarations = declarators({typeOf(spelling), spelling, id.text, ""});
          for (const auto& decl : d->declarations) scopes.back().insert(decl.name);
          d->end = tokens.consumed.size();
          s->children.push_back(std::move(d));
        } else s->children.push_back(statement());
      }
      scopes.pop_back();
    } else if (tokens.accept("return")) {
      s->form = Statement::Return;
      if (tokens.peek().text != ";") s->expression = expression();
      tokens.expect(";");
    } else if (tokens.accept("if")) {
      s->form = Statement::If;
      s->expression = condition();
      s->headEnd = tokens.consumed.size();
      s->children.push_back(statement());
      if (tokens.raw().text == "else") {
        tokens.take();
        s->children.push_back(statement());
      }
    } else if (tokens.accept("while")) {
      s->form = Statement::While;
      s->expression = condition();
      s->headEnd = tokens.consumed.size();
      s->children.push_back(statement());
    } else if (tokens.accept("do")) {
      s->form = Statement::Do;
      s->headEnd = tokens.consumed.size();
      s->children.push_back(statement());
      tokens.expect("while");
      s->expression = condition();
      tokens.expect(";");
    } else {
      s->form = Statement::Expression;
      s->expression = expression();
      tokens.expect(";");
    }
    s->end = tokens.consumed.size();
    return s;
  }

public:
  Parser(Tokens& tokens, const std::map<std::string, Declaration>& globals,
         const std::map<std::string, std::unique_ptr<Function>>& functions)
      : tokens(tokens), globals(globals), functions(functions) {}

  Command parse() {
    Command cmd;
    auto first = tokens.peek();
    if (!isType(first) && first.text != "void") {
      cmd.statement = statement();
      return cmd;
    }
    tokens.take();
    Declaration decl{typeOf(first.text), first.text, tokens.expect(Kind::Id).text, ""};
    if (decl.type != Type::Void && tokens.peek().text != "(") {
      cmd.globals = declarators(decl);
      return cmd;
    }
    tokens.expect("(");
    auto f = std::make_unique<Function>();
    definingFunction = decl.name;
    f->declaration = decl;
    scopes.emplace_back();
    if (!tokens.accept("void") && tokens.peek().text != ")") {
      do {
        if (!isType(tokens.peek())) throw ParseError{ParseError::Syntax, tokens.peek()};
        auto spelling = tokens.take().text;
        bool reference = tokens.accept("&");
        auto id = tokens.expect(Kind::Id);
        Declaration param{typeOf(spelling), spelling, id.text, "", reference};
        extent(param);
        f->parameters.push_back(param);
        scopes.back().insert(id.text);
      } while (tokens.accept(","));
    }
    tokens.expect(")");
    if (tokens.peek().text != "{") throw ParseError{ParseError::Syntax, tokens.peek()};
    f->body = statement();
    f->source = tokens.consumed;
    cmd.function = std::move(f);
    return cmd;
  }
};

class PrettyPrinter {
  const std::vector<Token>& source;
  std::ostream& out;

  void indent(int depth) { out << std::string(depth * 2, ' '); }

  void span(std::size_t begin, std::size_t end) {
    for (auto i = begin; i < end; ++i) {
      const auto& t = source[i];
      bool space = i != begin;
      if (space) {
        const auto& prev = source[i - 1];
        if (t.text == "," || t.text == "[" ||
            (t.text == "(" && prev.kind == Kind::Id) ||
            (t.text == ")" && prev.text == "(") ||
            ((t.text == "++" || t.text == "--") &&
             (prev.kind == Kind::Id || prev.text == "]")))
          space = false;
        if ((prev.text == "++" || prev.text == "--") && t.kind == Kind::Id) space = false;
      }
      if (space) out << ' ';
      out << t.text;
    }
  }

  void body(const Statement& s, int depth) {
    if (s.form == Statement::Block) {
      out << ' ';
      print(s, depth, true);
    } else {
      out << '\n';
      print(s, depth + 1);
    }
  }

  void print(const Statement& s, int depth, bool inlineStart = false) {
    if (!inlineStart) indent(depth);
    switch (s.form) {
      case Statement::Block:
        out << "{\n";
        for (const auto& child : s.children) print(*child, depth + 1);
        indent(depth);
        out << "}\n";
        break;
      case Statement::If:
      case Statement::While:
        span(s.begin, s.headEnd);
        body(*s.children[0], depth);
        if (s.children.size() > 1) {
          indent(depth);
          out << "else";
          body(*s.children[1], depth);
        }
        break;
      case Statement::Do:
        out << "do";
        body(*s.children[0], depth);
        indent(depth);
        span(s.children[0]->end, s.end);
        out << '\n';
        break;
      default:
        span(s.begin, s.end);
        out << '\n';
    }
  }

public:
  PrettyPrinter(const Function& f, std::ostream& out) : source(f.source), out(out) {
    span(0, f.body->begin);
    out << ' ';
    print(*f.body, 0, true);
  }
};

struct RuntimeError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

class Interpreter final : public Session {
  struct Storage {
    Type type;
    std::vector<Value> values;
  };
  struct Location {
    std::shared_ptr<Storage> storage;
    std::size_t index = 0;
    Value& value() const { return storage->values.at(index); }
  };
  struct Return { Value value; };
  struct Exit {};
  using Scope = std::map<std::string, Location>;
  using Frame = std::vector<Scope>;

  class ScopeGuard {
    Frame& frame;
  public:
    explicit ScopeGuard(Frame& frame) : frame(frame) { frame.emplace_back(); }
    ~ScopeGuard() { frame.pop_back(); }
  };

  class CallGuard {
    std::vector<std::unique_ptr<Frame>>& frames;
  public:
    CallGuard(std::vector<std::unique_ptr<Frame>>& frames, Scope scope) : frames(frames) {
      auto frame = std::make_unique<Frame>();
      frame->push_back(std::move(scope));
      frames.push_back(std::move(frame));
    }
    ~CallGuard() { frames.pop_back(); }
  };

  Tokens tokens;
  std::map<std::string, Declaration> declarations;
  std::map<std::string, std::unique_ptr<Function>> functions;
  Scope globals;
  std::vector<std::unique_ptr<Frame>> frames;
  const bool syntaxOnly;
  std::size_t steps = 0;

  static Location storage(const Declaration& d) {
    auto count = d.array() ? std::strtol(d.extent.c_str(), nullptr, 10) : 1;
    auto data = std::make_shared<Storage>();
    data->type = d.type;
    data->values.resize(std::max(1L, count), Value::numeric(d.type, 0));
    return {std::move(data), 0};
  }

  static std::string unquote(const std::string& text) {
    std::string decoded;
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
      char c = text[i];
      if (c == '\\' && i + 2 < text.size()) {
        c = text[++i];
        if (c == 'n') c = '\n';
        else if (c == 't') c = '\t';
        else if (c == 'r') c = '\r';
        else if (c == '0') c = '\0';
      }
      decoded += c;
    }
    return decoded;
  }

  static Value literal(const Token& t) {
    if (t.kind == Kind::String) return Value::string(unquote(t.text));
    if (t.kind == Kind::Char) {
      auto text = unquote(t.text);
      return Value::numeric(Type::Char, text.empty() ? 0 : text[0]);
    }
    if (t.kind == Kind::Bool) return Value::numeric(Type::Bool, t.text == "true");
    const Type type = t.text.find('.') == std::string::npos ? Type::Int : Type::Float;
    return Value::numeric(type, std::strtod(t.text.c_str(), nullptr));
  }

  void tick() {
    if (++steps > 2000000) throw RuntimeError("execution limit exceeded");
  }

  Location locate(const Expr& expr) {
    if (expr.form == Expr::Group) return locate(*expr.args[0]);
    if (expr.form != Expr::Variable && expr.form != Expr::Index)
      throw RuntimeError("expected a variable");
    Location result;
    const auto& frame = *frames.back();
    for (auto it = frame.rbegin(); it != frame.rend(); ++it) {
      auto found = it->find(expr.token.text);
      if (found != it->end()) {
        result = found->second;
        break;
      }
    }
    if (!result.storage) {
      auto found = globals.find(expr.token.text);
      if (found == globals.end()) throw RuntimeError("undefined variable '" + expr.token.text + "'");
      result = found->second;
    }
    if (expr.form == Expr::Index) {
      long long index = eval(*expr.args[0]).integer();
      if (index < 0 || static_cast<std::size_t>(index) >= result.storage->values.size())
        throw RuntimeError("array index out of range");
      result.index = static_cast<std::size_t>(index);
    }
    return result;
  }

  static Value operation(const std::string& op, const Value& a, const Value& b) {
    if (op == "+" && (a.type == Type::String || b.type == Type::String))
      return Value::string(a.str() + b.str());
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
      bool string = a.type == Type::String || b.type == Type::String;
      bool equal = string ? a.str() == b.str() : a.number == b.number;
      bool less = string ? a.str() < b.str() : a.number < b.number;
      bool result;
      if (op == "==") result = equal;
      else if (op == "!=") result = !equal;
      else if (op == "<") result = less;
      else if (op == "<=") result = less || equal;
      else if (op == ">") result = !less && !equal;
      else result = !less;
      return Value::numeric(Type::Bool, result);
    }
    const auto type = a.type == Type::Float || b.type == Type::Float ? Type::Float : Type::Int;
    if (op == "+") return Value::numeric(type, a.number + b.number);
    if (op == "-") return Value::numeric(type, a.number - b.number);
    if (op == "*") return Value::numeric(type, a.number * b.number);
    if (op == "/" || op == "%") {
      if (b.number == 0) throw RuntimeError("division by zero");
      return Value::numeric(type, op == "/" ? a.number / b.number : std::fmod(a.number, b.number));
    }
    if (op == "&") return Value::numeric(Type::Int, a.integer() & b.integer());
    if (op == "|") return Value::numeric(Type::Int, a.integer() | b.integer());
    if (op == "^") return Value::numeric(Type::Int, a.integer() ^ b.integer());
    if (op == "<<" || op == ">>") {
      long long shift = b.integer();
      if (shift < 0 || shift >= 64) throw RuntimeError("invalid shift count");
      if (op == ">>") return Value::numeric(Type::Int, a.integer() >> shift);
      return Value::numeric(Type::Int, static_cast<long long>(
          static_cast<unsigned long long>(a.integer()) << shift));
    }
    throw RuntimeError("invalid operator '" + op + "'");
  }

  static bool outputChain(const Expr& n) {
    if (n.form == Expr::Variable) return n.token.text == "cout";
    return n.form == Expr::Binary && n.token.text == "<<" && outputChain(*n.args[0]);
  }

  Value call(const Expr& n, bool systemOnly) {
    const auto& name = n.token.text;
    if (name == "Done" && n.args.empty()) throw Exit{};
    if (name == "ListAllVariables") {
      for (const auto& pair : declarations) std::cout << pair.first << '\n';
      return {};
    }
    if (name == "ListAllFunctions") {
      for (const auto& pair : functions) std::cout << pair.first << "()\n";
      return {};
    }
    if (name == "ListVariable" || name == "ListFunction") {
      if (n.args.empty()) return {};
      std::string target = systemOnly && n.args[0]->form != Expr::Literal ?
          n.args[0]->token.text : eval(*n.args[0]).str();
      if (name == "ListVariable") {
        auto it = declarations.find(target);
        if (it != declarations.end()) std::cout << it->second.display() << '\n';
      } else {
        auto it = functions.find(target);
        if (it != functions.end()) PrettyPrinter(*it->second, std::cout);
      }
      return {};
    }
    if (systemOnly) return {};
    auto found = functions.find(name);
    if (found == functions.end()) return {};
    if (frames.size() >= 512) throw RuntimeError("call depth exceeded");
    const Function& f = *found->second;
    Scope params;
    for (std::size_t i = 0; i < f.parameters.size(); ++i) {
      const auto& p = f.parameters[i];
      if (i < n.args.size() && (p.reference || p.array())) {
        params[p.name] = locate(*n.args[i]);
      } else {
        auto slot = storage(p);
        if (i < n.args.size()) slot.value() = eval(*n.args[i]).as(p.type);
        params[p.name] = std::move(slot);
      }
    }
    CallGuard guard(frames, std::move(params));
    try {
      execute(*f.body);
    } catch (const Return& result) {
      return result.value.as(f.declaration.type);
    }
    return Value::numeric(f.declaration.type, 0);
  }

  Value eval(const Expr& expr) {
    const auto& op = expr.token.text;
    switch (expr.form) {
      case Expr::Literal: return literal(expr.token);
      case Expr::Variable:
      case Expr::Index: return locate(expr).value();
      case Expr::Group: return eval(*expr.args[0]);
      case Expr::Call: return call(expr, false);
      case Expr::Unary:
      case Expr::Postfix: {
        if (op == "++" || op == "--") {
          auto where = locate(*expr.args[0]);
          Value old = where.value();
          where.value() = Value::numeric(old.type, old.number + (op == "++" ? 1 : -1));
          return expr.form == Expr::Postfix ? old : where.value();
        }
        Value v = eval(*expr.args[0]);
        if (op == "!") return Value::numeric(Type::Bool, !v.truth());
        if (op == "-") return Value::numeric(v.type, -v.number);
        return v;
      }
      case Expr::Conditional:
        return eval(*expr.args[eval(*expr.args[0]).truth() ? 1 : 2]);
      case Expr::Assign: {
        auto where = locate(*expr.args[0]);
        auto b = eval(*expr.args[1]);
        if (op != "=") b = operation(op.substr(0, 1), where.value(), b);
        where.value() = b.as(where.storage->type);
        return where.value();
      }
      case Expr::Binary: {
        const auto& left = *expr.args[0];
        const auto& right = *expr.args[1];
        if (op == "<<" && outputChain(left)) {
          if (left.form != Expr::Variable) eval(left);
          auto v = eval(right);
          std::cout << v.str();
          return v;
        }
        auto a = eval(left);
        if (op == "&&") return Value::numeric(Type::Bool, a.truth() && eval(right).truth());
        if (op == "||") return Value::numeric(Type::Bool, a.truth() || eval(right).truth());
        auto b = eval(right);
        if (op == ",") return b;
        return operation(op, a, b);
      }
    }
    throw RuntimeError("invalid expression");
  }

  void execute(const Statement& s) {
    tick();
    switch (s.form) {
      case Statement::Empty: break;
      case Statement::Expression: eval(*s.expression); break;
      case Statement::Block: {
        ScopeGuard guard(*frames.back());
        for (const auto& child : s.children) execute(*child);
        break;
      }
      case Statement::Decl:
        for (const auto& d : s.declarations) frames.back()->back()[d.name] = storage(d);
        break;
      case Statement::Return: throw Return{s.expression ? eval(*s.expression) : Value{}};
      case Statement::If:
        if (eval(*s.expression).truth()) execute(*s.children[0]);
        else if (s.children.size() > 1) execute(*s.children[1]);
        break;
      case Statement::While:
        while (eval(*s.expression).truth()) execute(*s.children[0]);
        break;
      case Statement::Do:
        do { execute(*s.children[0]); } while (eval(*s.expression).truth());
        break;
    }
  }

public:
  Interpreter(std::istream& in, bool syntaxOnly) : tokens(in, false), syntaxOnly(syntaxOnly) {}

  void run() override {
    std::cout << "Our-C running ...\n";
    int nextLine = 2;
    for (;;) {
      tokens.consumed.clear();
      if (tokens.raw().kind == Kind::End) break;
      int start = std::min(nextLine, tokens.raw().line);
      std::cout << "> ";
      try {
        auto cmd = Parser(tokens, declarations, functions).parse();
        if (cmd.function) {
          auto name = cmd.function->declaration.name;
          std::cout << (functions.count(name) ? "New definition of " : "Definition of ")
                    << name << "() entered ...\n";
          functions[name] = std::move(cmd.function);
        } else if (cmd.statement) {
          CallGuard guard(frames, Scope{});
          steps = 0;
          try {
            if (!syntaxOnly) execute(*cmd.statement);
            else if (cmd.statement->expression && cmd.statement->expression->form == Expr::Call &&
                     cmd.statement->form == Statement::Expression)
              call(*cmd.statement->expression, true);
          } catch (const Return&) {
          } catch (const RuntimeError& e) {
            std::cout << "Runtime error : " << e.what() << '\n';
          }
          std::cout << "Statement executed ...\n";
        } else {
          for (const auto& d : cmd.globals) {
            std::cout << (declarations.count(d.name) ? "New definition of " : "Definition of ")
                      << d.name << " entered ...\n";
            declarations[d.name] = d;
            if (!syntaxOnly) globals[d.name] = storage(d);
          }
        }
        nextLine = tokens.consumed.back().line + 1;
      } catch (const Exit&) {
        std::cout << "Our-C exited ...\n";
        break;
      } catch (const ParseError& e) {
        if (e.token.kind == Kind::End) break;
        std::cout << "Line " << e.token.line - start + 1 << " : ";
        if (e.type == ParseError::Lexical) std::cout << "unrecognized token with first char";
        else if (e.type == ParseError::Syntax) std::cout << "unexpected token";
        else std::cout << "undefined identifier";
        std::cout << (syntaxOnly ? " : '" : " '") << e.token.text << "'\n";
        nextLine = e.token.line + 1;
        tokens.recover(e.token.line);
      }
    }
  }
};

} // namespace

int main() {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  int testNumber;
  if (!(std::cin >> testNumber)) return 0;
  std::unique_ptr<Session> session;
  if (PROJECT == 1) session = std::make_unique<Calculator>(std::cin);
  else session = std::make_unique<Interpreter>(std::cin, PROJECT == 2);
  session->run();
}
