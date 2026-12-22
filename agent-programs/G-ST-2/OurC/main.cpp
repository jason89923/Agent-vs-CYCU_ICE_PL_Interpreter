#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifndef OURC_PROJECT
#define OURC_PROJECT 0
#endif

namespace ourc {

enum class Kind { End, Bad, Id, Number, Literal, Keyword, Symbol };
struct Token {
  Kind kind;
  std::string text;
  int line;
};

class Lexer {
 public:
  static std::vector<Token> scan(const std::string& input, bool calculator) {
    std::vector<Token> tokens;
    int line = 1;
    for (std::size_t i = 0; i < input.size();) {
      char c = input[i];
      if (std::isspace(static_cast<unsigned char>(c))) {
        line += c == '\n';
        ++i;
        continue;
      }
      if (input.compare(i, 2, "//") == 0) {
        while (i < input.size() && input[i] != '\n') ++i;
        continue;
      }
      const auto start = i++;
      Kind kind = Kind::Bad;
      if (letter(c)) {
        while (i < input.size() && (letter(input[i]) || digit(input[i]) || input[i] == '_')) ++i;
        std::string word = input.substr(start, i - start);
        kind = Kind::Id;
        if (!calculator && (word == "true" || word == "false")) kind = Kind::Literal;
        if (!calculator && keywords().count(word)) kind = Kind::Keyword;
      } else if (digit(c) || (c == '.' && i < input.size() && digit(input[i]))) {
        while (i < input.size() && digit(input[i])) ++i;
        if (c != '.' && i < input.size() && input[i] == '.') {
          ++i;
          while (i < input.size() && digit(input[i])) ++i;
        }
        kind = Kind::Number;
      } else if (!calculator && (c == '"' || c == '\'')) {
        while (i < input.size() && input[i] != '\n') {
          if (input[i] == c) {
            ++i;
            kind = Kind::Literal;
            break;
          }
          if (input[i] == '\\' && i + 1 < input.size() && input[i + 1] != '\n') ++i;
          ++i;
        }
      } else {
        auto pair = input.substr(start, 2);
        static const std::set<std::string> calcPairs = {":=", "<>", "<=", ">="};
        static const std::set<std::string> cPairs = {
            "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ">>", "<<"};
        if ((calculator ? calcPairs : cPairs).count(pair)) {
          ++i;
          kind = Kind::Symbol;
        } else if (std::string(calculator ? "+-*/=<>();" : "()+-*/%=<>;[]{}^&|!,?:").find(c) !=
                   std::string::npos) {
          kind = Kind::Symbol;
        }
      }
      tokens.push_back({kind, input.substr(start, i - start), line});
    }
    tokens.push_back({Kind::End, "", line});
    return tokens;
  }

 private:
  static bool digit(char c) { return c >= '0' && c <= '9'; }
  static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
  static const std::set<std::string>& keywords() {
    static const std::set<std::string> words = {
        "int", "float", "char", "string", "bool", "void", "if", "else", "while", "do", "return"};
    return words;
  }
};

enum class Issue { Lexical, Syntax, Undefined, Runtime };
struct Error {
  Issue issue;
  Token token;

  std::string message(bool calculator, int base, bool syntaxOnly = false) const {
    std::string description, text = token.text;
    switch (issue) {
      case Issue::Lexical:
        description = "unrecognized token with first char";
        text.resize(1);
        break;
      case Issue::Syntax: description = "unexpected token"; break;
      case Issue::Undefined: description = "undefined identifier"; break;
      case Issue::Runtime: return "Error";
    }
    if (calculator) {
      description[0] = static_cast<char>(std::toupper(description[0]));
      return description + " : '" + text + "'";
    }
    return "Line " + std::to_string(std::max(1, token.line - base + 1)) + " : " + description +
           (syntaxOnly ? " : '" : " '") + text + "'";
  }
};

class TokenStream {
 public:
  explicit TokenStream(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}
  const Token& raw(std::size_t offset = 0) const {
    return tokens_[std::min(pos_ + offset, tokens_.size() - 1)];
  }
  const Token& peek() const {
    if (raw().kind == Kind::Bad) throw Error{Issue::Lexical, raw()};
    return raw();
  }
  Token take() {
    Token token = peek();
    if (token.kind != Kind::End) ++pos_;
    return token;
  }
  bool at(const std::string& text) const { return peek().text == text; }
  bool match(const std::string& text) {
    if (!at(text)) return false;
    take();
    return true;
  }
  Token expect(const std::string& text) {
    if (!at(text)) fail();
    return take();
  }
  Token require(Kind kind) {
    if (peek().kind != kind) fail();
    return take();
  }
  [[noreturn]] void fail() const { throw Error{Issue::Syntax, peek()}; }
  void discardLine(int line) {
    while (raw().kind != Kind::End && raw().line <= line) ++pos_;
  }
  int lastLine() const { return pos_ ? tokens_[pos_ - 1].line : 0; }
  std::size_t position() const { return pos_; }
  const Token& tokenAt(std::size_t index) const { return tokens_[index]; }

 private:
  std::vector<Token> tokens_;
  std::size_t pos_ = 0;
};

class Calculator {
  struct Number {
    double value;
    bool real;
  };
 public:
  explicit Calculator(TokenStream stream) : in_(std::move(stream)) {}
  void run(std::ostream& out) {
    out << "Program starts...\n";
    while (in_.raw().kind != Kind::End) {
      out << "> ";
      try {
        if (in_.at("quit")) break;
        std::string variable;
        if (in_.raw().kind == Kind::Id && in_.raw(1).text == ":=") {
          variable = in_.take().text;
          in_.take();
        } else if (in_.raw().kind == Kind::Id) {
          Token id = in_.raw();
          const Token& next = in_.raw(1);
          if (next.kind == Kind::Bad) throw Error{Issue::Lexical, next};
          if (next.text != ";" && next.text != "+" && next.text != "-" && next.text != "*" &&
              next.text != "/" && !comparison(next.text)) throw Error{Issue::Syntax, next};
          if (!values_.count(id.text)) throw Error{Issue::Undefined, id};
        }
        Number value = arithmetic();
        if (variable.empty() && comparison(in_.peek().text)) {
          std::string op = in_.take().text;
          double diff = value.value - arithmetic().value;
          in_.expect(";");
          const bool equal = std::fabs(diff) < 0.0001;
          const bool result = op == "=" ? equal : op == "<>" ? !equal :
                              op == ">" ? diff > 0 && !equal : op == "<" ? diff < 0 && !equal :
                              op == ">=" ? diff > 0 || equal : diff < 0 || equal;
          out << (result ? "true" : "false") << '\n';
        } else {
          in_.expect(";");
          if (!variable.empty()) values_[variable] = value;
          if (value.real) {
            double rounded = std::round(value.value * 1000) / 1000;
            out << std::fixed << std::setprecision(3) << rounded << std::defaultfloat << '\n';
          } else {
            out << std::fixed << std::setprecision(0) << (value.value == 0 ? 0 : value.value)
                << std::defaultfloat << '\n';
          }
        }
      } catch (const Error& e) {
        out << e.message(true, 1) << '\n';
        in_.discardLine(e.token.line);
      }
    }
    out << "Program exits...\n";
  }

 private:
  static bool comparison(const std::string& op) {
    return op == "=" || op == "<>" || op == "<" || op == ">" || op == "<=" || op == ">=";
  }
  Number factor() {
    if (in_.match("(")) {
      auto result = arithmetic();
      in_.expect(")");
      return result;
    }
    if (in_.peek().kind == Kind::Id) {
      Token id = in_.take();
      auto it = values_.find(id.text);
      if (it == values_.end()) throw Error{Issue::Undefined, id};
      return it->second;
    }
    double sign = 1;
    if (in_.match("-")) sign = -1;
    else in_.match("+");
    auto n = in_.require(Kind::Number);
    return {sign * std::stod(n.text), n.text.find('.') != std::string::npos};
  }
  Number term() {
    Number a = factor();
    while (in_.at("*") || in_.at("/")) {
      Token op = in_.take();
      Number b = factor();
      if (op.text == "/" && b.value == 0)
        throw Error{Issue::Runtime, {Kind::Number, "", in_.lastLine()}};
      a.value = op.text == "*" ? a.value * b.value : a.value / b.value;
      a.real = a.real || b.real || (op.text == "/" && std::trunc(a.value) != a.value);
    }
    return a;
  }
  Number arithmetic() {
    Number a = term();
    while (in_.at("+") || in_.at("-")) {
      std::string op = in_.take().text;
      Number b = term();
      a = {op == "+" ? a.value + b.value : a.value - b.value, a.real || b.real};
    }
    return a;
  }

  TokenStream in_;
  std::map<std::string, Number> values_;
};

enum class Type { Void, Int, Float, Bool, Char, String };
Type typeOf(const std::string& name) {
  if (name == "int") return Type::Int;
  if (name == "float") return Type::Float;
  if (name == "bool") return Type::Bool;
  if (name == "char") return Type::Char;
  if (name == "string") return Type::String;
  return Type::Void;
}

struct Value {
  Type type = Type::Void;
  double number = 0;
  std::string text;
  long long integer() const { return static_cast<long long>(number); }
  bool truth() const { return type == Type::String ? !text.empty() : number != 0; }
  std::string str() const {
    if (type == Type::String) return text;
    if (type == Type::Char) return std::string(1, static_cast<char>(integer()));
    if (type == Type::Bool) return truth() ? "true" : "false";
    if (type == Type::Float) {
      std::ostringstream stream;
      stream << number;
      return stream.str();
    }
    return type == Type::Int ? std::to_string(integer()) : "";
  }
  Value convert(Type target) const {
    if (target == Type::String) return {target, 0, str()};
    if (target == Type::Bool) return {target, truth() ? 1.0 : 0.0, ""};
    if (target == Type::Int || target == Type::Char) return {target, std::trunc(number), ""};
    return {target, number, ""};
  }
  static Value boolean(bool value) { return {Type::Bool, value ? 1.0 : 0.0, ""}; }
  static Value literal(const Token& token) {
    const auto& text = token.text;
    if (token.kind == Kind::Number) {
      return {text.find('.') == std::string::npos ? Type::Int : Type::Float, std::stod(text), ""};
    }
    if (text == "true" || text == "false") return boolean(text == "true");
    std::string result;
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
      char c = text[i];
      if (c == '\\' && i + 2 < text.size()) {
        char next = text[++i];
        switch (next) {
          case 'n': c = '\n'; break;
          case 't': c = '\t'; break;
          case 'r': c = '\r'; break;
          case '0': c = '\0'; break;
          case '\\': case '"': case '\'': c = next; break;
          default: result += '\\'; c = next; break;
        }
      }
      result += c;
    }
    if (text.front() == '\'') return {Type::Char, result.empty() ? 0.0 : double(result[0]), ""};
    return {Type::String, 0, result};
  }
};

struct Declaration {
  std::string type, name, size;
  int count = 0;
  bool reference = false;
  std::string str() const {
    return type + " " + name + (size.empty() ? " ;" : "[ " + size + " ] ;");
  }
};

struct Expression {
  enum class Form { Constant, Name, Index, Call, Group, Unary, Prefix, Postfix, Binary, Assign, Choice };
  Form form;
  Token token;
  std::vector<std::unique_ptr<Expression>> args;
  Expression(Form form, Token token) : form(form), token(std::move(token)) {}
};
using Expr = std::unique_ptr<Expression>;

struct Statement {
  enum class Form { Null, Expr, Block, Declaration, If, While, Do, Return };
  Form form;
  Expr expr;
  std::vector<std::unique_ptr<Statement>> children;
  std::vector<Declaration> declarations;
  std::size_t begin = 0, body = 0, alternate = 0, end = 0;
  explicit Statement(Form form) : form(form) {}
};
using Stmt = std::unique_ptr<Statement>;

struct Function {
  std::string type, name;
  std::vector<Declaration> parameters;
  Stmt body;
  std::size_t begin;
};

class Parser {
 public:
  Parser(TokenStream& stream, const std::map<std::string, Declaration>& variables,
         const std::map<std::string, Function>& functions)
      : in_(stream), variables_(variables), functions_(functions) {}

  static bool isType(const Token& token) {
    return token.kind == Kind::Keyword && (token.text == "void" || typeOf(token.text) != Type::Void);
  }

  std::vector<Declaration> variables(const std::string& type, Token name) {
    std::vector<Declaration> declarations;
    do {
      declarations.push_back(declarator(type, name, false));
      if (!in_.match(",")) break;
      name = in_.require(Kind::Id);
    } while (true);
    in_.expect(";");
    return declarations;
  }

  Function function(std::string type, std::string name, std::size_t begin) {
    Function result{std::move(type), std::move(name), {}, nullptr, begin};
    currentFunction_ = result.name;
    scopes_.emplace_back();
    in_.expect("(");
    if (in_.peek().text == "void") in_.take();
    else if (!in_.at(")")) {
      do {
        auto parameterType = nonVoidType();
        bool reference = in_.match("&");
        auto id = in_.require(Kind::Id);
        result.parameters.push_back(declarator(parameterType, id, reference));
        scopes_.back().insert(id.text);
      } while (in_.match(","));
    }
    in_.expect(")");
    result.body = block();
    scopes_.pop_back();
    return result;
  }

  Stmt statement() {
    const auto begin = in_.position();
    Stmt result;
    if (in_.match(";")) {
      result = std::make_unique<Statement>(Statement::Form::Null);
    } else if (in_.at("{")) {
      return block();
    } else if (in_.match("return")) {
      result = std::make_unique<Statement>(Statement::Form::Return);
      if (!in_.at(";")) result->expr = expression();
      in_.expect(";");
    } else if (in_.at("if") || in_.at("while")) {
      const bool conditional = in_.take().text == "if";
      result = std::make_unique<Statement>(conditional ? Statement::Form::If : Statement::Form::While);
      in_.expect("(");
      result->expr = expression();
      in_.expect(")");
      result->body = in_.position();
      result->children.push_back(statement());
      if (conditional && in_.raw().text == "else") {
        result->alternate = in_.position();
        in_.take();
        result->children.push_back(statement());
      }
    } else if (in_.match("do")) {
      result = std::make_unique<Statement>(Statement::Form::Do);
      result->body = in_.position();
      result->children.push_back(statement());
      result->alternate = in_.position();
      in_.expect("while");
      in_.expect("(");
      result->expr = expression();
      in_.expect(")");
      in_.expect(";");
    } else {
      result = std::make_unique<Statement>(Statement::Form::Expr);
      result->expr = expression();
      in_.expect(";");
    }
    result->begin = begin;
    result->end = in_.position();
    return result;
  }

 private:
  static bool constant(const Token& t) { return t.kind == Kind::Number || t.kind == Kind::Literal; }
  std::string nonVoidType() {
    if (!isType(in_.peek()) || in_.at("void")) in_.fail();
    return in_.take().text;
  }
  Declaration declarator(const std::string& type, const Token& id, bool reference) {
    Declaration result{type, id.text, "", 0, reference};
    if (in_.match("[")) {
      if (!constant(in_.peek())) in_.fail();
      Token size = in_.take();
      result.size = size.text;
      const double count = Value::literal(size).number;
      result.count = static_cast<int>(std::max(1.0, std::min(count, 1000000.0)));
      in_.expect("]");
    }
    return result;
  }
  Stmt block() {
    auto result = std::make_unique<Statement>(Statement::Form::Block);
    result->begin = in_.position();
    in_.expect("{");
    scopes_.emplace_back();
    while (!in_.match("}")) {
      if (isType(in_.peek()) && !in_.at("void")) {
        auto local = std::make_unique<Statement>(Statement::Form::Declaration);
        local->begin = in_.position();
        auto type = nonVoidType();
        local->declarations = variables(type, in_.require(Kind::Id));
        for (const auto& decl : local->declarations) scopes_.back().insert(decl.name);
        local->end = in_.position();
        result->children.push_back(std::move(local));
      } else {
        result->children.push_back(statement());
      }
    }
    scopes_.pop_back();
    result->end = in_.position();
    return result;
  }
  void checkName(const Token& id, bool call) const {
    static const std::set<std::string> builtins = {
        "Done", "ListVariable", "ListFunction", "ListAllVariables", "ListAllFunctions"};
    if (call) {
      if (functions_.count(id.text) || builtins.count(id.text) || id.text == currentFunction_) return;
    } else {
      for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it)
        if (it->count(id.text)) return;
      if (variables_.count(id.text) || id.text == "cin" || id.text == "cout") return;
    }
    throw Error{Issue::Undefined, id};
  }
  static Expr unary(Expression::Form form, Token token, Expr arg) {
    auto result = std::make_unique<Expression>(form, std::move(token));
    result->args.push_back(std::move(arg));
    return result;
  }
  static Expr binary(Expression::Form form, Token token, Expr first, Expr second) {
    auto result = unary(form, std::move(token), std::move(first));
    result->args.push_back(std::move(second));
    return result;
  }
  static int priority(const std::string& op) {
    static const std::map<std::string, int> operators = {
        {"||", 1}, {"&&", 2}, {"|", 3}, {"^", 4}, {"&", 5}, {"==", 6}, {"!=", 6},
        {"<", 7}, {">", 7}, {"<=", 7}, {">=", 7}, {"<<", 8}, {">>", 8},
        {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10}};
    auto it = operators.find(op);
    return it == operators.end() ? 0 : it->second;
  }
  Expr identifier(Token id, bool allowCall, bool allowPostfix) {
    const bool call = allowCall && in_.raw().text == "(";
    checkName(id, call);
    if (call) {
      auto result = std::make_unique<Expression>(Expression::Form::Call, std::move(id));
      in_.take();
      if (!in_.at(")")) {
        do {
          result->args.push_back(basic());
        } while (in_.match(","));
      }
      in_.expect(")");
      return result;
    }
    Expr result = std::make_unique<Expression>(Expression::Form::Name, id);
    if (in_.match("[")) {
      result = unary(Expression::Form::Index, std::move(id), expression());
      in_.expect("]");
    }
    if (allowPostfix && (in_.at("++") || in_.at("--"))) {
      Token op = in_.take();
      result = unary(Expression::Form::Postfix, std::move(op), std::move(result));
    }
    return result;
  }
  Expr primary(bool plain) {
    Token token = in_.peek();
    if (token.kind == Kind::Id) {
      in_.take();
      return identifier(std::move(token), true, plain);
    }
    if (constant(token)) {
      in_.take();
      return std::make_unique<Expression>(Expression::Form::Constant, token);
    }
    if (in_.match("(")) {
      auto result = unary(Expression::Form::Group, token, expression());
      in_.expect(")");
      return result;
    }
    in_.fail();
  }
  Expr signedPrimary() {
    if (in_.at("+") || in_.at("-") || in_.at("!")) {
      Token sign = in_.take();
      return unary(Expression::Form::Unary, std::move(sign), signedPrimary());
    }
    return primary(false);
  }
  Expr leaf() {
    if (in_.at("++") || in_.at("--")) {
      Token op = in_.take();
      return unary(Expression::Form::Prefix, std::move(op), identifier(in_.require(Kind::Id), false, false));
    }
    if (in_.at("+") || in_.at("-") || in_.at("!")) return signedPrimary();
    return primary(true);
  }
  Expr infix(Expr left, int minPriority) {
    while (priority(in_.peek().text) >= minPriority) {
      Token op = in_.take();
      auto right = infix(leaf(), priority(op.text) + 1);
      left = binary(Expression::Form::Binary, std::move(op), std::move(left), std::move(right));
    }
    return left;
  }
  Expr basic() {
    Expr left = leaf();
    const auto& next = in_.peek().text;
    if ((left->form == Expression::Form::Name || left->form == Expression::Form::Index) &&
        (next == "=" || next == "+=" || next == "-=" || next == "*=" || next == "/=" || next == "%=")) {
      Token op = in_.take();
      return binary(Expression::Form::Assign, std::move(op), std::move(left), basic());
    }
    left = infix(std::move(left), 1);
    if (in_.at("?")) {
      Token op = in_.take();
      auto yes = basic();
      in_.expect(":");
      auto no = basic();
      auto result = binary(Expression::Form::Choice, std::move(op), std::move(left), std::move(yes));
      result->args.push_back(std::move(no));
      return result;
    }
    return left;
  }
  Expr expression() {
    Expr left = basic();
    while (in_.at(",")) {
      Token op = in_.take();
      left = binary(Expression::Form::Binary, std::move(op), std::move(left), basic());
    }
    return left;
  }

  TokenStream& in_;
  const std::map<std::string, Declaration>& variables_;
  const std::map<std::string, Function>& functions_;
  std::vector<std::set<std::string>> scopes_;
  std::string currentFunction_;
};

class PrettyPrinter {
 public:
  PrettyPrinter(const TokenStream& stream, std::ostream& out) : in_(stream), out_(out) {}
  void print(const Function& function) { statement(*function.body, 0, function.begin); }

 private:
  void line(std::size_t begin, std::size_t end, int depth, bool addBrace = false) {
    out_ << std::string(depth * 2, ' ');
    for (std::size_t i = begin; i < end; ++i) {
      const auto& token = in_.tokenAt(i);
      if (i != begin) {
        const auto& previous = in_.tokenAt(i - 1);
        bool adjacent = token.text == "," || (previous.kind == Kind::Id &&
            (token.text == "[" || token.text == "(" || token.text == "++" || token.text == "--")) ||
            (previous.text == "]" && (token.text == "++" || token.text == "--"));
        if (!adjacent) out_ << ' ';
      }
      out_ << token.text;
    }
    if (addBrace) {
      if (begin != end) out_ << ' ';
      out_ << '{';
    }
    out_ << '\n';
  }
  void body(const Statement& stmt, std::size_t header, int depth) {
    if (stmt.form == Statement::Form::Block) statement(stmt, depth, header);
    else {
      line(header, stmt.begin, depth);
      statement(stmt, depth + 1, stmt.begin);
    }
  }
  void statement(const Statement& stmt, int depth, std::size_t begin) {
    using F = Statement::Form;
    if (stmt.form == F::Block) {
      line(begin, stmt.begin, depth, true);
      for (const auto& child : stmt.children) statement(*child, depth + 1, child->begin);
      line(stmt.end - 1, stmt.end, depth);
    } else if (stmt.form == F::If || stmt.form == F::While || stmt.form == F::Do) {
      body(*stmt.children[0], stmt.begin, depth);
      if (stmt.form == F::Do) line(stmt.alternate, stmt.end, depth);
      if (stmt.children.size() > 1) body(*stmt.children[1], stmt.alternate, depth);
    } else {
      line(begin, stmt.end, depth);
    }
  }
  const TokenStream& in_;
  std::ostream& out_;
};

struct Object {
  Type type;
  std::vector<Value> items;
  explicit Object(const Declaration& decl)
      : type(typeOf(decl.type)), items(std::max(1, decl.count), {type, 0, ""}) {}
};

struct Location {
  std::shared_ptr<Object> object;
  std::size_t index = 0;
  Value get() const { return object && index < object->items.size() ? object->items[index] : Value{}; }
  Value put(const Value& value) const {
    if (!object || index >= object->items.size()) return value;
    return object->items[index] = value.convert(object->type);
  }
};
struct Returned { Value value; };
struct Done {};

class Interpreter {
 public:
  Interpreter(TokenStream stream, std::ostream& out, bool syntaxOnly)
      : in_(std::move(stream)), out_(out), syntaxOnly_(syntaxOnly) {}
  void run() {
    out_ << "Our-C running ...\n";
    int base = 1;
    while (in_.raw().kind != Kind::End) {
      out_ << "> ";
      try {
        Parser parser(in_, declarations_, functions_);
        const auto start = in_.position();
        if (Parser::isType(in_.peek())) {
          std::string type = in_.take().text;
          Token id = in_.require(Kind::Id);
          if (type == "void" || in_.at("(")) {
            auto function = parser.function(type, id.text, start);
            announce(id.text + "()", functions_.count(id.text));
            functions_.insert_or_assign(id.text, std::move(function));
          } else {
            for (const auto& declaration : parser.variables(type, id)) {
              announce(declaration.name, declarations_.count(declaration.name));
              declarations_[declaration.name] = declaration;
              globals_[declaration.name] = {std::make_shared<Object>(declaration), 0};
            }
          }
        } else {
          auto statement = parser.statement();
          fuel_ = 4000000;
          try {
            if (syntaxOnly_) {
              if (statement->form == Statement::Form::Expr && statement->expr->form == Expression::Form::Call)
                builtin(*statement->expr);
            } else {
              execute(*statement);
            }
          } catch (const Returned&) {
          } catch (const std::runtime_error&) {
          }
          out_ << "Statement executed ...\n";
        }
        base = in_.lastLine() + 1;
      } catch (const Done&) {
        break;
      } catch (const Error& error) {
        if (error.token.kind == Kind::End) break;
        out_ << error.message(false, base, syntaxOnly_) << '\n';
        in_.discardLine(error.token.line);
        base = error.token.line + 1;
      }
    }
    out_ << "Our-C exited ...";
  }

 private:
  using Scope = std::map<std::string, Location>;
  using Frame = std::vector<Scope>;
  class ScopeGuard {
   public:
    explicit ScopeGuard(Frame& frame) : frame_(frame) { frame_.emplace_back(); }
    ~ScopeGuard() { frame_.pop_back(); }
   private:
    Frame& frame_;
  };
  class FrameGuard {
   public:
    explicit FrameGuard(std::vector<std::unique_ptr<Frame>>& frames) : frames_(frames) {
      frames_.push_back(std::make_unique<Frame>(1));
    }
    ~FrameGuard() { frames_.pop_back(); }
   private:
    std::vector<std::unique_ptr<Frame>>& frames_;
  };
  void tick() {
    if (--fuel_ <= 0) throw std::runtime_error("execution limit exceeded");
  }
  void announce(const std::string& name, bool exists) {
    out_ << (exists ? "New definition of " : "Definition of ") << name << " entered ...\n";
  }
  Frame& frame() { return frames_.empty() ? outer_ : *frames_.back(); }
  Location lookup(const std::string& name) {
    for (auto it = frame().rbegin(); it != frame().rend(); ++it) {
      auto value = it->find(name);
      if (value != it->end()) return value->second;
    }
    auto value = globals_.find(name);
    return value == globals_.end() ? Location{} : value->second;
  }
  Location locate(const Expression& expression) {
    using F = Expression::Form;
    if (expression.form == F::Group) return locate(*expression.args[0]);
    if (expression.form != F::Name && expression.form != F::Index) return {};
    Location result = lookup(expression.token.text);
    if (expression.form == F::Index)
      result.index = static_cast<std::size_t>(evaluate(*expression.args[0]).integer());
    return result;
  }
  void execute(const Statement& statement) {
    tick();
    using F = Statement::Form;
    switch (statement.form) {
      case F::Null: break;
      case F::Expr: evaluate(*statement.expr); break;
      case F::Return: throw Returned{statement.expr ? evaluate(*statement.expr) : Value{}};
      case F::Declaration:
        for (const auto& decl : statement.declarations)
          frame().back()[decl.name] = {std::make_shared<Object>(decl), 0};
        break;
      case F::Block: {
        ScopeGuard scope(frame());
        for (const auto& child : statement.children) execute(*child);
        break;
      }
      case F::If:
        if (evaluate(*statement.expr).truth()) execute(*statement.children[0]);
        else if (statement.children.size() > 1) execute(*statement.children[1]);
        break;
      case F::While:
        while (evaluate(*statement.expr).truth()) execute(*statement.children[0]);
        break;
      case F::Do:
        do execute(*statement.children[0]); while (evaluate(*statement.expr).truth());
        break;
    }
  }
  static bool outputChain(const Expression& e) {
    using F = Expression::Form;
    if (e.form == F::Name) return e.token.text == "cout";
    return e.form == F::Binary && e.token.text == "<<" && outputChain(*e.args[0]);
  }
  Value evaluate(const Expression& expression) {
    tick();
    using F = Expression::Form;
    const auto& op = expression.token.text;
    const auto& args = expression.args;
    switch (expression.form) {
      case F::Constant: return Value::literal(expression.token);
      case F::Name: case F::Index: return locate(expression).get();
      case F::Group: return evaluate(*args[0]);
      case F::Call: return call(expression);
      case F::Choice: return evaluate(*args[evaluate(*args[0]).truth() ? 1 : 2]);
      case F::Unary: {
        Value value = evaluate(*args[0]);
        if (op == "!") return Value::boolean(!value.truth());
        if (op == "-") value.number = -value.number;
        return value;
      }
      case F::Prefix: case F::Postfix: {
        Location target = locate(*args[0]);
        Value before = target.get(), after = before;
        after.number += op == "++" ? 1 : -1;
        after = target.put(after);
        return expression.form == F::Prefix ? after : before;
      }
      case F::Assign: {
        Location target = locate(*args[0]);
        Value right = evaluate(*args[1]);
        if (op == "=") return target.put(right);
        return target.put(operation(op.substr(0, 1), target.get(), right));
      }
      case F::Binary: {
        Value lhs = evaluate(*args[0]);
        if (op == "&&" && !lhs.truth()) return Value::boolean(false);
        if (op == "||" && lhs.truth()) return Value::boolean(true);
        Value rhs = evaluate(*args[1]);
        if (op == "<<" && outputChain(*args[0])) {
          out_ << rhs.str();
          return rhs;
        }
        return operation(op, lhs, rhs);
      }
    }
    return {};
  }
  static Value operation(const std::string& op, const Value& lhs, const Value& rhs) {
    if (op == ",") return rhs;
    if (op == "&&" || op == "||") return Value::boolean(rhs.truth());
    const bool strings = lhs.type == Type::String || rhs.type == Type::String;
    if (op == "+" && strings) return {Type::String, 0, lhs.str() + rhs.str()};
    const double a = lhs.number, b = rhs.number;
    if (op == "==") return Value::boolean(strings ? lhs.str() == rhs.str() : a == b);
    if (op == "!=") return Value::boolean(strings ? lhs.str() != rhs.str() : a != b);
    if (op == "<") return Value::boolean(strings ? lhs.str() < rhs.str() : a < b);
    if (op == ">") return Value::boolean(strings ? lhs.str() > rhs.str() : a > b);
    if (op == "<=") return Value::boolean(strings ? lhs.str() <= rhs.str() : a <= b);
    if (op == ">=") return Value::boolean(strings ? lhs.str() >= rhs.str() : a >= b);
    Type type = lhs.type == Type::Float || rhs.type == Type::Float ? Type::Float : Type::Int;
    if (op == "+") return {type, a + b, ""};
    if (op == "-") return {type, a - b, ""};
    if (op == "*") return {type, a * b, ""};
    if (op == "/") {
      if (b == 0) return {type, 0, ""};
      return {type, type == Type::Int ? std::trunc(a / b) : a / b, ""};
    }
    const long long i = lhs.integer(), j = rhs.integer();
    if (op == "%") return {Type::Int, j ? double(i % j) : 0, ""};
    if (op == "&") return {Type::Int, double(i & j), ""};
    if (op == "|") return {Type::Int, double(i | j), ""};
    if (op == "^") return {Type::Int, double(i ^ j), ""};
    if (op == "<<" && j >= 0 && j < 63) return {Type::Int, std::ldexp(double(i), int(j)), ""};
    if (op == ">>" && j >= 0 && j < 63) return {Type::Int, double(i >> j), ""};
    return {};
  }
  bool builtin(const Expression& expression) {
    const auto& name = expression.token.text;
    if (name == "Done") throw Done{};
    if (name == "ListAllVariables") {
      for (const auto& var : declarations_) out_ << var.first << '\n';
    } else if (name == "ListAllFunctions") {
      for (const auto& fn : functions_) out_ << fn.first << "()\n";
    } else if (name == "ListVariable" || name == "ListFunction") {
      if (expression.args.empty()) return true;
      const auto arg = evaluate(*expression.args[0]).str();
      if (name == "ListVariable") {
        auto it = declarations_.find(arg);
        if (it != declarations_.end()) out_ << it->second.str() << '\n';
      } else {
        auto it = functions_.find(arg);
        if (it != functions_.end()) PrettyPrinter(in_, out_).print(it->second);
      }
    } else return false;
    return true;
  }
  Value call(const Expression& expression) {
    if (builtin(expression)) return {};
    auto it = functions_.find(expression.token.text);
    if (it == functions_.end() || frames_.size() >= 512) return {};
    const auto& fn = it->second;
    Scope parameters;
    for (std::size_t i = 0; i < fn.parameters.size(); ++i) {
      const auto& parameter = fn.parameters[i];
      Location binding;
      if (i < expression.args.size() && (parameter.reference || parameter.count))
        binding = locate(*expression.args[i]);
      if (!binding.object) {
        binding = {std::make_shared<Object>(parameter), 0};
        if (i < expression.args.size()) binding.put(evaluate(*expression.args[i]));
      }
      parameters[parameter.name] = std::move(binding);
    }
    for (std::size_t i = fn.parameters.size(); i < expression.args.size(); ++i)
      evaluate(*expression.args[i]);
    FrameGuard callFrame(frames_);
    frame().front() = std::move(parameters);
    try {
      execute(*fn.body);
    } catch (const Returned& ret) {
      return ret.value.convert(typeOf(fn.type));
    }
    return {};
  }

  TokenStream in_;
  std::ostream& out_;
  bool syntaxOnly_;
  int fuel_ = 0;
  Frame outer_{1};
  std::vector<std::unique_ptr<Frame>> frames_;
  Scope globals_;
  std::map<std::string, Declaration> declarations_;
  std::map<std::string, Function> functions_;
};

bool calculatorInput(const std::vector<Token>& tokens) {
  for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
    if (tokens[i].text == "Done" && tokens[i + 1].text == "(") return false;
    if (tokens[i].text == ":=" || (tokens[i].text == "quit" && tokens[i + 1].text != "("))
      return true;
  }
  return false;
}

}  // namespace ourc

int main(int argc, char** argv) {
  int project = OURC_PROJECT;
  if (argc > 1) {
    const std::string mode = argv[1];
    if (mode == "--calculator") project = 1;
    else if (mode == "--syntax-only") project = 2;
    else if (mode == "--execute") project = 3;
  }
  int testNumber;
  if (!(std::cin >> testNumber)) return 0;
  std::string text{std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
  if (!text.empty() && text.front() == '\r') text.erase(0, 1);
  if (!text.empty() && text.front() == '\n') text.erase(0, 1);
  const bool calculator = project == 1 || (project == 0 && ourc::calculatorInput(ourc::Lexer::scan(text, true)));
  ourc::TokenStream stream(ourc::Lexer::scan(text, calculator));
  if (calculator) ourc::Calculator(std::move(stream)).run(std::cout);
  else ourc::Interpreter(std::move(stream), std::cout, project == 2).run();
}
