#define PROJECT 4
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include <map>

using namespace std;

#if PROJECT == 1

class Value {
public:
  double num;
  bool isFloat;
  Value() : num(0), isFloat(false) {}
  Value(double n, bool f) : num(n), isFloat(f) {}
  string toString() const {
    char buf[512];
    if (isFloat) snprintf(buf, sizeof(buf), "%.3f", num);
    else snprintf(buf, sizeof(buf), "%lld", (long long)num);
    return buf;
  }
};

class CalcError {
public:
  string msg;
  explicit CalcError(const string &m) : msg(m) {}
};

class QuitSignal {};

class Token {
public:
  enum Type { IDENT, NUM, OP, END };
  Type type;
  string text;
  Token() : type(END) {}
  Token(Type t, const string &s) : type(t), text(s) {}
  bool is(const string &s) const { return type == OP && text == s; }
};

class Lexer {
public:
  Lexer() : hasPeek(false) {}
  Token peek() {
    if (!hasPeek) { peeked = scan(); hasPeek = true; }
    return peeked;
  }
  Token next() {
    Token t = peek();
    hasPeek = false;
    return t;
  }
  void skipLine() {
    hasPeek = false;
    while (true) {
      int c = cin.get();
      if (c == '\n' || c == EOF) break;
    }
  }

private:
  bool hasPeek;
  Token peeked;

  Token scan() {
    while (true) {
      int c = cin.peek();
      if (c == EOF) throw QuitSignal();
      if (isspace(c)) { cin.get(); continue; }
      if (c == '/') {
        cin.get();
        if (cin.peek() == '/') {
          while (cin.peek() != '\n' && cin.peek() != EOF) cin.get();
          continue;
        }
        return Token(Token::OP, "/");
      }
      break;
    }
    int c = cin.get();
    if (isalpha(c)) {
      string s(1, (char)c);
      while (isalnum(cin.peek()) || cin.peek() == '_') s += (char)cin.get();
      return Token(Token::IDENT, s);
    }
    if (isdigit(c) || c == '.') {
      string s(1, (char)c);
      bool dot = (c == '.');
      while (isdigit(cin.peek()) || (!dot && cin.peek() == '.')) {
        if (cin.peek() == '.') dot = true;
        s += (char)cin.get();
      }
      if (s == ".") throw CalcError("Unrecognized token with first char : '.'");
      return Token(Token::NUM, s);
    }
    string s(1, (char)c);
    switch (c) {
    case '+': case '-': case '*': case '(': case ')': case ';': case '=':
      return Token(Token::OP, s);
    case '<':
      if (cin.peek() == '>' || cin.peek() == '=') s += (char)cin.get();
      return Token(Token::OP, s);
    case '>':
      if (cin.peek() == '=') s += (char)cin.get();
      return Token(Token::OP, s);
    case ':':
      if (cin.peek() == '=') { cin.get(); return Token(Token::OP, ":="); }
      break;
    }
    throw CalcError("Unrecognized token with first char : '" + s + "'");
  }
};

class Calculator {
public:
  void run() {
    string first;
    getline(cin, first);
    cout << "Program starts..." << endl;
    while (true) {
      cout << "> ";
      try {
        string out = command();
        cout << out << endl;
      } catch (CalcError &e) {
        cout << e.msg << endl;
        lexer.skipLine();
      } catch (QuitSignal &) {
        break;
      }
    }
    cout << "Program exits..." << endl;
  }

private:
  Lexer lexer;
  map<string, Value> vars;
  bool divZero;
  string pendingUndefined;

  void checkPending() {
    if (!pendingUndefined.empty()) throw CalcError("Undefined identifier : '" + pendingUndefined + "'");
  }

  static CalcError unexpected(const Token &t) {
    return CalcError("Unexpected token : '" + t.text + "'");
  }

  Value lookup(const string &name) {
    auto it = vars.find(name);
    if (it == vars.end()) {
      throw CalcError("Undefined identifier : '" + name + "'");
    }
    return it->second;
  }

  string command() {
    divZero = false;
    pendingUndefined.clear();
    Token t = lexer.peek();
    if (t.type == Token::IDENT && t.text == "quit") {
      lexer.next();
      throw QuitSignal();
    }
    string result;
    if (t.type == Token::IDENT) {
      lexer.next();
      if (lexer.peek().is(":=")) {
        lexer.next();
        Value v = arithExp();
        expectSemicolon();
        checkPending();
        if (divZero) return "Error";
        vars[t.text] = v;
        return v.toString();
      }
      Token f = lexer.peek();
      if (!(f.is("+") || f.is("-") || f.is("*") || f.is("/") || f.is("=") || f.is("<>") || f.is(">") ||
            f.is("<") || f.is(">=") || f.is("<=") || f.is(";")))
        throw unexpected(f);
      Value first = lookup(t.text);
      Value v = restOfArith(restOfTerm(first));
      result = boolTail(v);
    } else {
      Value v = arithExp();
      result = boolTail(v);
    }
    expectSemicolon();
    checkPending();
    if (divZero) return "Error";
    return result;
  }

  void expectSemicolon() {
    Token t = lexer.next();
    if (!t.is(";")) throw unexpected(t);
  }

  string boolTail(const Value &left) {
    Token t = lexer.peek();
    if (t.is("=") || t.is("<>") || t.is(">") || t.is("<") || t.is(">=") || t.is("<=")) {
      lexer.next();
      Value right = arithExp();
      double a = left.num, b = right.num;
      const double eps = 0.0001;
      bool r;
      if (t.text == "=") r = fabs(a - b) <= eps;
      else if (t.text == "<>") r = fabs(a - b) > eps;
      else if (t.text == ">") r = a > b && fabs(a - b) > eps;
      else if (t.text == "<") r = a < b && fabs(a - b) > eps;
      else if (t.text == ">=") r = a > b || fabs(a - b) <= eps;
      else r = a < b || fabs(a - b) <= eps;
      return r ? "true" : "false";
    }
    return left.toString();
  }

  Value arithExp() { return restOfArith(term()); }

  Value restOfArith(Value v) {
    while (true) {
      Token t = lexer.peek();
      if (t.is("+") || t.is("-")) {
        lexer.next();
        Value r = term();
        v = Value(t.text == "+" ? v.num + r.num : v.num - r.num, v.isFloat || r.isFloat);
      } else return v;
    }
  }

  Value term() { return restOfTerm(factor()); }

  Value restOfTerm(Value v) {
    while (true) {
      Token t = lexer.peek();
      if (t.is("*") || t.is("/")) {
        lexer.next();
        Value r = factor();
        bool f = v.isFloat || r.isFloat;
        if (t.text == "*") v = Value(v.num * r.num, f);
        else {
          if (r.num == 0) { divZero = true; v = Value(0, f); }
          else if (f) v = Value(v.num / r.num, true);
          else v = Value((double)((long long)v.num / (long long)r.num), false);
        }
      } else return v;
    }
  }

  Value factor() {
    Token t = lexer.next();
    double sign = 1;
    if (t.is("+") || t.is("-")) {
      if (t.text == "-") sign = -1;
      t = lexer.next();
      if (t.type != Token::NUM && t.type != Token::IDENT) throw unexpected(t);
    }
    if (t.type == Token::NUM) {
      bool f = t.text.find('.') != string::npos;
      return Value(sign * atof(t.text.c_str()), f);
    }
    if (t.type == Token::IDENT) {
      Value v = lookup(t.text);
      return Value(sign * v.num, v.isFloat);
    }
    if (t.is("(")) {
      Value v = arithExp();
      Token r = lexer.next();
      if (!r.is(")")) throw unexpected(r);
      return v;
    }
    throw unexpected(t);
  }
};

int main() {
  Calculator calc;
  calc.run();
  return 0;
}


#else

#include <set>
#include <sstream>
#include <algorithm>

// ===================== Errors / signals =====================

class OurCError {
public:
  string msg;
  int line;
  explicit OurCError(const string &m, int l = 0) : msg(m), line(l) {}
  static OurCError unrecognized(int line, char c) {
    return OurCError("Line " + to_string(line) + " : unrecognized token with first char : '" + string(1, c) + "'", line);
  }
  static OurCError unexpected(int line, const string &t) {
    return OurCError("Line " + to_string(line) + " : unexpected token" + string(PROJECT == 2 ? " :" : "") + " '" + t + "'", line);
  }
  static OurCError undefined(int line, const string &t) {
    return OurCError("Line " + to_string(line) + " : undefined identifier" + string(PROJECT == 2 ? " :" : "") + " '" + t + "'", line);
  }
};

class RuntimeError {
public:
  string msg;
  explicit RuntimeError(const string &m) : msg(m) {}
};

class DoneSignal {};
class EofSignal {};

// ===================== Tokens / Lexer =====================

class Token {
public:
  enum Type { IDENT, CONSTANT, KEYWORD, OP, END };
  Type type;
  string text;
  int line;
  Token() : type(END), line(0) {}
  Token(Type t, const string &s, int l) : type(t), text(s), line(l) {}
  bool is(const string &s) const { return (type == OP || type == KEYWORD) && text == s; }
  bool isTypeSpec() const {
    return type == KEYWORD && (text == "int" || text == "float" || text == "char" || text == "bool" || text == "string");
  }
};

class SourceReader {
public:
  int line;
  SourceReader() : line(1) {}
  int peek() { return cin.peek(); }
  int get() {
    int c = cin.get();
    if (c == '\n') line++;
    return c;
  }
};

class Lexer {
public:
  SourceReader rd;
  Lexer() : hasPeek(false), lastLine(1) {}

  Token peek() {
    if (!hasPeek) { peeked = scan(); hasPeek = true; }
    return peeked;
  }
  Token next() {
    Token t = peek();
    hasPeek = false;
    lastLine = t.line;
    return t;
  }

  void recoverFromError(int errLine) {
    if (hasPeek && peeked.line > errLine) {
      peeked.line -= errLine;
      rd.line -= errLine;
      return;
    }
    hasPeek = false;
    while (true) {
      int c = rd.get();
      if (c == '\n' || c == EOF) break;
    }
    rd.line = 1;
  }

  void finishUnit() {
    if (hasPeek) {
      int offset = (peeked.line == lastLine) ? lastLine - 1 : lastLine;
      peeked.line -= offset;
      rd.line -= offset;
      return;
    }
    while (true) {
      int c = rd.peek();
      if (c == ' ' || c == '\t' || c == '\r') { rd.get(); continue; }
      if (c == '/') {
        cin.get();
        if (cin.peek() == '/') {
          while (rd.peek() != '\n' && rd.peek() != EOF) rd.get();
          continue;
        }
        cin.putback('/');
        break;
      }
      if (c == '\n') { rd.get(); }
      break;
    }
    rd.line = 1;
  }

private:
  bool hasPeek;
  Token peeked;
  int lastLine;

  static bool isKeyword(const string &s) {
    static const set<string> kw = {"int", "float", "char", "bool", "string", "void", "if", "else",
                                   "while", "do", "return"};
    return kw.count(s) > 0;
  }

  Token scan() {
    while (true) {
      int c = rd.peek();
      if (c == EOF) throw EofSignal();
      if (isspace(c)) { rd.get(); continue; }
      if (c == '/') {
        rd.get();
        if (rd.peek() == '/') {
          while (rd.peek() != '\n' && rd.peek() != EOF) rd.get();
          continue;
        }
        if (rd.peek() == '*') {
          rd.get();
          int prev = 0;
          while (true) {
            int d = rd.get();
            if (d == EOF) throw EofSignal();
            if (prev == '*' && d == '/') break;
            prev = d;
          }
          continue;
        }
        int line = rd.line;
        if (rd.peek() == '=') { rd.get(); return Token(Token::OP, "/=", line); }
        return Token(Token::OP, "/", line);
      }
      break;
    }
    int line = rd.line;
    int c = rd.get();
    if (isalpha(c)) {
      string s(1, (char)c);
      while (isalnum(rd.peek()) || rd.peek() == '_') s += (char)rd.get();
      if (s == "true" || s == "false") return Token(Token::CONSTANT, s, line);
      return Token(isKeyword(s) ? Token::KEYWORD : Token::IDENT, s, line);
    }
    if (isdigit(c) || (c == '.' && isdigit(rd.peek()))) {
      string s(1, (char)c);
      bool dot = (c == '.');
      while (isdigit(rd.peek()) || (!dot && rd.peek() == '.')) {
        if (rd.peek() == '.') dot = true;
        s += (char)rd.get();
      }
      return Token(Token::CONSTANT, s, line);
    }
    if (c == '\'') {
      string s = "'";
      while (true) {
        int d = rd.peek();
        if (d == '\n' || d == EOF) break;
        rd.get();
        s += (char)d;
        if (d == '\\') { s += (char)rd.get(); continue; }
        if (d == '\'') break;
      }
      return Token(Token::CONSTANT, s, line);
    }
    if (c == '"') {
      string s = "\"";
      while (true) {
        int d = rd.peek();
        if (d == '\n' || d == EOF) break;
        rd.get();
        s += (char)d;
        if (d == '\\') { s += (char)rd.get(); continue; }
        if (d == '"') break;
      }
      return Token(Token::CONSTANT, s, line);
    }
    string s(1, (char)c);
    int n = rd.peek();
    switch (c) {
    case '+':
      if (n == '+' || n == '=') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '-':
      if (n == '-' || n == '=') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '*': case '%': case '=': case '!':
      if (n == '=') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '>':
      if (n == '=' || n == '>') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '<':
      if (n == '=' || n == '<') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '&':
      if (n == '&') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '|':
      if (n == '|') s += (char)rd.get();
      return Token(Token::OP, s, line);
    case '(': case ')': case '[': case ']': case '{': case '}': case '^':
    case ';': case ',': case '?': case ':':
      return Token(Token::OP, s, line);
    }
    throw OurCError::unrecognized(line, (char)c);
  }
};

// ===================== Values / runtime storage =====================

class Value {
public:
  enum Type { INT, FLOAT, CHAR, BOOL, STRING, VOID, STREAM };
  Type type;
  long long iv;
  double fv;
  string sv;
  Value() : type(VOID), iv(0), fv(0) {}
  static Value makeInt(long long v) { Value x; x.type = INT; x.iv = v; return x; }
  static Value makeFloat(double v) { Value x; x.type = FLOAT; x.fv = v; return x; }
  static Value makeChar(char v) { Value x; x.type = CHAR; x.iv = v; return x; }
  static Value makeBool(bool v) { Value x; x.type = BOOL; x.iv = v ? 1 : 0; return x; }
  static Value makeString(const string &v) { Value x; x.type = STRING; x.sv = v; return x; }
  static Value makeStream(const string &n) { Value x; x.type = STREAM; x.sv = n; return x; }
  static Value defaultOf(const string &t) {
    if (t == "int") return makeInt(0);
    if (t == "float") return makeFloat(0);
    if (t == "char") return makeChar('\0');
    if (t == "bool") return makeBool(false);
    if (t == "string") return makeString("");
    return Value();
  }

  bool isNumeric() const { return type == INT || type == FLOAT || type == CHAR || type == BOOL; }
  double asDouble() const { return type == FLOAT ? fv : (double)iv; }
  long long asInt() const { return type == FLOAT ? (long long)fv : iv; }
  bool truth() const {
    if (type == FLOAT) return fv != 0;
    if (type == STRING) return !sv.empty();
    return iv != 0;
  }

  string toOutput() const {
    switch (type) {
    case INT: return to_string(iv);
    case FLOAT: {
      ostringstream os;
      os << fv;
      return os.str();
    }
    case CHAR: return string(1, (char)iv);
    case BOOL: return iv ? "true" : "false";
    case STRING: return sv;
    default: return "";
    }
  }

  Value convertTo(const string &t) const {
    if (t == "int") return makeInt(type == STRING ? 0 : asInt());
    if (t == "float") return makeFloat(type == STRING ? 0 : asDouble());
    if (t == "char") return makeChar((char)(type == STRING ? 0 : asInt()));
    if (t == "bool") return makeBool(truth());
    if (t == "string") return type == STRING ? *this : makeString(toOutput());
    return *this;
  }
};

class Variable {
public:
  string type;
  int size;  // -1 for scalar
  vector<Value> data;
  Value *alias = nullptr;
  Value &scalar() { return alias ? *alias : data[0]; }
  Variable(const string &t, int sz) : type(t), size(sz) {
    data.assign(sz < 0 ? 1 : max(sz, 0), Value::defaultOf(t));
  }
};

// ===================== AST =====================

class Runtime;

class Printer {
public:
  static string ind(int n) { return string(n, ' '); }
};

class Expr {
public:
  int line;
  Expr() : line(0) {}
  virtual ~Expr() {}
  virtual Value eval(Runtime &rt) = 0;
  virtual string print() const = 0;
  virtual bool isLvalue() const { return false; }
  virtual Value *ref(Runtime &) { return nullptr; }
  virtual string lvalueType(Runtime &) { return ""; }
};

class Stmt {
public:
  virtual ~Stmt() {}
  virtual void exec(Runtime &rt) = 0;
  virtual void print(ostream &os, int indent) const = 0;
  virtual bool isCompound() const { return false; }
};

class Declarator {
public:
  string name;
  int size;
  string sizeText;
  Declarator(const string &n, int s, const string &st) : name(n), size(s), sizeText(st) {}
};

class Param {
public:
  string type;
  bool isRef;
  string name;
  int size;
  string sizeText;
};

class CompoundStmt;

class FunctionDef {
public:
  string retType;
  string name;
  vector<Param> params;
  CompoundStmt *body;
  bool voidParam;
  FunctionDef() : body(nullptr), voidParam(false) {}
  string print() const;
};

class ReturnSignal {
public:
  Value v;
  explicit ReturnSignal(const Value &x) : v(x) {}
};

// ----- Runtime -----

class Runtime {
public:
  map<string, Variable *> globals;
  map<string, FunctionDef *> funcs;
  vector<vector<map<string, Variable *>>> frames;  // frames of scope stacks
  vector<pair<string, vector<Declarator>>> globalDeclOrder;
  map<string, pair<string, Declarator *>> globalDecls;
  bool executing;

  Runtime() : executing(PROJECT >= 3) {}

  Variable *findVar(const string &name) {
    if (!frames.empty()) {
      auto &scopes = frames.back();
      for (int i = (int)scopes.size() - 1; i >= 0; i--) {
        auto it = scopes[i].find(name);
        if (it != scopes[i].end()) return it->second;
      }
    }
    auto it = globals.find(name);
    if (it != globals.end()) return it->second;
    return nullptr;
  }

  void declareLocal(const string &name, Variable *v) {
    if (frames.empty()) {
      frames.push_back(vector<map<string, Variable *>>());
    }
    if (frames.back().empty()) frames.back().push_back(map<string, Variable *>());
    frames.back().back()[name] = v;
  }

  void pushScope() {
    if (frames.empty()) frames.push_back(vector<map<string, Variable *>>());
    frames.back().push_back(map<string, Variable *>());
  }
  void popScope() {
    frames.back().pop_back();
    if (frames.size() == 1 && frames.back().empty()) frames.pop_back();
  }

  Value callFunction(const string &name, vector<class Expr *> &args, int line);
  Value callSystem(const string &name, vector<Expr *> &args);
  static bool isSystemFunction(const string &n) {
    return n == "ListAllVariables" || n == "ListAllFunctions" || n == "ListVariable" || n == "ListFunction" ||
           n == "Done";
  }

  static Value arith(const string &op, const Value &a, const Value &b) {
    if (op == "+" && (a.type == Value::STRING || b.type == Value::STRING))
      return Value::makeString(a.toOutput() + b.toOutput());
    if (op == "&&") return Value::makeBool(a.truth() && b.truth());
    if (op == "||") return Value::makeBool(a.truth() || b.truth());
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
      int cmp;
      if (a.type == Value::STRING || b.type == Value::STRING) {
        string x = a.toOutput(), y = b.toOutput();
        cmp = x < y ? -1 : (x > y ? 1 : 0);
      } else {
        double x = a.asDouble(), y = b.asDouble();
        cmp = x < y ? -1 : (x > y ? 1 : 0);
      }
      bool r;
      if (op == "==") r = cmp == 0;
      else if (op == "!=") r = cmp != 0;
      else if (op == "<") r = cmp < 0;
      else if (op == ">") r = cmp > 0;
      else if (op == "<=") r = cmp <= 0;
      else r = cmp >= 0;
      return Value::makeBool(r);
    }
    bool isF = a.type == Value::FLOAT || b.type == Value::FLOAT;
    if (op == "%" || op == "&" || op == "|" || op == "^" || op == "<<" || op == ">>") {
      long long x = a.asInt(), y = b.asInt();
      if (op == "%") {
        if (y == 0) throw RuntimeError("division by zero");
        return Value::makeInt(x % y);
      }
      if (op == "&") return Value::makeInt(x & y);
      if (op == "|") return Value::makeInt(x | y);
      if (op == "^") return Value::makeInt(x ^ y);
      if (op == "<<") return Value::makeInt(x << y);
      return Value::makeInt(x >> y);
    }
    if (isF) {
      double x = a.asDouble(), y = b.asDouble();
      if (op == "+") return Value::makeFloat(x + y);
      if (op == "-") return Value::makeFloat(x - y);
      if (op == "*") return Value::makeFloat(x * y);
      if (op == "/") {
        if (y == 0) throw RuntimeError("division by zero");
        return Value::makeFloat(x / y);
      }
    } else {
      long long x = a.asInt(), y = b.asInt();
      if (op == "+") return Value::makeInt(x + y);
      if (op == "-") return Value::makeInt(x - y);
      if (op == "*") return Value::makeInt(x * y);
      if (op == "/") {
        if (y == 0) throw RuntimeError("division by zero");
        return Value::makeInt(x / y);
      }
    }
    return Value();
  }
};

// ----- Expressions -----

class ConstExpr : public Expr {
public:
  string text;
  Value v;
  explicit ConstExpr(const string &t) : text(t) {
    if (t == "true") v = Value::makeBool(true);
    else if (t == "false") v = Value::makeBool(false);
    else if (t[0] == '\'') v = Value::makeChar(unescape(t.substr(1, t.size() - 2))[0]);
    else if (t[0] == '"') v = Value::makeString(unescape(t.substr(1, t.size() - 2)));
    else if (t.find('.') != string::npos) v = Value::makeFloat(atof(t.c_str()));
    else v = Value::makeInt(atoll(t.c_str()));
  }
  static string unescape(const string &s) {
    string r;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == '\\' && i + 1 < s.size()) {
        char n = s[++i];
        if (n == 'n') r += '\n';
        else if (n == 't') r += '\t';
        else if (n == '0') r += '\0';
        else r += n;
      } else r += s[i];
    }
    if (r.empty()) r += '\0';
    return r;
  }
  Value eval(Runtime &) { return v; }
  string print() const { return text; }
};

class IdentExpr : public Expr {
public:
  string name;
  explicit IdentExpr(const string &n) : name(n) {}
  Value eval(Runtime &rt) {
    if (name == "cout" || name == "cin") return Value::makeStream(name);
    Variable *v = rt.findVar(name);
    if (!v) throw RuntimeError("undefined " + name);
    return v->scalar();
  }
  string print() const { return name; }
  bool isLvalue() const { return true; }
  Value *ref(Runtime &rt) {
    Variable *v = rt.findVar(name);
    return v ? &v->scalar() : nullptr;
  }
  string lvalueType(Runtime &rt) {
    Variable *v = rt.findVar(name);
    return v ? v->type : "";
  }
};

class IndexExpr : public Expr {
public:
  string name;
  Expr *index;
  IndexExpr(const string &n, Expr *i) : name(n), index(i) {}
  Value eval(Runtime &rt) { return *ref(rt); }
  string print() const { return name + "[ " + index->print() + " ]"; }
  bool isLvalue() const { return true; }
  Value *ref(Runtime &rt) {
    Variable *v = rt.findVar(name);
    long long i = index->eval(rt).asInt();
    if (!v || i < 0 || i >= (long long)v->data.size()) throw RuntimeError("index out of range");
    return &v->data[i];
  }
  string lvalueType(Runtime &rt) {
    Variable *v = rt.findVar(name);
    return v ? v->type : "";
  }
};

class CallExpr : public Expr {
public:
  string name;
  vector<Expr *> args;
  CallExpr(const string &n, const vector<Expr *> &a) : name(n), args(a) {}
  Value eval(Runtime &rt) {
    if (Runtime::isSystemFunction(name)) return rt.callSystem(name, args);
    return rt.callFunction(name, args, line);
  }
  string print() const {
    string s = name + "(";
    for (size_t i = 0; i < args.size(); i++) s += (i ? ", " : " ") + args[i]->print();
    s += args.empty() ? ")" : " )";
    return s;
  }
};

class ParenExpr : public Expr {
public:
  Expr *inner;
  explicit ParenExpr(Expr *e) : inner(e) {}
  Value eval(Runtime &rt) { return inner->eval(rt); }
  string print() const { return "( " + inner->print() + " )"; }
};

class UnaryExpr : public Expr {
public:
  string op;
  Expr *operand;
  UnaryExpr(const string &o, Expr *e) : op(o), operand(e) {}
  Value eval(Runtime &rt) {
    Value v = operand->eval(rt);
    if (op == "!") return Value::makeBool(!v.truth());
    if (op == "+") return v;
    if (v.type == Value::FLOAT) return Value::makeFloat(-v.fv);
    return Value::makeInt(-v.asInt());
  }
  string print() const { return op + operand->print(); }
};

class IncDecExpr : public Expr {
public:
  string op;
  Expr *target;
  bool prefix;
  IncDecExpr(const string &o, Expr *t, bool p) : op(o), target(t), prefix(p) {}
  Value eval(Runtime &rt) {
    Value *r = target->ref(rt);
    Value old = *r;
    Value nv = Runtime::arith(op == "++" ? "+" : "-", old, Value::makeInt(1)).convertTo(target->lvalueType(rt));
    *r = nv;
    return prefix ? nv : old;
  }
  string print() const { return prefix ? op + target->print() : target->print() + op; }
};

class BinaryExpr : public Expr {
public:
  string op;
  Expr *left, *right;
  BinaryExpr(const string &o, Expr *l, Expr *r) : op(o), left(l), right(r) {}
  Value eval(Runtime &rt) {
    Value a = left->eval(rt);
    if (a.type == Value::STREAM) {
      if (a.sv == "cout" && op == "<<") {
        Value b = right->eval(rt);
        cout << b.toOutput();
        return a;
      }
      if (a.sv == "cin" && op == ">>") {
        return a;
      }
    }
    if (op == "&&") {
      if (!a.truth()) return Value::makeBool(false);
      return Value::makeBool(right->eval(rt).truth());
    }
    if (op == "||") {
      if (a.truth()) return Value::makeBool(true);
      return Value::makeBool(right->eval(rt).truth());
    }
    Value b = right->eval(rt);
    return Runtime::arith(op, a, b);
  }
  string print() const { return left->print() + " " + op + " " + right->print(); }
};

class AssignExpr : public Expr {
public:
  string op;
  Expr *target, *value;
  AssignExpr(const string &o, Expr *t, Expr *v) : op(o), target(t), value(v) {}
  Value eval(Runtime &rt) {
    Value v = value->eval(rt);
    Value *r = target->ref(rt);
    string t = target->lvalueType(rt);
    if (op == "=") *r = v.convertTo(t);
    else *r = Runtime::arith(op.substr(0, 1), *r, v).convertTo(t);
    return *r;
  }
  string print() const { return target->print() + " " + op + " " + value->print(); }
};

class CondExpr : public Expr {
public:
  Expr *cond, *a, *b;
  CondExpr(Expr *c, Expr *x, Expr *y) : cond(c), a(x), b(y) {}
  Value eval(Runtime &rt) { return cond->eval(rt).truth() ? a->eval(rt) : b->eval(rt); }
  string print() const { return cond->print() + " ? " + a->print() + " : " + b->print(); }
};

class CommaExpr : public Expr {
public:
  vector<Expr *> list;
  explicit CommaExpr(const vector<Expr *> &l) : list(l) {}
  Value eval(Runtime &rt) {
    Value v;
    for (Expr *e : list) v = e->eval(rt);
    return v;
  }
  string print() const {
    string s;
    for (size_t i = 0; i < list.size(); i++) s += (i ? ", " : "") + list[i]->print();
    return s;
  }
};

// ----- Statements -----

class EmptyStmt : public Stmt {
public:
  void exec(Runtime &) {}
  void print(ostream &os, int indent) const { os << Printer::ind(indent) << ";\n"; }
};

class ExprStmt : public Stmt {
public:
  Expr *expr;
  explicit ExprStmt(Expr *e) : expr(e) {}
  void exec(Runtime &rt) { expr->eval(rt); }
  void print(ostream &os, int indent) const { os << Printer::ind(indent) << expr->print() << " ;\n"; }
};

class ReturnStmt : public Stmt {
public:
  Expr *expr;
  explicit ReturnStmt(Expr *e) : expr(e) {}
  void exec(Runtime &rt) { throw ReturnSignal(expr ? expr->eval(rt) : Value()); }
  void print(ostream &os, int indent) const {
    os << Printer::ind(indent) << "return";
    if (expr) os << " " << expr->print();
    os << " ;\n";
  }
};

class DeclStmt : public Stmt {
public:
  string type;
  vector<Declarator> decls;
  DeclStmt(const string &t, const vector<Declarator> &d) : type(t), decls(d) {}
  void exec(Runtime &rt) {
    for (auto &d : decls) rt.declareLocal(d.name, new Variable(type, d.size));
  }
  string text() const {
    string s = type + " ";
    for (size_t i = 0; i < decls.size(); i++) {
      if (i) s += ", ";
      s += decls[i].name;
      if (decls[i].size >= 0) s += "[ " + decls[i].sizeText + " ]";
    }
    return s + " ;";
  }
  void print(ostream &os, int indent) const { os << Printer::ind(indent) << text() << "\n"; }
};

class CompoundStmt : public Stmt {
public:
  vector<Stmt *> items;
  bool ownScope;
  CompoundStmt() : ownScope(true) {}
  void exec(Runtime &rt) {
    if (ownScope) rt.pushScope();
    try {
      for (Stmt *s : items) s->exec(rt);
    } catch (...) {
      if (ownScope) rt.popScope();
      throw;
    }
    if (ownScope) rt.popScope();
  }
  bool isCompound() const { return true; }
  void printBody(ostream &os, int indent) const {
    os << "{\n";
    for (Stmt *s : items) s->print(os, indent + 2);
    os << Printer::ind(indent) << "}";
  }
  void print(ostream &os, int indent) const {
    os << Printer::ind(indent);
    printBody(os, indent);
    os << "\n";
  }
};

class StmtPrinter {
public:
  // prints a sub-statement after a header (if/while/else/do)
  static void sub(ostream &os, const Stmt *s, int indent) {
    if (s->isCompound()) {
      os << " ";
      static_cast<const CompoundStmt *>(s)->printBody(os, indent);
      os << "\n";
    } else {
      os << "\n";
      s->print(os, indent + 2);
    }
  }
};

class IfStmt : public Stmt {
public:
  Expr *cond;
  Stmt *thenS, *elseS;
  IfStmt(Expr *c, Stmt *t, Stmt *e) : cond(c), thenS(t), elseS(e) {}
  void exec(Runtime &rt) {
    if (cond->eval(rt).truth()) thenS->exec(rt);
    else if (elseS) elseS->exec(rt);
  }
  void print(ostream &os, int indent) const {
    os << Printer::ind(indent) << "if ( " << cond->print() << " )";
    StmtPrinter::sub(os, thenS, indent);
    if (elseS) {
      os << Printer::ind(indent) << "else";
      StmtPrinter::sub(os, elseS, indent);
    }
  }
};

class WhileStmt : public Stmt {
public:
  Expr *cond;
  Stmt *body;
  WhileStmt(Expr *c, Stmt *b) : cond(c), body(b) {}
  void exec(Runtime &rt) {
    while (cond->eval(rt).truth()) body->exec(rt);
  }
  void print(ostream &os, int indent) const {
    os << Printer::ind(indent) << "while ( " << cond->print() << " )";
    StmtPrinter::sub(os, body, indent);
  }
};

class DoWhileStmt : public Stmt {
public:
  Stmt *body;
  Expr *cond;
  DoWhileStmt(Stmt *b, Expr *c) : body(b), cond(c) {}
  void exec(Runtime &rt) {
    do {
      body->exec(rt);
    } while (cond->eval(rt).truth());
  }
  void print(ostream &os, int indent) const {
    os << Printer::ind(indent) << "do";
    StmtPrinter::sub(os, body, indent);
    os << Printer::ind(indent) << "while ( " << cond->print() << " ) ;\n";
  }
};

string FunctionDef::print() const {
  ostringstream os;
  os << retType << " " << name << "(";
  if (params.empty()) os << (voidParam ? " void )" : ")");
  else {
    for (size_t i = 0; i < params.size(); i++) {
      os << (i ? ", " : " ") << params[i].type << " ";
      if (params[i].isRef) os << "& ";
      os << params[i].name;
      if (params[i].size >= 0) os << "[ " << params[i].sizeText << " ]";
    }
    os << " )";
  }
  os << " ";
  body->printBody(os, 0);
  os << "\n";
  return os.str();
}

// ----- Runtime calls -----

Value Runtime::callFunction(const string &name, vector<Expr *> &args, int) {
  FunctionDef *f = funcs[name];
  vector<Variable *> bound;
  for (size_t i = 0; i < f->params.size(); i++) {
    const Param &p = f->params[i];
    Expr *a = args[i];
    if (p.isRef || p.size >= 0) {
      Variable *v = nullptr;
      if (IdentExpr *ie = dynamic_cast<IdentExpr *>(a)) v = findVar(ie->name);
      if (v) bound.push_back(v);
      else if (IndexExpr *xe = dynamic_cast<IndexExpr *>(a)) {
        Variable *nv = new Variable(p.type, -1);
        nv->alias = xe->ref(*this);
        bound.push_back(nv);
      } else {
        Variable *nv = new Variable(p.type, -1);
        nv->data[0] = a->eval(*this).convertTo(p.type);
        bound.push_back(nv);
      }
    } else {
      Variable *nv = new Variable(p.type, -1);
      nv->data[0] = a->eval(*this).convertTo(p.type);
      bound.push_back(nv);
    }
  }
  frames.push_back(vector<map<string, Variable *>>());
  frames.back().push_back(map<string, Variable *>());
  for (size_t i = 0; i < f->params.size(); i++) frames.back().back()[f->params[i].name] = bound[i];
  Value result;
  try {
    f->body->ownScope = false;
    f->body->exec(*this);
  } catch (ReturnSignal &r) {
    result = r.v;
  } catch (...) {
    frames.pop_back();
    throw;
  }
  frames.pop_back();
  if (f->retType != "void") result = result.convertTo(f->retType);
  return result;
}

Value Runtime::callSystem(const string &name, vector<Expr *> &args) {
  if (name == "Done") throw DoneSignal();
  if (name == "ListAllVariables") {
    for (auto &kv : globals) cout << kv.first << "\n";
  } else if (name == "ListAllFunctions") {
    for (auto &kv : funcs) cout << kv.first << "()\n";
  } else if (name == "ListVariable") {
    string n = args[0]->eval(*this).sv;
    auto it = globalDecls.find(n);
    if (it != globalDecls.end()) {
      cout << it->second.first << " " << n;
      if (it->second.second->size >= 0) cout << "[ " << it->second.second->sizeText << " ]";
      cout << " ;\n";
    }
  } else if (name == "ListFunction") {
    string n = args[0]->eval(*this).sv;
    auto it = funcs.find(n);
    if (it != funcs.end()) cout << it->second->print();
  }
  return Value();
}

// ===================== Parser =====================

class Unit {
public:
  enum Kind { VARDEF, FUNCDEF, STATEMENT };
  Kind kind;
  string type;
  vector<Declarator> decls;
  FunctionDef *func;
  Stmt *stmt;
  Unit() : kind(STATEMENT), func(nullptr), stmt(nullptr) {}
};

class Parser {
public:
  Lexer lex;
  Runtime &rt;
  explicit Parser(Runtime &r) : rt(r) {}

  Unit parseUnit() {
    scopes.clear();
    pendingFunc.clear();
    Token t = lex.peek();
    Unit u;
    if (t.is("void") || t.isTypeSpec()) {
      lex.next();
      Token id = lex.next();
      if (id.type != Token::IDENT) throw OurCError::unexpected(id.line, id.text);
      Token p = lex.peek();
      if (t.is("void") || p.is("(")) {
        if (!p.is("(")) throw OurCError::unexpected(p.line, p.text);
        u.kind = Unit::FUNCDEF;
        u.func = parseFunction(t.text, id.text);
        return u;
      }
      u.kind = Unit::VARDEF;
      u.type = t.text;
      u.decls = restOfDeclarators(id.text);
      return u;
    }
    u.kind = Unit::STATEMENT;
    u.stmt = statement();
    return u;
  }

private:
  vector<set<string>> scopes;
  string pendingFunc;

  Token expect(const string &s) {
    Token t = lex.next();
    if (!t.is(s)) throw OurCError::unexpected(t.line, t.text);
    return t;
  }

  bool isDefined(const string &n) {
    for (auto &s : scopes)
      if (s.count(n)) return true;
    if (rt.globals.count(n) || rt.funcs.count(n)) return true;
    if (n == pendingFunc) return true;
    if (n == "cin" || n == "cout") return true;
    if (Runtime::isSystemFunction(n)) return true;
    return false;
  }

  void checkDefined(const Token &t) {
    if (!isDefined(t.text)) throw OurCError::undefined(t.line, t.text);
  }

  int parseArraySize(string &text) {
    Token c = lex.next();
    if (c.type != Token::CONSTANT) throw OurCError::unexpected(c.line, c.text);
    text = c.text;
    expect("]");
    return atoi(c.text.c_str());
  }

  vector<Declarator> restOfDeclarators(const string &firstName) {
    vector<Declarator> ds;
    string name = firstName;
    while (true) {
      int size = -1;
      string st;
      if (lex.peek().is("[")) {
        lex.next();
        size = parseArraySize(st);
      }
      ds.push_back(Declarator(name, size, st));
      Token t = lex.next();
      if (t.is(";")) break;
      if (!t.is(",")) throw OurCError::unexpected(t.line, t.text);
      Token id = lex.next();
      if (id.type != Token::IDENT) throw OurCError::unexpected(id.line, id.text);
      name = id.text;
    }
    return ds;
  }

  FunctionDef *parseFunction(const string &retType, const string &name) {
    FunctionDef *f = new FunctionDef();
    f->retType = retType;
    f->name = name;
    pendingFunc = name;
    expect("(");
    scopes.push_back(set<string>());
    Token t = lex.peek();
    if (t.is("void")) {
      lex.next();
      f->voidParam = true;
      expect(")");
    } else if (t.isTypeSpec()) {
      while (true) {
        Token ty = lex.next();
        if (!ty.isTypeSpec()) throw OurCError::unexpected(ty.line, ty.text);
        Param p;
        p.type = ty.text;
        p.isRef = false;
        p.size = -1;
        if (lex.peek().is("&")) { lex.next(); p.isRef = true; }
        Token id = lex.next();
        if (id.type != Token::IDENT) throw OurCError::unexpected(id.line, id.text);
        p.name = id.text;
        if (lex.peek().is("[")) {
          lex.next();
          p.size = parseArraySize(p.sizeText);
        }
        f->params.push_back(p);
        scopes.back().insert(p.name);
        Token sep = lex.next();
        if (sep.is(")")) break;
        if (!sep.is(",")) throw OurCError::unexpected(sep.line, sep.text);
      }
    } else {
      expect(")");
    }
    Token lb = lex.peek();
    if (!lb.is("{")) { lex.next(); throw OurCError::unexpected(lb.line, lb.text); }
    f->body = compound(false);
    scopes.pop_back();
    return f;
  }

  CompoundStmt *compound(bool newScope) {
    expect("{");
    if (newScope) scopes.push_back(set<string>());
    CompoundStmt *c = new CompoundStmt();
    while (true) {
      Token t = lex.peek();
      if (t.is("}")) { lex.next(); break; }
      if (t.isTypeSpec()) {
        lex.next();
        Token id = lex.next();
        if (id.type != Token::IDENT) throw OurCError::unexpected(id.line, id.text);
        vector<Declarator> ds = restOfDeclarators(id.text);
        for (auto &d : ds) scopes.back().insert(d.name);
        c->items.push_back(new DeclStmt(t.text, ds));
      } else {
        c->items.push_back(statement());
      }
    }
    if (newScope) scopes.pop_back();
    return c;
  }

  Stmt *statement() {
    Token t = lex.peek();
    if (t.is(";")) { lex.next(); return new EmptyStmt(); }
    if (t.is("return")) {
      lex.next();
      Expr *e = nullptr;
      if (!lex.peek().is(";")) e = expression();
      expect(";");
      return new ReturnStmt(e);
    }
    if (t.is("{")) {
      if (scopes.empty()) {
        scopes.push_back(set<string>());
        CompoundStmt *c = compound(false);
        scopes.pop_back();
        return c;
      }
      return compound(true);
    }
    if (t.is("if")) {
      lex.next();
      expect("(");
      Expr *c = expression();
      expect(")");
      Stmt *th = statement();
      Stmt *el = nullptr;
      if (lex.peek().is("else")) {
        lex.next();
        el = statement();
      }
      return new IfStmt(c, th, el);
    }
    if (t.is("while")) {
      lex.next();
      expect("(");
      Expr *c = expression();
      expect(")");
      return new WhileStmt(c, statement());
    }
    if (t.is("do")) {
      lex.next();
      Stmt *b = statement();
      expect("while");
      expect("(");
      Expr *c = expression();
      expect(")");
      expect(";");
      return new DoWhileStmt(b, c);
    }
    Expr *e = expression();
    expect(";");
    return new ExprStmt(e);
  }

  Expr *expression() {
    vector<Expr *> list;
    list.push_back(basicExpression());
    while (lex.peek().is(",")) {
      lex.next();
      list.push_back(basicExpression());
    }
    if (list.size() == 1) return list[0];
    return new CommaExpr(list);
  }

  static bool isAssignOp(const Token &t) {
    return t.is("=") || t.is("+=") || t.is("-=") || t.is("*=") || t.is("/=") || t.is("%=");
  }

  static int precedence(const Token &t) {
    if (t.type != Token::OP) return -1;
    const string &s = t.text;
    if (s == "||") return 1;
    if (s == "&&") return 2;
    if (s == "|") return 3;
    if (s == "^") return 4;
    if (s == "&") return 5;
    if (s == "==" || s == "!=") return 6;
    if (s == "<" || s == ">" || s == "<=" || s == ">=") return 7;
    if (s == "<<" || s == ">>") return 8;
    if (s == "+" || s == "-") return 9;
    if (s == "*" || s == "/" || s == "%") return 10;
    return -1;
  }

  Expr *identifierPrimary(const Token &id, bool allowPostfix) {
    Token p = lex.peek();
    if (p.is("(")) {
      checkDefined(id);
      lex.next();
      vector<Expr *> args;
      if (!lex.peek().is(")")) {
        args.push_back(basicExpression());
        while (lex.peek().is(",")) {
          lex.next();
          args.push_back(basicExpression());
        }
      }
      expect(")");
      CallExpr *c = new CallExpr(id.text, args);
      c->line = id.line;
      return c;
    }
    checkDefined(id);
    Expr *e;
    if (p.is("[")) {
      lex.next();
      Expr *idx = expression();
      expect("]");
      e = new IndexExpr(id.text, idx);
    } else {
      e = new IdentExpr(id.text);
    }
    e->line = id.line;
    if (allowPostfix) {
      Token q = lex.peek();
      if (q.is("++") || q.is("--")) {
        lex.next();
        e = new IncDecExpr(q.text, e, false);
      }
    }
    return e;
  }

  Expr *basicExpression() {
    Token t = lex.peek();
    if (t.type == Token::IDENT) {
      lex.next();
      Token p = lex.peek();
      if (p.is("(")) {
        Expr *call = identifierPrimary(t, false);
        return romce(call);
      }
      checkDefined(t);
      Expr *target;
      if (p.is("[")) {
        lex.next();
        Expr *idx = expression();
        expect("]");
        target = new IndexExpr(t.text, idx);
      } else {
        target = new IdentExpr(t.text);
      }
      target->line = t.line;
      Token q = lex.peek();
      if (isAssignOp(q)) {
        lex.next();
        Expr *rhs = basicExpression();
        return new AssignExpr(q.text, target, rhs);
      }
      if (q.is("++") || q.is("--")) {
        lex.next();
        target = new IncDecExpr(q.text, target, false);
      }
      return romce(target);
    }
    return romce(nullptr);
  }

  Expr *romce(Expr *left) {
    Expr *e = binary(1, left);
    if (lex.peek().is("?")) {
      lex.next();
      Expr *a = basicExpression();
      expect(":");
      Expr *b = basicExpression();
      return new CondExpr(e, a, b);
    }
    return e;
  }

  Expr *binary(int minPrec, Expr *left) {
    if (!left) left = unary();
    while (true) {
      Token t = lex.peek();
      int p = precedence(t);
      if (p < minPrec) return left;
      lex.next();
      Expr *right = binary(p + 1, nullptr);
      left = new BinaryExpr(t.text, left, right);
    }
  }

  Expr *unary() {
    Token t = lex.next();
    if (t.is("+") || t.is("-") || t.is("!")) {
      Expr *inner = signedUnary();
      return new UnaryExpr(t.text, inner);
    }
    if (t.is("++") || t.is("--")) {
      Token id = lex.next();
      if (id.type != Token::IDENT) throw OurCError::unexpected(id.line, id.text);
      checkDefined(id);
      Expr *target;
      if (lex.peek().is("[")) {
        lex.next();
        Expr *idx = expression();
        expect("]");
        target = new IndexExpr(id.text, idx);
      } else target = new IdentExpr(id.text);
      return new IncDecExpr(t.text, target, true);
    }
    return primary(t, true);
  }

  Expr *signedUnary() {
    Token t = lex.next();
    if (t.is("+") || t.is("-") || t.is("!")) return new UnaryExpr(t.text, signedUnary());
    return primary(t, false);
  }

  Expr *primary(const Token &t, bool allowPostfix) {
    if (t.type == Token::IDENT) return identifierPrimary(t, allowPostfix);
    if (t.type == Token::CONSTANT) return new ConstExpr(t.text);
    if (t.is("(")) {
      Expr *e = expression();
      expect(")");
      return new ParenExpr(e);
    }
    throw OurCError::unexpected(t.line, t.text);
  }
};

// ===================== Interpreter =====================

class Interpreter {
public:
  Interpreter() : parser(rt) {}

  void run() {
    string first;
    getline(cin, first);
    cout << "Our-C running ..." << endl;
    while (true) {
      cout << "> ";
      try {
        Unit u = parser.parseUnit();
        parser.lex.finishUnit();
        handle(u);
      } catch (OurCError &e) {
        cout << e.msg << endl;
        parser.lex.recoverFromError(e.line);
      } catch (DoneSignal &) {
        break;
      } catch (EofSignal &) {
        break;
      }
    }
    cout << "Our-C exited ..." << endl;
  }

private:
  Runtime rt;
  Parser parser;

  void handle(Unit &u) {
    if (u.kind == Unit::VARDEF) {
      for (auto &d : u.decls) {
        bool existed = rt.globals.count(d.name) > 0;
        rt.globals[d.name] = new Variable(u.type, d.size);
        rt.globalDecls[d.name] = make_pair(u.type, new Declarator(d));
        cout << (existed ? "New definition of " : "Definition of ") << d.name << " entered ..." << endl;
      }
      return;
    }
    if (u.kind == Unit::FUNCDEF) {
      bool existed = rt.funcs.count(u.func->name) > 0;
      rt.funcs[u.func->name] = u.func;
      cout << (existed ? "New definition of " : "Definition of ") << u.func->name << "() entered ..." << endl;
      return;
    }
    try {
      if (rt.executing) u.stmt->exec(rt);
      else execSystemOnly(u.stmt);
    } catch (RuntimeError &) {
    }
    cout << "Statement executed ..." << endl;
  }

  void execSystemOnly(Stmt *s) {
    ExprStmt *es = dynamic_cast<ExprStmt *>(s);
    if (!es) return;
    CallExpr *c = dynamic_cast<CallExpr *>(es->expr);
    if (c && Runtime::isSystemFunction(c->name)) c->eval(rt);
  }
};

int main() {
  Interpreter interp;
  interp.run();
  return 0;
}

#endif
