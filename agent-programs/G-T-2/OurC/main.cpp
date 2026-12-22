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

// Auto-detect the calculator by default; Project 2 needs explicit parse-only mode.
#ifndef PROJECT
#define PROJECT 0
#endif

namespace {

bool letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

enum class Kind { End, Bad, Id, Number, String, Char, Symbol };

struct Token {
  Kind kind = Kind::End;
  std::string text;
  int line = 1;
};

class Lexer {
 public:
  static std::vector<Token> scan(const std::string& source, bool calculator) {
    std::vector<Token> result;
    std::size_t p = 0;
    int line = 1;
    while (p < source.size()) {
      char c = source[p];
      char next = p + 1 < source.size() ? source[p + 1] : '\0';
      if (space(c)) {
        line += c == '\n';
        ++p;
        continue;
      }
      if (c == '/' && next == '/') {
        while (p < source.size() && source[p] != '\n') ++p;
        continue;
      }
      std::size_t begin = p++;
      Kind kind = Kind::Bad;
      if (letter(c)) {
        kind = Kind::Id;
        while (p < source.size() &&
               (letter(source[p]) || digit(source[p]) || source[p] == '_')) ++p;
      } else if (digit(c) || (c == '.' && digit(next))) {
        kind = Kind::Number;
        while (p < source.size() && digit(source[p])) ++p;
        if (c != '.' && p < source.size() && source[p] == '.') {
          ++p;
          while (p < source.size() && digit(source[p])) ++p;
        }
      } else if (!calculator && (c == '"' || c == '\'')) {
        std::size_t q = p;
        while (q < source.size() && source[q] != '\n' && source[q] != c) {
          if (source[q] == '\\' && q + 1 < source.size() && source[q + 1] != '\n') ++q;
          ++q;
        }
        std::size_t charWidth = next == '\\' ? 2 : 1;
        if (q < source.size() && source[q] == c && (c == '"' || q == p + charWidth)) {
          p = q + 1;
          kind = c == '"' ? Kind::String : Kind::Char;
        }
      } else {
        static const std::string calcSymbols = "+-*/=<>();";
        static const std::string cSymbols = "+-*/%=<>();{},[]!&|^?:";
        if ((calculator ? calcSymbols : cSymbols).find(c) != std::string::npos) {
          kind = Kind::Symbol;
        }
        const std::string pair = source.substr(begin, 2);
        static const std::set<std::string> calcPairs{":=", "<=", ">=", "<>"};
        static const std::set<std::string> cPairs{
            "==", "!=", "<=", ">=", "++", "--", "+=", "-=", "*=", "/=", "%=",
            "&&", "||", "<<", ">>"};
        if ((calculator ? calcPairs : cPairs).count(pair)) {
          kind = Kind::Symbol;
          ++p;
        }
      }
      result.push_back({kind, source.substr(begin, p - begin), line});
    }
    result.push_back({Kind::End, "", line});
    return result;
  }
};

enum class Problem { Unexpected, Undefined, Zero };

struct ParseError {
  Token token;
  Problem problem;
};

class Parser {
 protected:
  std::vector<Token> tokens;
  std::size_t pos = 0;

  explicit Parser(std::vector<Token> input) : tokens(std::move(input)) {}
  const Token& peek(std::size_t offset = 0) const {
    return tokens[std::min(pos + offset, tokens.size() - 1)];
  }
  bool at(const std::string& text) const { return peek().text == text; }
  bool eof() const { return peek().kind == Kind::End; }
  Token take() {
    const Token token = peek();
    if (!eof()) ++pos;
    return token;
  }
  bool match(const std::string& text) {
    if (!at(text)) return false;
    take();
    return true;
  }
  Token require(const std::string& text) {
    if (!at(text)) fail();
    return take();
  }
  [[noreturn]] void fail() const { throw ParseError{peek(), Problem::Unexpected}; }
  void skipLine(int line) {
    while (!eof() && peek().line <= line) ++pos;
  }
  static std::string diagnosis(const ParseError& error, bool calculator, bool colon = true) {
    std::string name;
    if (error.problem == Problem::Zero) return "Error";
    if (error.problem == Problem::Undefined) name = "undefined identifier";
    else if (error.token.kind == Kind::Bad) name = "unrecognized token with first char";
    else name = "unexpected token";
    if (calculator) name[0] = static_cast<char>(std::toupper(name[0]));
    return name + (colon ? " : '" : " '") + error.token.text + "'";
  }
};

class Calculator : private Parser {
  struct Number {
    double value;
    bool real;
  };
  std::map<std::string, Number> variables;

  Number factor() {
    if (match("(")) {
      Number value = expression();
      require(")");
      return value;
    }
    int sign = 1;
    bool signedNumber = at("+") || at("-");
    if (signedNumber && take().text == "-") sign = -1;
    if (peek().kind == Kind::Number) {
      std::string text = take().text;
      return {sign * std::strtod(text.c_str(), nullptr), text.find('.') != std::string::npos};
    }
    if (!signedNumber && peek().kind == Kind::Id) {
      Token token = take();
      auto item = variables.find(token.text);
      if (item == variables.end()) throw ParseError{token, Problem::Undefined};
      return item->second;
    }
    fail();
  }

  Number term() {
    Number value = factor();
    while (at("*") || at("/")) {
      bool divide = take().text == "/";
      Number rhs = factor();
      value.real = value.real || rhs.real;
      if (divide && rhs.value == 0) throw ParseError{peek(), Problem::Zero};
      if (divide) value.value /= rhs.value;
      else value.value *= rhs.value;
    }
    return value;
  }

  Number expression() {
    Number value = term();
    while (at("+") || at("-")) {
      bool subtract = take().text == "-";
      Number rhs = term();
      value.real = value.real || rhs.real;
      value.value += subtract ? -rhs.value : rhs.value;
    }
    return value;
  }

  static bool compare(const std::string& op, double lhs, double rhs) {
    const double delta = lhs - rhs;
    const bool equal = std::abs(delta) < 0.0001;
    if (op == "=") return equal;
    if (op == "<>") return !equal;
    if (op == "<") return !equal && delta < 0;
    if (op == ">") return !equal && delta > 0;
    if (op == "<=") return equal || delta < 0;
    return equal || delta > 0;
  }

 public:
  explicit Calculator(const std::string& source) : Parser(Lexer::scan(source, true)) {}

  void run() {
    std::cout << "Program starts...\n";
    while (!eof() && !at("quit")) {
      try {
        std::string target;
        if (peek().kind == Kind::Id && peek(1).text == ":=") {
          target = take().text;
          take();
        }
        // A leading identifier followed by a second identifier is a syntax error.
        if (target.empty() && peek().kind == Kind::Id && peek(1).kind == Kind::Id) {
          take();
          fail();
        }
        Number value = expression();
        std::string op = peek().text;
        if (target.empty() &&
            (op == "=" || op == "<>" || op == "<" || op == ">" || op == "<=" || op == ">=")) {
          take();
          Number rhs = expression();
          require(";");
          std::cout << "> " << (compare(op, value.value, rhs.value) ? "true" : "false") << '\n';
        } else {
          require(";");
          if (!target.empty()) variables[target] = value;
          std::cout << "> ";
          if (value.real) std::cout << std::fixed << std::setprecision(3) << value.value;
          else std::cout << static_cast<long long>(value.value);
          std::cout << '\n';
        }
      } catch (const ParseError& error) {
        if (error.token.kind == Kind::End && error.problem != Problem::Zero) break;
        std::cout << "> " << diagnosis(error, true) << '\n';
        skipLine(error.token.line);
      }
    }
    std::cout << "> Program exits...\n";
  }
};

enum class Type { Void, Int, Float, Bool, Char, String, Input, Output, Array };

Type typeOf(const std::string& text) {
  if (text == "int") return Type::Int;
  if (text == "float") return Type::Float;
  if (text == "bool") return Type::Bool;
  if (text == "char") return Type::Char;
  if (text == "string") return Type::String;
  return Type::Void;
}

bool isType(const std::string& text) { return typeOf(text) != Type::Void; }

std::string unquote(const std::string& text) {
  std::string value;
  for (std::size_t i = 1; i + 1 < text.size(); ++i) {
    char ch = text[i];
    if (ch == '\\' && i + 2 < text.size()) {
      char escaped = text[i + 1];
      if (escaped == 'n') ch = '\n';
      else if (escaped == 't') ch = '\t';
      else if (escaped == 'r') ch = '\r';
      else if (escaped == '\\' || escaped == '"' || escaped == '\'') ch = escaped;
      else {
        value += ch;
        ch = escaped;
      }
      ++i;
    }
    value += ch;
  }
  return value;
}

class Value {
 public:
  Type type = Type::Void;
  double number = 0;
  std::string text;
  std::shared_ptr<std::vector<std::shared_ptr<Value>>> elements;

  Value() = default;
  explicit Value(Type t, double n = 0) : type(t), number(n) {}
  explicit Value(std::string s) : type(Type::String), text(std::move(s)) {}

  std::int32_t integer() const {
    if (!std::isfinite(number)) return 0;
    return static_cast<std::int32_t>(static_cast<std::int64_t>(std::fmod(number, 4294967296.0)));
  }
  bool truth() const { return type == Type::String ? !text.empty() : number != 0; }
  std::string string() const {
    if (type == Type::String) return text;
    if (type == Type::Char) return std::string(1, static_cast<char>(integer()));
    if (type == Type::Bool) return truth() ? "true" : "false";
    if (type == Type::Void || type == Type::Array) return "";
    std::ostringstream out;
    if (type == Type::Float) out << number;
    else out << integer();
    return out.str();
  }
  Value convert(Type target) const {
    if (target == Type::String) return Value(string());
    if (target == Type::Int) return Value(target, integer());
    if (target == Type::Char) return Value(target, static_cast<char>(integer()));
    if (target == Type::Bool) return Value(target, truth());
    if (target == Type::Float) return Value(target, static_cast<float>(number));
    if (target == Type::Void) return {};
    return *this;
  }
};

using Cell = std::shared_ptr<Value>;

struct Datum {
  Value value;
  Cell cell;
  Datum() = default;
  explicit Datum(Value v) : value(std::move(v)) {}
  explicit Datum(Cell c) : value(*c), cell(std::move(c)) {}
};

struct Expression {
  enum class Form { Literal, Name, Subscript, Call, Group, Prefix, Postfix, Binary, Conditional };
  Form form;
  std::string op;
  Value literal;
  std::vector<std::unique_ptr<Expression>> parts;
  Expression(Form f, std::string text) : form(f), op(std::move(text)) {}
};

using Expr = std::unique_ptr<Expression>;

struct Declaration {
  std::string type, name, extent;
  bool reference = false;
};

struct Statement {
  enum class Form { Empty, Expr, Decl, Block, If, While, Do, Return };
  Form form;
  Expr expr;
  std::vector<Declaration> declarations;
  std::vector<std::unique_ptr<Statement>> children;
  std::size_t begin = 0, end = 0;
  explicit Statement(Form f) : form(f) {}
};

using Stmt = std::unique_ptr<Statement>;

struct Function {
  std::string type;
  std::vector<Declaration> parameters;
  Stmt body;
  std::vector<Token> spelling;
  std::size_t origin = 0;
};

struct ReturnSignal { Value value; };
struct DoneSignal {};
struct RuntimeLimit {};

class Interpreter : private Parser {
  using E = Expression::Form;
  using S = Statement::Form;

  bool syntaxOnly;
  std::map<std::string, Declaration> globals;
  std::map<std::string, Function> functions;
  std::vector<std::set<std::string>> names;
  std::map<std::string, Cell> storage;
  std::vector<std::vector<std::map<std::string, Cell>>> frames;
  std::string activeFunction;
  // An unmatched if may already have looked at the first token of the next command.
  std::size_t nextAfterIf = 0;
  unsigned remaining = 0;
  int depth = 0;

  static bool builtin(const std::string& name) {
    static const std::set<std::string> builtins{
        "cin", "cout", "Done", "ListAllVariables", "ListAllFunctions", "ListVariable", "ListFunction"};
    return builtins.count(name) != 0;
  }
  static bool reserved(const std::string& name) {
    static const std::set<std::string> keywords{
        "int", "float", "char", "bool", "string", "void", "true", "false",
        "if", "else", "while", "do", "return"};
    return keywords.count(name) != 0;
  }
  Token identifier() {
    if (peek().kind != Kind::Id || reserved(peek().text)) fail();
    return take();
  }
  bool known(const std::string& name) const {
    for (auto block = names.rbegin(); block != names.rend(); ++block) {
      if (block->count(name)) return true;
    }
    return globals.count(name) || functions.count(name) || name == activeFunction || builtin(name);
  }

  static Expr node(E form, const std::string& op, Expr left = {}, Expr right = {}) {
    auto result = std::make_unique<Expression>(form, op);
    if (left) result->parts.push_back(std::move(left));
    if (right) result->parts.push_back(std::move(right));
    return result;
  }
  static Expr literal(Value value) {
    auto result = node(E::Literal, "");
    result->literal = std::move(value);
    return result;
  }

  Expr variable(const Token& token) {
    auto result = node(E::Name, token.text);
    if (match("[")) {
      result = node(E::Subscript, "[]", std::move(result), expression());
      require("]");
    }
    return result;
  }
  Token knownIdentifier() {
    Token token = identifier();
    if (!known(token.text)) throw ParseError{token, Problem::Undefined};
    return token;
  }
  Expr primary(bool allowPostfix) {
    if (match("(")) {
      Expr result = expression();
      require(")");
      return node(E::Group, "", std::move(result));
    }
    if (at("true") || at("false")) return literal(Value(Type::Bool, take().text == "true"));
    if (peek().kind == Kind::Number) {
      std::string text = take().text;
      double number = std::strtod(text.c_str(), nullptr);
      return literal(Value(text.find('.') == std::string::npos ? Type::Int : Type::Float, number));
    }
    if (peek().kind == Kind::String) return literal(Value(unquote(take().text)));
    if (peek().kind == Kind::Char) {
      std::string value = unquote(take().text);
      return literal(Value(Type::Char, value.empty() ? 0 : value[0]));
    }
    Token token = knownIdentifier();
    if (match("(")) {
      auto result = node(E::Call, token.text);
      if (!at(")")) {
        do {
          result->parts.push_back(expression(2));
        } while (match(","));
      }
      require(")");
      return result;
    }
    auto result = variable(token);
    if (allowPostfix && (at("++") || at("--")))
      result = node(E::Postfix, take().text, std::move(result));
    return result;
  }
  Expr unary(bool allowPostfix = true) {
    if (allowPostfix && (at("++") || at("--"))) {
      std::string op = take().text;
      return node(E::Prefix, op, variable(knownIdentifier()));
    }
    if (at("+") || at("-") || at("!")) {
      std::string op = take().text;
      return node(E::Prefix, op, unary(false));
    }
    return primary(allowPostfix);
  }
  static int precedence(const std::string& op) {
    if (op == ",") return 1;
    if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=")
      return 2;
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
  Expr expression(int min = 1) {
    Expr lhs = unary();
    while (true) {
      std::string op = peek().text;
      int rank = precedence(op);
      if (rank < min) break;
      take();
      if (op == "?") {
        auto conditional = node(E::Conditional, op, std::move(lhs), expression(2));
        require(":");
        conditional->parts.push_back(expression(2));
        lhs = std::move(conditional);
      } else {
        bool assign = rank == 2;
        auto lvalue = lhs->form == E::Name || lhs->form == E::Subscript;
        if (assign && !lvalue) throw ParseError{tokens[pos - 1], Problem::Unexpected};
        Expr rhs = expression(rank + !assign);
        lhs = node(E::Binary, op, std::move(lhs), std::move(rhs));
      }
    }
    return lhs;
  }

  Declaration declarator(std::string type, std::string name, bool reference = false) {
    Declaration result{std::move(type), std::move(name), {}, reference};
    if (match("[")) {
      if (peek().kind != Kind::Number && peek().kind != Kind::Char &&
          peek().kind != Kind::String && !at("true") && !at("false")) fail();
      result.extent = take().text;
      require("]");
    }
    return result;
  }
  std::vector<Declaration> declaration(const std::string& type, std::string first) {
    std::vector<Declaration> result;
    result.push_back(declarator(type, std::move(first)));
    while (match(",")) result.push_back(declarator(type, identifier().text));
    require(";");
    return result;
  }
  Stmt block() {
    std::size_t start = pos;
    require("{");
    names.emplace_back();
    auto result = std::make_unique<Statement>(S::Block);
    while (!at("}")) {
      if (isType(peek().text)) {
        std::size_t declStart = pos;
        std::string type = take().text;
        auto item = std::make_unique<Statement>(S::Decl);
        item->declarations = declaration(type, identifier().text);
        item->begin = declStart;
        item->end = pos;
        for (const auto& decl : item->declarations) names.back().insert(decl.name);
        result->children.push_back(std::move(item));
      } else {
        result->children.push_back(statement());
      }
    }
    require("}");
    names.pop_back();
    result->begin = start;
    result->end = pos;
    return result;
  }
  Expr condition() {
    require("(");
    Expr result = expression();
    require(")");
    return result;
  }
  Stmt statement() {
    const std::size_t start = pos;
    Stmt result = statementBody();
    result->begin = start;
    result->end = pos;
    return result;
  }
  Stmt statementBody() {
    if (at("{")) return block();
    if (match(";")) return std::make_unique<Statement>(S::Empty);
    if (match("if")) {
      auto result = std::make_unique<Statement>(S::If);
      result->expr = condition();
      result->children.push_back(statement());
      if (match("else")) result->children.push_back(statement());
      else nextAfterIf = pos;
      return result;
    }
    if (match("while")) {
      auto result = std::make_unique<Statement>(S::While);
      result->expr = condition();
      result->children.push_back(statement());
      return result;
    }
    if (match("do")) {
      auto result = std::make_unique<Statement>(S::Do);
      result->children.push_back(statement());
      require("while");
      result->expr = condition();
      require(";");
      return result;
    }
    if (match("return")) {
      auto result = std::make_unique<Statement>(S::Return);
      if (!at(";")) result->expr = expression();
      require(";");
      return result;
    }
    auto result = std::make_unique<Statement>(S::Expr);
    result->expr = expression();
    require(";");
    return result;
  }
  Function function(std::string type, std::size_t start, const std::string& name) {
    Function result;
    result.type = std::move(type);
    if (!match("void") && !at(")")) {
      do {
        if (!isType(peek().text)) fail();
        std::string paramType = take().text;
        bool reference = match("&");
        std::string paramName = identifier().text;
        result.parameters.push_back(declarator(paramType, paramName, reference));
      } while (match(","));
    }
    require(")");
    activeFunction = name;
    names.emplace_back();
    for (const auto& param : result.parameters) names.back().insert(param.name);
    result.body = block();
    names.pop_back();
    activeFunction.clear();
    result.spelling.assign(tokens.begin() + start, tokens.begin() + pos);
    result.origin = start;
    return result;
  }

  static Cell allocate(const Declaration& decl) {
    Type type = typeOf(decl.type);
    if (decl.extent.empty()) return std::make_shared<Value>(type);
    int length = std::clamp(std::atoi(decl.extent.c_str()), 0, 100000);
    auto value = std::make_shared<Value>(Type::Array);
    value->elements = std::make_shared<std::vector<Cell>>();
    for (int i = 0; i < length; ++i) value->elements->push_back(std::make_shared<Value>(type));
    return value;
  }
  Datum lookup(const std::string& name) {
    if (name == "cout") return Datum(Value(Type::Output));
    if (name == "cin") return Datum(Value(Type::Input));
    for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i) {
      auto found = i->find(name);
      if (found != i->end()) return Datum(found->second);
    }
    auto found = storage.find(name);
    return found == storage.end() ? Datum() : Datum(found->second);
  }
  void tick() {
    if (remaining == 0) throw RuntimeLimit{};
    --remaining;
  }
  static Value binary(const std::string& op, const Value& lhs, const Value& rhs) {
    double a = lhs.number, b = rhs.number;
    if (op == "==" || op == "!=" || op == "<" || op == "<=" || op == ">" || op == ">=") {
      int order = (a > b) - (a < b);
      if (lhs.type == Type::String || rhs.type == Type::String)
        order = lhs.string().compare(rhs.string());
      bool answer = op == "==" ? order == 0 : op == "!=" ? order != 0 : op == "<" ? order < 0 :
                    op == "<=" ? order <= 0 : op == ">" ? order > 0 : order >= 0;
      return Value(Type::Bool, answer);
    }
    if (op == "+" && (lhs.type == Type::String || rhs.type == Type::String))
      return Value(lhs.string() + rhs.string());
    if (op == "<<" || op == ">>") {
      unsigned shift = static_cast<unsigned>(rhs.integer()) & 31;
      std::int32_t value = lhs.integer();
      if (op == "<<") value = static_cast<std::int32_t>(static_cast<std::uint32_t>(value) << shift);
      else value >>= shift;
      return Value(Type::Int, value);
    }
    if (op == "&") return Value(Type::Int, lhs.integer() & rhs.integer());
    if (op == "|") return Value(Type::Int, lhs.integer() | rhs.integer());
    if (op == "^") return Value(Type::Int, lhs.integer() ^ rhs.integer());
    Type type = lhs.type == Type::Float || rhs.type == Type::Float ? Type::Float : Type::Int;
    double result = 0;
    if (op == "+") result = a + b;
    else if (op == "-") result = a - b;
    else if (op == "*") result = a * b;
    else if (op == "/") result = b == 0 ? 0 : a / b;
    else if (op == "%") result = b == 0 ? 0 : std::fmod(a, b);
    return Value(type, result).convert(type);
  }

  Datum eval(const Expression& expr) {
    tick();
    const std::string& op = expr.op;
    if (expr.form == E::Literal) return Datum(expr.literal);
    if (expr.form == E::Name) return lookup(op);
    if (expr.form == E::Group) return eval(*expr.parts[0]);
    if (expr.form == E::Subscript) {
      Datum array = eval(*expr.parts[0]);
      int index = eval(*expr.parts[1]).value.integer();
      if (!array.value.elements || index < 0 ||
          static_cast<std::size_t>(index) >= array.value.elements->size()) return {};
      return Datum((*array.value.elements)[index]);
    }
    if (expr.form == E::Conditional) {
      bool test = eval(*expr.parts[0]).value.truth();
      return eval(*expr.parts[test ? 1 : 2]);
    }
    if (expr.form == E::Call) {
      std::vector<Datum> args;
      for (const auto& part : expr.parts) args.push_back(eval(*part));
      return Datum(call(op, args));
    }
    Datum lhs = eval(*expr.parts[0]);
    if (expr.form == E::Prefix || expr.form == E::Postfix) {
      if (op == "!") return Datum(Value(Type::Bool, !lhs.value.truth()));
      if (op == "++" || op == "--") {
        if (lhs.cell) {
          *lhs.cell = binary(op == "++" ? "+" : "-", lhs.value, Value(Type::Int, 1))
                          .convert(lhs.value.type);
          if (expr.form == E::Prefix) return Datum(lhs.cell);
        }
        return Datum(lhs.value);
      }
      Value value = lhs.value;
      if (op == "-") value.number = -value.number;
      return Datum(value);
    }
    if (op == "&&" && !lhs.value.truth()) return Datum(Value(Type::Bool, false));
    if (op == "||" && lhs.value.truth()) return Datum(Value(Type::Bool, true));
    Datum rhs = eval(*expr.parts[1]);
    if (op == "&&" || op == "||") return Datum(Value(Type::Bool, rhs.value.truth()));
    if (op == ",") return rhs;
    if (op == "<<" && lhs.value.type == Type::Output) {
      std::cout << rhs.value.string();
      return lhs;
    }
    if (op == ">>" && lhs.value.type == Type::Input) return lhs;
    if (precedence(op) == 2) {
      Value value = op == "=" ? rhs.value :
          binary(op.substr(0, 1), lhs.cell ? *lhs.cell : lhs.value, rhs.value);
      if (lhs.cell) {
        *lhs.cell = value.convert(lhs.value.type);
        return Datum(lhs.cell);
      }
      return Datum(value);
    }
    return Datum(binary(op, lhs.value, rhs.value));
  }

  void execute(const Statement& stmt) {
    tick();
    switch (stmt.form) {
      case S::Empty: break;
      case S::Expr: eval(*stmt.expr); break;
      case S::Decl:
        for (const auto& decl : stmt.declarations)
          frames.back().back()[decl.name] = allocate(decl);
        break;
      case S::Block:
        frames.back().emplace_back();
        for (const auto& child : stmt.children) execute(*child);
        frames.back().pop_back();
        break;
      case S::If:
        if (eval(*stmt.expr).value.truth()) execute(*stmt.children[0]);
        else if (stmt.children.size() > 1) execute(*stmt.children[1]);
        break;
      case S::While:
        while (eval(*stmt.expr).value.truth()) execute(*stmt.children[0]);
        break;
      case S::Do:
        do { execute(*stmt.children[0]); } while (eval(*stmt.expr).value.truth());
        break;
      case S::Return:
        throw ReturnSignal{stmt.expr ? eval(*stmt.expr).value : Value()};
    }
  }

  static void printTokens(const Function& function, std::size_t start, std::size_t end) {
    const auto& sequence = function.spelling;
    for (std::size_t i = start - function.origin; i < end - function.origin; ++i) {
      const auto& token = sequence[i];
      if (i > start - function.origin) {
        const Token& previous = sequence[i - 1];
        const std::string& s = token.text;
        const bool takesIndex = s == "[";
        const bool isCall = s == "(" && previous.kind == Kind::Id && !reserved(previous.text);
        const bool emptyArgs = s == ")" && previous.text == "(";
        const bool postfix = (s == "++" || s == "--") &&
            (previous.text == "]" || (previous.kind == Kind::Id && !reserved(previous.text)));
        if (s != "," && !takesIndex && !isCall && !emptyArgs && !postfix) std::cout << ' ';
      }
      std::cout << token.text;
    }
  }
  static void printStatement(const Function& function, const Statement& stmt, int indent,
                             bool inlineStart = false) {
    if (!inlineStart) std::cout << std::string(indent, ' ');
    if (stmt.form == S::Block) {
      std::cout << "{\n";
      for (const auto& child : stmt.children) printStatement(function, *child, indent + 2);
      std::cout << std::string(indent, ' ') << "}\n";
    } else if (stmt.form == S::While || stmt.form == S::If || stmt.form == S::Do) {
      const Statement& body = *stmt.children[0];
      printTokens(function, stmt.begin, body.begin);
      if (body.form == S::Block) {
        std::cout << ' ';
        printStatement(function, body, indent, true);
      } else {
        std::cout << '\n';
        printStatement(function, body, indent + 2);
      }
      if (stmt.form == S::If && stmt.children.size() > 1) {
        const Statement& alternative = *stmt.children[1];
        std::cout << std::string(indent, ' ') << "else";
        if (alternative.form == S::Block || alternative.form == S::If) {
          std::cout << ' ';
          printStatement(function, alternative, indent, true);
        } else {
          std::cout << '\n';
          printStatement(function, alternative, indent + 2);
        }
      } else if (stmt.form == S::Do) {
        std::cout << std::string(indent, ' ');
        printTokens(function, body.end, stmt.end);
        std::cout << '\n';
      }
    } else {
      printTokens(function, stmt.begin, stmt.end);
      std::cout << '\n';
    }
  }
  static void printFunction(const Function& function) {
    printTokens(function, function.origin, function.body->begin);
    std::cout << ' ';
    printStatement(function, *function.body, 0, true);
  }
  Value call(const std::string& name, const std::vector<Datum>& args) {
    if (name == "Done") throw DoneSignal{};
    if (name == "ListAllVariables") {
      for (const auto& entry : globals) std::cout << entry.first << '\n';
      return {};
    }
    if (name == "ListAllFunctions") {
      for (const auto& entry : functions) std::cout << entry.first << "()\n";
      return {};
    }
    if (name == "ListVariable" && !args.empty()) {
      auto it = globals.find(args[0].value.string());
      if (it != globals.end()) {
        const auto& decl = it->second;
        std::cout << decl.type << ' ' << decl.name;
        if (!decl.extent.empty()) std::cout << "[ " << decl.extent << " ]";
        std::cout << " ;\n";
      }
      return {};
    }
    if (name == "ListFunction" && !args.empty()) {
      auto it = functions.find(args[0].value.string());
      if (it != functions.end()) printFunction(it->second);
      return {};
    }
    auto it = functions.find(name);
    if (it == functions.end()) return {};
    if (++depth > 256) throw RuntimeLimit{};
    const Function& func = it->second;
    frames.push_back({{}});
    for (std::size_t i = 0; i < func.parameters.size(); ++i) {
      const auto& param = func.parameters[i];
      Cell cell;
      if (i >= args.size()) cell = allocate(param);
      else if ((param.reference || !param.extent.empty()) && args[i].cell) cell = args[i].cell;
      else cell = std::make_shared<Value>(args[i].value.convert(typeOf(param.type)));
      frames.back().back()[param.name] = std::move(cell);
    }
    Value value;
    try {
      execute(*func.body);
    } catch (const ReturnSignal& ret) {
      value = ret.value;
    }
    frames.pop_back();
    --depth;
    return value.convert(typeOf(func.type));
  }
  static bool command(const Statement& stmt) {
    return stmt.form == S::Expr && stmt.expr->form == E::Call &&
           (stmt.expr->op == "Done" || stmt.expr->op == "ListAllVariables" ||
            stmt.expr->op == "ListVariable" || stmt.expr->op == "ListAllFunctions" ||
            stmt.expr->op == "ListFunction");
  }

 public:
  Interpreter(std::vector<Token> input, bool parseOnly)
      : Parser(std::move(input)), syntaxOnly(parseOnly) {}

  void run() {
    std::cout << "Our-C running ...\n";
    while (!eof()) {
      int firstLine = peek().line;
      if (pos > 0 && pos != nextAfterIf)
        firstLine = std::min(firstLine, tokens[pos - 1].line + 1);
      try {
        if (isType(peek().text) || at("void")) {
          std::size_t start = pos;
          std::string type = take().text;
          std::string name = identifier().text;
          if (match("(")) {
            Function def = function(type, start, name);
            bool existed = functions.count(name) != 0;
            functions[name] = std::move(def);
            std::cout << "> " << (existed ? "New definition" : "Definition")
                      << " of " << name << "() entered ...\n";
          } else {
            if (type == "void") fail();
            auto declarations = declaration(type, name);
            std::cout << "> ";
            for (const auto& decl : declarations) {
              bool existed = globals.count(decl.name) != 0;
              globals[decl.name] = decl;
              storage[decl.name] = allocate(decl);
              std::cout << (existed ? "New definition" : "Definition")
                        << " of " << decl.name << " entered ...\n";
            }
          }
        } else {
          Stmt stmt = statement();
          std::cout << "> ";
          frames = {{{}}};
          depth = 0;
          remaining = 10000000;
          try {
            if (!syntaxOnly || command(*stmt)) execute(*stmt);
          } catch (const ReturnSignal&) {
          } catch (const RuntimeLimit&) {
          }
          std::cout << "Statement executed ...\n";
        }
      } catch (const DoneSignal&) {
        std::cout << "Our-C exited ...\n";
        return;
      } catch (const ParseError& error) {
        if (error.token.kind == Kind::End) break;
        std::cout << "> Line " << error.token.line - firstLine + 1 << " : "
                  << diagnosis(error, false, syntaxOnly) << '\n';
        names.clear();
        activeFunction.clear();
        nextAfterIf = 0;
        skipLine(error.token.line);
      }
    }
    std::cout << "> Our-C exited ...\n";
  }
};

bool calculatorInput(const std::vector<Token>& tokens) {
  for (std::size_t i = 0; i < tokens.size(); ++i) {
    const Token& token = tokens[i];
    if (token.text == "quit") return true;
    if (isType(token.text) || token.kind == Kind::String || token.kind == Kind::Char ||
        token.text == "void" || token.text == "Done" || token.text == "cout" ||
        token.text == "cin" || token.text == "{" || token.text == "if" ||
        token.text == "while") return false;
    if (token.text == ":" && i + 1 < tokens.size() && tokens[i + 1].text == "=" &&
        tokens[i + 1].line == token.line) return true;
  }
  return true;
}

}  // namespace

int main() {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  int testNumber;
  if (!(std::cin >> testNumber)) return 0;
  const std::string program{std::istreambuf_iterator<char>(std::cin), {}};
  auto tokens = Lexer::scan(program, false);
  if (PROJECT == 1 || (PROJECT == 0 && calculatorInput(tokens))) Calculator(program).run();
  else Interpreter(std::move(tokens), PROJECT == 2).run();
}
