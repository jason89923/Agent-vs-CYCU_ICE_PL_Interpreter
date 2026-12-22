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
#include <string>
#include <utility>
#include <vector>

#ifndef PROJECT
// Project 1 uses the calculator grammar; Project 2 parses without executing.
#define PROJECT 4
#endif

using namespace std;

enum class Kind { End, Name, Keyword, Number, String, Char, Bool, Symbol, Bad };

struct Token {
  Kind kind;
  string text;
  int line;
};

struct ParseError {
  Token token;
  string reason;
};

class Lexer {
  istream& source;
  string input;
  size_t cursor = 0;
  int line = 1;
  bool calculator;
  bool ended = false;

  char at(size_t offset = 0) {
    const size_t index = cursor + offset;
    while (!ended && index >= input.size()) {
      const auto c = source.get();
      if (c == char_traits<char>::eof()) ended = true;
      else input += static_cast<char>(c);
    }
    return index < input.size() ? input[index] : '\0';
  }

  static bool digit(char c) { return c >= '0' && c <= '9'; }
  static bool letter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
  }

 public:
  Lexer(istream& stream, bool calc) : source(stream), calculator(calc) {}

  Token next() {
    while (at()) {
      if (isspace(static_cast<unsigned char>(at()))) {
        if (at() == '\n') ++line;
        ++cursor;
      } else if (at() == '/' && at(1) == '/') {
        while (at() && at() != '\n') ++cursor;
      } else {
        break;
      }
    }

    const size_t start = cursor;
    const int startLine = line;
    auto token = [&](Kind kind) {
      return Token{kind, input.substr(start, cursor - start), startLine};
    };
    char first = at();
    if (!first) return token(Kind::End);
    ++cursor;

    if (letter(first)) {
      while (letter(at()) || digit(at()) || at() == '_') ++cursor;
      Token result = token(Kind::Name);
      if (!calculator) {
        static const set<string> keywords = {
          "int", "float", "char", "bool", "string", "void", "if", "else", "while", "do", "return"
        };
        if (keywords.count(result.text)) result.kind = Kind::Keyword;
        if (result.text == "true" || result.text == "false") result.kind = Kind::Bool;
      }
      return result;
    }

    if (digit(first) || (first == '.' && digit(at()))) {
      while (digit(at())) ++cursor;
      if (first != '.' && at() == '.') {
        ++cursor;
        while (digit(at())) ++cursor;
      }
      return token(Kind::Number);
    }

    if (!calculator && (first == '"' || first == '\'')) {
      while (at() && at() != '\n' && at() != first) {
        if (at() == '\\' && at(1) && at(1) != '\n') ++cursor;
        ++cursor;
      }
      if (at() != first) return {Kind::Bad, string(1, first), startLine};
      ++cursor;
      return token(first == '"' ? Kind::String : Kind::Char);
    }

    static const set<string> calcPairs = {":=", "<>", "<=", ">="};
    static const set<string> cPairs = {
      "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ">>", "<<"
    };
    const string candidates = calculator ? ":<>" : "<>=!&|+-*/%";
    if (candidates.find(first) != string::npos &&
        (calculator ? calcPairs : cPairs).count(string{first, at()})) {
      ++cursor;
      return token(Kind::Symbol);
    }
    const string singles = calculator ? "()+-*/=<>;" : "()[]{}+-*/%^><&|=!;,?:";
    return token(singles.find(first) != string::npos ? Kind::Symbol : Kind::Bad);
  }
};

class TokenStream {
  Lexer lexer;
  vector<Token> tokens;
  size_t cursor = 0;

 public:
  TokenStream(istream& input, bool calculator) : lexer(input, calculator) {}

  Token raw(size_t offset = 0) {
    while (cursor + offset >= tokens.size()) tokens.push_back(lexer.next());
    return tokens[cursor + offset];
  }

  Token peek() {
    Token t = raw();
    if (t.kind == Kind::Bad) throw ParseError{t, "unrecognized token with first char"};
    return t;
  }

  Token take() {
    Token t = peek();
    if (t.kind != Kind::End) ++cursor;
    return t;
  }

  bool accept(const string& text) {
    if (peek().text != text) return false;
    take();
    return true;
  }

  Token require(const string& text) {
    Token t = peek();
    if (t.text != text) throw ParseError{t, "unexpected token"};
    return take();
  }

  Token require(Kind kind) {
    Token t = peek();
    if (t.kind != kind) throw ParseError{t, "unexpected token"};
    return take();
  }

  Token previous() const { return tokens[cursor - 1]; }

  size_t position() const { return cursor; }

  vector<Token> between(size_t begin, size_t end) const {
    return vector<Token>(tokens.begin() + begin, tokens.begin() + end);
  }

  void discardLine(int line) {
    while (raw().kind != Kind::End && raw().line <= line) ++cursor;
  }
};

class Calculator {
  struct Number {
    double value;
    bool floating;
  };
  struct DivisionByZero {};
  TokenStream in;
  map<string, Number> variables;

  static bool comparison(const string& op) {
    return op == "=" || op == "<>" || op == "<" || op == ">" || op == "<=" || op == ">=";
  }

  Number lookup(const Token& t) const {
    const auto i = variables.find(t.text);
    if (i == variables.end()) throw ParseError{t, "undefined identifier"};
    return i->second;
  }

  Number factor() {
    Token t = in.peek();
    if (in.accept("(")) {
      Number value = arithmetic();
      in.require(")");
      return value;
    }
    if (t.kind == Kind::Name) return lookup(in.take());
    const bool neg = in.accept("-");
    if (!neg) in.accept("+");
    t = in.require(Kind::Number);
    return {strtod(t.text.c_str(), nullptr) * (neg ? -1 : 1), t.text.find('.') != string::npos};
  }

  Number multiply(Number n) {
    while (in.peek().text == "*" || in.peek().text == "/") {
      const string op = in.take().text;
      const Number r = factor();
      n.floating = n.floating || r.floating;
      if (op == "*") n.value *= r.value;
      else {
        if (r.value == 0) throw DivisionByZero{};
        n.value /= r.value;
        if (!n.floating && trunc(n.value) != n.value) n.floating = true;
      }
    }
    return n;
  }

  Number add(Number n) {
    while (in.peek().text == "+" || in.peek().text == "-") {
      const string op = in.take().text;
      const Number r = multiply(factor());
      n.floating = n.floating || r.floating;
      n.value += op == "+" ? r.value : -r.value;
    }
    return n;
  }

  Number arithmetic() { return add(multiply(factor())); }

  void command() {
    Number n{};
    string assignment;
    Token first = in.peek();
    if (first.kind == Kind::Name) {
      in.take();
      const Token after = in.peek();
      if (in.accept(":=")) {
        assignment = first.text;
        n = arithmetic();
      } else {
        const string& op = after.text;
        if (op != ";" && op != "+" && op != "-" && op != "*" && op != "/" && !comparison(op))
          throw ParseError{after, "unexpected token"};
        n = add(multiply(lookup(first)));
      }
    } else {
      n = arithmetic();
    }

    const string op = in.peek().text;
    if (assignment.empty() && comparison(op)) {
      in.take();
      const double diff = n.value - arithmetic().value;
      in.require(";");
      const bool equal = fabs(diff) <= 0.0001;
      bool result = false;
      if (op == "=") result = equal;
      if (op == "<>") result = !equal;
      if (op == ">") result = !equal && diff > 0;
      if (op == "<") result = !equal && diff < 0;
      if (op == ">=") result = equal || diff > 0;
      if (op == "<=") result = equal || diff < 0;
      cout << (result ? "true" : "false") << '\n';
    } else {
      in.require(";");
      if (!assignment.empty()) variables[assignment] = n;
      cout << fixed << setprecision(n.floating ? 3 : 0) << n.value << '\n';
    }
  }

 public:
  explicit Calculator(istream& input) : in(input, true) {}

  void run() {
    cout << "Program starts...\n";
    while (true) {
      cout << "> " << flush;
      if (in.raw().kind == Kind::End || in.raw().text == "quit") break;
      try {
        command();
      } catch (const ParseError& e) {
        if (e.token.kind == Kind::End) break;
        string reason = e.reason;
        reason[0] = static_cast<char>(toupper(reason[0]));
        cout << reason << " : '" << e.token.text << "'\n";
        in.discardLine(e.token.line);
      } catch (const DivisionByZero&) {
        cout << "Error\n";
        in.discardLine(in.previous().line);
      }
    }
    cout << "Program exits...\n";
  }
};

struct Expr {
  enum class Tag { Literal, Variable, Index, Call, Group, Prefix, Postfix, Binary, Conditional };
  Tag tag;
  Token token;
  vector<shared_ptr<Expr>> args;
};

using Expression = shared_ptr<Expr>;

struct Declarator {
  string type;
  string name;
  string arraySize;
  bool reference = false;
};

struct Stmt {
  enum class Tag { Empty, Expression, Return, Block, Declaration, If, While, Do };
  Tag tag;
  vector<shared_ptr<Stmt>> children;
  vector<Declarator> declarations;
  Expression expression;
  vector<Token> spelling;
};

using Statement = shared_ptr<Stmt>;

struct Function {
  string type;
  string name;
  vector<Declarator> parameters;
  vector<Token> header;
  Statement body;
};

struct Command {
  vector<Declarator> declarations;
  shared_ptr<Function> function;
  Statement statement;
};

static bool variableType(const string& type) {
  return type == "int" || type == "float" || type == "bool" || type == "char" || type == "string";
}

static bool builtin(const string& name) {
  return name == "Done" || name == "ListVariable" || name == "ListFunction" ||
         name == "ListAllVariables" || name == "ListAllFunctions";
}

class CParser {
  TokenStream& in;
  const set<string>& globals;
  const map<string, shared_ptr<Function>>& functions;
  vector<set<string>> local;
  string definingFunction;

  static Expression make(Expr::Tag tag, Token token, vector<Expression> args = {}) {
    return make_shared<Expr>(Expr{tag, move(token), move(args)});
  }

  static bool constant(const Token& token) {
    return token.kind == Kind::Number || token.kind == Kind::String ||
           token.kind == Kind::Bool || token.kind == Kind::Char;
  }

  static bool assignment(const string& op) {
    return op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=";
  }

  static int precedence(const string& op) {
    if (op == "||") return 1;
    if (op == "&&") return 2;
    if (op == "|") return 3;
    if (op == "^") return 4;
    if (op == "&") return 5;
    if (op == "==" || op == "!=") return 6;
    if (op == ">" || op == "<" || op == ">=" || op == "<=") return 7;
    if (op == "<<" || op == ">>") return 8;
    if (op == "+" || op == "-") return 9;
    if (op == "*" || op == "/" || op == "%") return 10;
    return 0;
  }

  void checkName(const Token& t, bool call) const {
    if (call) {
      if (builtin(t.text) || functions.count(t.text) || t.text == definingFunction) return;
    } else {
      if (t.text == "cout" || t.text == "cin" || globals.count(t.text)) return;
      for (auto i = local.rbegin(); i != local.rend(); ++i)
        if (i->count(t.text)) return;
    }
    throw ParseError{t, "undefined identifier"};
  }

  Expression ident(Token name, bool calls, bool postfix) {
    const bool call = calls && in.raw().text == "(";
    checkName(name, call);
    if (call) {
      vector<Expression> args;
      in.require("(");
      if (in.peek().text != ")") {
        do {
          args.push_back(basic());
        } while (in.accept(","));
      }
      in.require(")");
      return make(Expr::Tag::Call, move(name), move(args));
    }

    Expression result;
    if (in.accept("[")) {
      Expression index = expression();
      in.require("]");
      result = make(Expr::Tag::Index, move(name), {index});
    } else {
      result = make(Expr::Tag::Variable, move(name));
    }
    if (postfix && (in.peek().text == "++" || in.peek().text == "--"))
      result = make(Expr::Tag::Postfix, in.take(), {result});
    return result;
  }

  Expression unary(bool signedOperand = false) {
    const Token t = in.peek();
    if (t.text == "+" || t.text == "-" || t.text == "!") {
      in.take();
      return make(Expr::Tag::Prefix, t, {unary(true)});
    }
    if (!signedOperand && (t.text == "++" || t.text == "--")) {
      in.take();
      return make(Expr::Tag::Prefix, t, {ident(in.require(Kind::Name), false, false)});
    }
    if (t.kind == Kind::Name) return ident(in.take(), true, !signedOperand);
    if (constant(t)) return make(Expr::Tag::Literal, in.take());
    if (in.accept("(")) {
      Expression inner = expression();
      in.require(")");
      return make(Expr::Tag::Group, t, {inner});
    }
    throw ParseError{t, "unexpected token"};
  }

  Expression binary(Expression left, int minPrecedence) {
    while (true) {
      const Token op = in.peek();
      const int priority = precedence(op.text);
      if (priority < minPrecedence) return left;
      in.take();
      Expression right = unary();
      right = binary(right, priority + 1);
      left = make(Expr::Tag::Binary, op, {left, right});
    }
  }

  Expression basic() {
    Expression left = unary();
    Token op = in.peek();
    if ((left->tag == Expr::Tag::Variable || left->tag == Expr::Tag::Index) &&
        assignment(op.text)) {
      in.take();
      return make(Expr::Tag::Binary, op, {left, basic()});
    }
    left = binary(left, 1);
    if (in.accept("?")) {
      op = in.previous();
      Expression yes = basic();
      in.require(":");
      left = make(Expr::Tag::Conditional, op, {left, yes, basic()});
    }
    return left;
  }

  Expression expression() {
    Expression result = basic();
    while (in.accept(",")) {
      Token comma = in.previous();
      result = make(Expr::Tag::Binary, comma, {result, basic()});
    }
    return result;
  }

  string type() {
    Token token = in.peek();
    if (!variableType(token.text)) throw ParseError{token, "unexpected token"};
    return in.take().text;
  }

  Declarator declarator(string type, string name, bool reference = false) {
    Declarator decl{move(type), move(name), "", reference};
    if (in.accept("[")) {
      const Token size = in.peek();
      if (!constant(size)) throw ParseError{size, "unexpected token"};
      decl.arraySize = in.take().text;
      in.require("]");
    }
    return decl;
  }

  vector<Declarator> variables(const string& type, const string& name) {
    vector<Declarator> result = {declarator(type, name)};
    while (in.accept(",")) result.push_back(declarator(type, in.require(Kind::Name).text));
    in.require(";");
    return result;
  }

  Statement statement() {
    const size_t start = in.position();
    const Token t = in.peek();
    auto result = make_shared<Stmt>();
    if (in.accept(";")) {
      result->tag = Stmt::Tag::Empty;
    } else if (in.accept("return")) {
      result->tag = Stmt::Tag::Return;
      if (in.peek().text != ";") result->expression = expression();
      in.require(";");
    } else if (t.text == "{") {
      return block();
    } else if (t.text == "if" || t.text == "while") {
      in.take();
      result->tag = t.text == "if" ? Stmt::Tag::If : Stmt::Tag::While;
      in.require("(");
      result->expression = expression();
      in.require(")");
      result->spelling = in.between(start, in.position());
      result->children.push_back(statement());
      if (t.text == "if" && in.raw().text == "else") {
        in.take();
        result->children.push_back(statement());
      }
      return result;
    } else if (in.accept("do")) {
      result->tag = Stmt::Tag::Do;
      result->children.push_back(statement());
      const size_t condition = in.position();
      in.require("while");
      in.require("(");
      result->expression = expression();
      in.require(")");
      in.require(";");
      result->spelling = in.between(condition, in.position());
      return result;
    } else {
      result->tag = Stmt::Tag::Expression;
      result->expression = expression();
      in.require(";");
    }
    result->spelling = in.between(start, in.position());
    return result;
  }

  Statement block() {
    in.require("{");
    auto result = make_shared<Stmt>();
    result->tag = Stmt::Tag::Block;
    local.emplace_back();
    while (in.peek().text != "}") {
      if (variableType(in.peek().text)) {
        const size_t start = in.position();
        const string varType = type();
        const string name = in.require(Kind::Name).text;
        auto declaration = make_shared<Stmt>();
        declaration->tag = Stmt::Tag::Declaration;
        declaration->declarations = variables(varType, name);
        declaration->spelling = in.between(start, in.position());
        for (const auto& decl : declaration->declarations) local.back().insert(decl.name);
        result->children.push_back(declaration);
      } else {
        result->children.push_back(statement());
      }
    }
    local.pop_back();
    in.require("}");
    return result;
  }

 public:
  CParser(TokenStream& stream, const set<string>& names,
          const map<string, shared_ptr<Function>>& funcs)
      : in(stream), globals(names), functions(funcs) {}

  Command parse() {
    Command result;
    const size_t start = in.position();
    Token t = in.peek();
    if (variableType(t.text) || t.text == "void") {
      in.take();
      const string name = in.require(Kind::Name).text;
      if (t.text == "void" || in.peek().text == "(") {
        in.require("(");
        result.function = make_shared<Function>();
        Function& function = *result.function;
        function.type = t.text;
        function.name = name;
        local.emplace_back();
        if (in.peek().text != ")" && !in.accept("void")) {
          do {
            const string paramType = type();
            const bool ref = in.accept("&");
            const string paramName = in.require(Kind::Name).text;
            function.parameters.push_back(declarator(paramType, paramName, ref));
            local.back().insert(paramName);
          } while (in.accept(","));
        }
        in.require(")");
        function.header = in.between(start, in.position());
        definingFunction = name;
        function.body = block();
      } else {
        result.declarations = variables(t.text, name);
      }
    } else {
      result.statement = statement();
    }
    return result;
  }
};

class PrettyPrinter {
  static string format(const vector<Token>& tokens) {
    string result;
    for (size_t i = 0; i < tokens.size(); ++i) {
      const Token& t = tokens[i];
      string previous = i ? tokens[i - 1].text : "";
      const bool afterName = i && tokens[i - 1].kind == Kind::Name;
      const bool tight = ((t.text == "(" || t.text == "[") && afterName) ||
                         ((t.text == "++" || t.text == "--") && (afterName || previous == "]")) ||
                         t.text == "," || (t.text == ")" && previous == "(");
      if (i && !tight) result += ' ';
      result += t.text;
    }
    return result;
  }

  static string indent(int depth) { return string(depth * 2, ' '); }

  static void block(const Statement& stmt, int depth) {
    cout << "{\n";
    for (const auto& child : stmt->children) print(child, depth + 1);
    cout << indent(depth) << "}\n";
  }

  static void controlled(const Statement& stmt, int depth) {
    if (stmt->tag == Stmt::Tag::Block) {
      cout << ' ';
      block(stmt, depth);
    } else {
      cout << '\n';
      print(stmt, depth + 1);
    }
  }

  static void print(const Statement& stmt, int depth) {
    cout << indent(depth);
    switch (stmt->tag) {
      case Stmt::Tag::Block:
        block(stmt, depth);
        break;
      case Stmt::Tag::If:
      case Stmt::Tag::While:
        cout << format(stmt->spelling);
        controlled(stmt->children[0], depth);
        if (stmt->children.size() > 1) {
          cout << indent(depth) << "else";
          controlled(stmt->children[1], depth);
        }
        break;
      case Stmt::Tag::Do:
        cout << "do";
        controlled(stmt->children[0], depth);
        cout << indent(depth) << format(stmt->spelling) << '\n';
        break;
      default:
        cout << format(stmt->spelling) << '\n';
        break;
    }
  }

 public:
  static void function(const Function& function) {
    cout << format(function.header) << ' ';
    block(function.body, 0);
  }

  static void variable(const Declarator& decl) {
    cout << decl.type << ' ' << decl.name;
    if (!decl.arraySize.empty()) cout << "[ " << decl.arraySize << " ]";
    cout << " ;\n";
  }
};

struct Value {
  enum class Type { Int, Float, Bool, Char, String, Void };
  Type type = Type::Void;
  double number = 0;
  string text;

  static Type typeOf(const string& type) {
    if (type == "int") return Type::Int;
    if (type == "float") return Type::Float;
    if (type == "bool") return Type::Bool;
    if (type == "char") return Type::Char;
    if (type == "string") return Type::String;
    return Type::Void;
  }

  static Value numeric(double n, Type type = Type::Int) {
    if (type == Type::Int) n = trunc(n);
    if (type == Type::Bool) n = n != 0;
    return {type, n, ""};
  }

  static string unquote(const string& source) {
    string out;
    for (size_t i = 1; i + 1 < source.size(); ++i) {
      if (source[i] != '\\' || i + 2 >= source.size()) {
        out += source[i];
        continue;
      }
      switch (source[++i]) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case '0': out += '\0'; break;
        case '\\': out += '\\'; break;
        case '"': out += '"'; break;
        case '\'': out += '\''; break;
        default: out += '\\'; out += source[i]; break;
      }
    }
    return out;
  }

  static Value literal(const Token& token) {
    if (token.kind == Kind::String) return {Type::String, 0, unquote(token.text)};
    if (token.kind == Kind::Char) return {Type::Char, 0, unquote(token.text)};
    if (token.kind == Kind::Bool) return numeric(token.text == "true", Type::Bool);
    return numeric(strtod(token.text.c_str(), nullptr),
                   token.text.find('.') == string::npos ? Type::Int : Type::Float);
  }

  long long integer() const { return static_cast<long long>(number); }

  bool truth() const { return number != 0 || !text.empty(); }

  string display() const {
    if (type == Type::Bool) return truth() ? "true" : "false";
    if (type == Type::String || type == Type::Char) return text;
    if (type == Type::Void) return "";
    if (type == Type::Int) return to_string(integer());
    ostringstream out;
    out << number;
    return out.str();
  }

  Value convert(Type target) const {
    if (target == Type::Void || target == type) return *this;
    if (target == Type::String || target == Type::Char) return {target, 0, display()};
    return numeric(number, target);
  }
};

class CInterpreter {
  struct Storage {
    vector<Value> elements;
  };
  struct Address {
    shared_ptr<Storage> data;
    size_t index = 0;

    explicit operator bool() const { return data && index < data->elements.size(); }
    Value get() const { return *this ? data->elements[index] : Value{}; }
    Value store(const Value& value) const {
      if (!*this) return value;
      Value& target = data->elements[index];
      return target = value.convert(target.type);
    }
  };
  struct Result {
    Value value;
    Address address;
    bool stream = false;
  };
  struct Return {
    Value value;
  };
  struct Done {};
  struct ExecutionLimit {};

  using Scope = map<string, Address>;
  TokenStream in;
  bool execute;
  set<string> names;
  map<string, Declarator> declarations;
  map<string, shared_ptr<Function>> functions;
  Scope globals;
  vector<vector<Scope>> frames;
  size_t operations = 0;

  void step() {
    if (++operations > 3000000) throw ExecutionLimit{};
  }

  static Address allocate(const Declarator& decl) {
    const long count = decl.arraySize.empty() ? 1 : strtol(decl.arraySize.c_str(), nullptr, 10);
    auto storage = make_shared<Storage>();
    storage->elements.resize(count > 0 && count <= 1000000 ? count : 1,
                             Value::numeric(0, Value::typeOf(decl.type)));
    return {storage, 0};
  }

  Address lookup(const string& name) const {
    if (!frames.empty()) {
      const auto& scopes = frames.back();
      for (auto i = scopes.rbegin(); i != scopes.rend(); ++i) {
        auto found = i->find(name);
        if (found != i->end()) return found->second;
      }
    }
    auto found = globals.find(name);
    return found == globals.end() ? Address{} : found->second;
  }

  static Value operation(const string& op, const Value& left, const Value& right) {
    using Type = Value::Type;
    const double a = left.number, b = right.number;
    const Type numericType = left.type == Type::Float || right.type == Type::Float ? Type::Float : Type::Int;
    if (op == "+" && (left.type == Type::String || right.type == Type::String))
      return {Type::String, 0, left.display() + right.display()};
    if (op == "+") return Value::numeric(a + b, numericType);
    if (op == "-") return Value::numeric(a - b, numericType);
    if (op == "*") return Value::numeric(a * b, numericType);
    if (op == "/") return Value::numeric(b ? a / b : 0, numericType);
    if (op == "%") return Value::numeric(right.integer() ? left.integer() % right.integer() : 0);
    if (op == "<<") {
      return Value::numeric(static_cast<long long>(
          static_cast<unsigned long long>(left.integer()) << (right.integer() & 63)));
    }
    if (op == ">>") return Value::numeric(left.integer() >> (right.integer() & 63));
    if (op == "|") return Value::numeric(left.integer() | right.integer());
    if (op == "&") return Value::numeric(left.integer() & right.integer());
    if (op == "^") return Value::numeric(left.integer() ^ right.integer());

    const bool textual = left.type == Type::Char || left.type == Type::String;
    const int cmp = textual ? left.text.compare(right.text) : (a < b ? -1 : a > b ? 1 : 0);
    bool result = false;
    if (op == "==") result = cmp == 0;
    if (op == "!=") result = cmp != 0;
    if (op == "<") result = cmp < 0;
    if (op == ">") result = cmp > 0;
    if (op == "<=") result = cmp <= 0;
    if (op == ">=") result = cmp >= 0;
    return Value::numeric(result, Type::Bool);
  }

  Value call(const string& name, const vector<Result>& args) {
    if (name == "Done") throw Done{};
    if (name == "ListAllVariables") {
      for (const string& variable : names) cout << variable << '\n';
      return {};
    }
    if (name == "ListAllFunctions") {
      for (const auto& i : functions) cout << i.first << "()\n";
      return {};
    }
    if (name == "ListVariable") {
      const auto i = declarations.find(args.empty() ? "" : args.front().value.display());
      if (i != declarations.end()) PrettyPrinter::variable(i->second);
      return {};
    }
    if (name == "ListFunction") {
      const auto i = functions.find(args.empty() ? "" : args.front().value.display());
      if (i != functions.end()) PrettyPrinter::function(*i->second);
      return {};
    }

    const auto found = functions.find(name);
    if (found == functions.end() || !execute) return {};
    if (frames.size() >= 512) throw ExecutionLimit{};
    const Function& function = *found->second;
    Scope parameters;
    for (size_t i = 0; i < function.parameters.size(); ++i) {
      const Declarator& decl = function.parameters[i];
      Address addr;
      if (i < args.size() && (decl.reference || !decl.arraySize.empty())) addr = args[i].address;
      if (!addr) {
        addr = allocate(decl);
        if (i < args.size()) addr.store(args[i].value);
      }
      parameters[decl.name] = addr;
    }
    frames.push_back({move(parameters)});
    Value result;
    try {
      runStatement(function.body);
    } catch (const Return& returned) {
      result = returned.value.convert(Value::typeOf(function.type));
    }
    frames.pop_back();
    return result;
  }

  Result eval(const Expression& e) {
    step();
    using Tag = Expr::Tag;
    const string& op = e->token.text;
    switch (e->tag) {
      case Tag::Literal:
        return {Value::literal(e->token), {}, false};
      case Tag::Variable: {
        const Address addr = lookup(op);
        return {addr.get(), addr, op == "cout" && !addr};
      }
      case Tag::Index: {
        Address addr = lookup(op);
        addr.index += static_cast<size_t>(eval(e->args[0]).value.integer());
        return {addr.get(), addr, false};
      }
      case Tag::Call: {
        vector<Result> args;
        for (const auto& arg : e->args) args.push_back(eval(arg));
        return {call(op, args), {}, false};
      }
      case Tag::Group: {
        Result result = eval(e->args[0]);
        result.stream = false;
        return result;
      }
      case Tag::Prefix:
      case Tag::Postfix: {
        const Result child = eval(e->args[0]);
        if (op == "++" || op == "--") {
          const Value modified = child.address.store(
            Value::numeric(child.value.number + (op == "++" ? 1 : -1), child.value.type));
          return {e->tag == Tag::Prefix ? modified : child.value, {}, false};
        }
        if (op == "!") return {Value::numeric(!child.value.truth(), Value::Type::Bool), {}, false};
        return {Value::numeric(child.value.number * (op == "-" ? -1 : 1), child.value.type), {}, false};
      }
      case Tag::Conditional:
        return eval(e->args[eval(e->args[0]).value.truth() ? 1 : 2]);
      case Tag::Binary:
        break;
    }
    const Result left = eval(e->args[0]);
    if (op == "&&" || op == "||") {
      const bool value = op == "&&" ? left.value.truth() && eval(e->args[1]).value.truth()
                                    : left.value.truth() || eval(e->args[1]).value.truth();
      return {Value::numeric(value, Value::Type::Bool), {}, false};
    }
    const Result right = eval(e->args[1]);
    if (op == "<<" && left.stream) {
      cout << right.value.display();
      return {right.value, {}, true};
    }
    if (op == ",") return right;
    if (op == "=") return {left.address.store(right.value), {}, false};
    if (op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=")
      return {left.address.store(operation(op.substr(0, 1), left.address.get(), right.value)), {}, false};
    return {operation(op, left.value, right.value), {}, false};
  }

  void runStatement(const Statement& stmt) {
    step();
    switch (stmt->tag) {
      case Stmt::Tag::Empty:
        break;
      case Stmt::Tag::Expression:
        eval(stmt->expression);
        break;
      case Stmt::Tag::Return:
        throw Return{stmt->expression ? eval(stmt->expression).value : Value{}};
      case Stmt::Tag::Block:
        frames.back().emplace_back();
        for (const auto& child : stmt->children) runStatement(child);
        frames.back().pop_back();
        break;
      case Stmt::Tag::Declaration:
        for (const auto& declaration : stmt->declarations)
          frames.back().back()[declaration.name] = allocate(declaration);
        break;
      case Stmt::Tag::If:
        if (eval(stmt->expression).value.truth()) runStatement(stmt->children[0]);
        else if (stmt->children.size() > 1) runStatement(stmt->children[1]);
        break;
      case Stmt::Tag::While:
        while (eval(stmt->expression).value.truth()) runStatement(stmt->children[0]);
        break;
      case Stmt::Tag::Do:
        do {
          runStatement(stmt->children[0]);
        } while (eval(stmt->expression).value.truth());
        break;
    }
  }

  void define(const Command& command) {
    if (command.function) {
      const string& name = command.function->name;
      if (functions.count(name)) cout << "New definition of ";
      else cout << "Definition of ";
      functions[name] = command.function;
      cout << name << "() entered ...\n";
      return;
    }
    for (const auto& decl : command.declarations) {
      if (!names.insert(decl.name).second) cout << "New definition of ";
      else cout << "Definition of ";
      declarations[decl.name] = decl;
      if (execute) globals[decl.name] = allocate(decl);
      cout << decl.name << " entered ...\n";
    }
  }

 public:
  CInterpreter(istream& input, bool executeStatements)
      : in(input, false), execute(executeStatements) {}

  void run() {
    cout << "Our-C running ...\n";
    int lastLine = 1;
    while (true) {
      cout << "> " << flush;
      if (in.raw().kind == Kind::End) break;
      const int startLine = min(lastLine + 1, in.raw().line);
      try {
        const Command command = CParser(in, names, functions).parse();
        lastLine = in.previous().line;
        if (command.statement) {
          operations = 0;
          frames = {{}};
          try {
            if (execute) runStatement(command.statement);
            else if (command.statement->tag == Stmt::Tag::Expression) {
              const Expression& e = command.statement->expression;
              if (e->tag == Expr::Tag::Call && builtin(e->token.text)) eval(e);
            }
          } catch (const Return&) {
          } catch (const ExecutionLimit&) {
          }
          cout << "Statement executed ...\n";
        } else {
          define(command);
        }
      } catch (const Done&) {
        break;
      } catch (const ParseError& e) {
        if (e.token.kind == Kind::End) break;
        cout << "Line " << (e.token.line - startLine + 1) << " : " << e.reason
             << (execute ? " '" : " : '") << e.token.text << "'\n";
        in.discardLine(e.token.line);
        lastLine = e.token.line;
      }
    }
    cout << "Our-C exited ...\n";
  }
};

int main() {
  ios::sync_with_stdio(false);
  cin.tie(nullptr);
  int testNumber;
  if (!(cin >> testNumber)) return 0;
  if (PROJECT == 1) Calculator(cin).run();
  else CInterpreter(cin, PROJECT != 2).run();
}
