#ifndef PROJECT
#define PROJECT 4
#endif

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
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

enum class Kind { End, Word, Number, String, Character, Symbol, Bad };
struct Token {
    Kind kind;
    string text;
    int line;
};

class Lexer {
public:
    static vector<Token> scan(const string& source, bool calculator) {
        vector<Token> tokens;
        size_t i = 0;
        int line = 1;
        auto digit = [](char c) { return isdigit(static_cast<unsigned char>(c)) != 0; };
        auto alpha = [](char c) { return isalpha(static_cast<unsigned char>(c)) != 0; };
        while (i < source.size()) {
            size_t begin = i;
            char c = source[i++];
            if (isspace(static_cast<unsigned char>(c))) {
                if (c == '\n') ++line;
                continue;
            }
            if (c == '/' && i < source.size() && source[i] == '/') {
                while (i < source.size() && source[i] != '\n') ++i;
                continue;
            }
            Kind kind = Kind::Bad;
            if (alpha(c)) {
                while (i < source.size() && (alpha(source[i]) || digit(source[i]) || source[i] == '_')) ++i;
                kind = Kind::Word;
            } else if (digit(c) || (c == '.' && i < source.size() && digit(source[i]))) {
                while (i < source.size() && digit(source[i])) ++i;
                if (c != '.' && i < source.size() && source[i] == '.') {
                    ++i;
                    while (i < source.size() && digit(source[i])) ++i;
                }
                kind = Kind::Number;
            } else if (!calculator && (c == '\'' || c == '"')) {
                while (i < source.size() && source[i] != '\n' && source[i] != c) {
                    if (source[i] == '\\' && i + 1 < source.size() && source[i + 1] != '\n') ++i;
                    ++i;
                }
                if (i < source.size() && source[i] == c) {
                    ++i;
                    kind = c == '"' ? Kind::String : Kind::Character;
                }
            } else {
                static const set<string> cPairs = {
                    "++", "--", "+=", "-=", "*=", "/=", "%=", "<=", ">=", "==",
                    "!=", "&&", "||", "<<", ">>"
                };
                static const set<string> calcPairs = {":=", "<=", ">=", "<>"};
                if (i < source.size() && (calculator ? calcPairs : cPairs).count(source.substr(begin, 2))) {
                    ++i;
                    kind = Kind::Symbol;
                } else if ((calculator ? string("+-*/=<>();") : string("+-*/%=<>();[]{}?:,|&^!")).find(c) != string::npos) {
                    kind = Kind::Symbol;
                }
            }
            tokens.push_back({kind, source.substr(begin, i - begin), line});
        }
        tokens.push_back({Kind::End, "", line});
        return tokens;
    }
};

enum class ErrorKind { Unexpected, Undefined, Unrecognized, Runtime };
struct Error {
    ErrorKind kind;
    Token token;
};

class TokenReader {
protected:
    vector<Token> tokens;
    size_t pos = 0;

    explicit TokenReader(vector<Token> t) : tokens(move(t)) {}
    const Token& peek(size_t offset = 0) const {
        return tokens[min(pos + offset, tokens.size() - 1)];
    }
    bool at(const string& s) const { return peek().text == s; }
    bool ended() const { return peek().kind == Kind::End; }
    Token take() {
        Token t = peek();
        if (!ended()) ++pos;
        return t;
    }
    [[noreturn]] static void reject(const Token& t) {
        throw Error{t.kind == Kind::Bad ? ErrorKind::Unrecognized : ErrorKind::Unexpected, t};
    }
    bool eat(const string& s) {
        if (!at(s)) return false;
        take();
        return true;
    }
    void require(const string& s) {
        if (!eat(s)) reject(peek());
    }
    void recover(int line) {
        while (!ended() && peek().line <= line) ++pos;
    }
};

class Calculator : private TokenReader {
    struct Num {
        double value;
        bool decimal;
    };
    map<string, Num> vars;
    vector<Token> unknown;

    Num factor() {
        if (eat("(")) {
            Num n = expression();
            require(")");
            return n;
        }
        if (peek().kind == Kind::Word) {
            Token t = take();
            auto it = vars.find(t.text);
            if (it != vars.end()) return it->second;
            unknown.push_back(t);
            return {1, false};
        }
        int sign = eat("-") ? -1 : (eat("+"), 1);
        if (peek().kind != Kind::Number) reject(peek());
        string text = take().text;
        return {sign * strtod(text.c_str(), nullptr), text.find('.') != string::npos};
    }

    Num term() {
        Num n = factor();
        while (at("*") || at("/")) {
            Token op = take();
            Num rhs = factor();
            n.decimal = n.decimal || rhs.decimal;
            if (op.text == "*") n.value *= rhs.value;
            else {
                if (rhs.value == 0) throw Error{ErrorKind::Runtime, peek()};
                n.value /= rhs.value;
                if (!n.decimal) n.value = trunc(n.value);
            }
        }
        return n;
    }

    Num expression() {
        Num n = term();
        while (at("+") || at("-")) {
            string op = take().text;
            Num rhs = term();
            n.decimal = n.decimal || rhs.decimal;
            n.value += op == "+" ? rhs.value : -rhs.value;
        }
        return n;
    }

    static string format(Num n) {
        ostringstream out;
        out << fixed << setprecision(n.decimal ? 3 : 0) << n.value;
        return out.str();
    }

    string command() {
        unknown.clear();
        string name;
        if (peek().kind == Kind::Word && peek(1).text == ":=") {
            name = take().text;
            take();
        }
        Num n = expression();
        string op;
        Num rhs{};
        if (name.empty() && (at("=") || at("<>") || at("<") || at(">") || at("<=") || at(">="))) {
            op = take().text;
            rhs = expression();
        }
        if (!at(";")) reject(peek());
        if (!unknown.empty()) throw Error{ErrorKind::Undefined, unknown.front()};
        take();
        if (!name.empty()) vars[name] = n;
        if (op.empty()) return format(n);
        double diff = n.value - rhs.value;
        constexpr double epsilon = 0.0001;
        bool equal = abs(diff) <= epsilon;
        bool result = op == "=" ? equal : op == "<>" ? !equal :
                      op == "<" ? diff < -epsilon : op == ">" ? diff > epsilon :
                      op == "<=" ? diff <= epsilon : diff >= -epsilon;
        return result ? "true" : "false";
    }

public:
    explicit Calculator(const string& source) : TokenReader(Lexer::scan(source, true)) {}

    void run() {
        cout << "Program starts...\n";
        while (!ended() && !at("quit")) {
            try {
                string result = command();
                cout << "> " << result << '\n';
            } catch (const Error& e) {
                if (e.token.kind == Kind::End && e.kind != ErrorKind::Runtime) break;
                cout << "> ";
                switch (e.kind) {
                    case ErrorKind::Unexpected: cout << "Unexpected token : '" << e.token.text << "'"; break;
                    case ErrorKind::Undefined: cout << "Undefined identifier : '" << e.token.text << "'"; break;
                    case ErrorKind::Unrecognized: cout << "Unrecognized token with first char : '" << e.token.text[0] << "'"; break;
                    case ErrorKind::Runtime: cout << "ERROR"; break;
                }
                cout << '\n';
                recover(e.token.line);
            }
        }
        cout << "> Program exits...\n";
    }
};

enum class Type { Void, Int, Float, Bool, Char, String, Out, In };

struct Value {
    Type type = Type::Void;
    double number = 0;
    string text;

    static Value num(Type type, double n) {
        Value v;
        v.type = type;
        v.number = n;
        return v;
    }
    static Value str(string s) {
        Value v = num(Type::String, 0);
        v.text = move(s);
        return v;
    }
    int integer() const {
        if (isfinite(number) && number >= -2147483648.0 && number <= 2147483647.0)
            return static_cast<int>(number);
        return 0;
    }
    bool truth() const { return type == Type::String ? !text.empty() : number != 0; }
    string display() const {
        if (type == Type::String) return text;
        if (type == Type::Char) return string(1, static_cast<char>(integer()));
        if (type == Type::Bool) return truth() ? "true" : "false";
        if (type == Type::Void) return "";
        ostringstream out;
        if (type == Type::Float) out << number;
        else out << integer();
        return out.str();
    }
    Value converted(Type target) const {
        if (target == Type::String) return str(display());
        if (target == Type::Bool) return num(target, truth());
        if (target == Type::Int || target == Type::Char) return num(target, integer());
        return num(target, number);
    }
};

struct Decl {
    Type type = Type::Void;
    string typeName, name, sizeText;
    int size = 0;
    bool reference = false;
};

struct Expr {
    enum Tag { Literal, Name, Index, Call, Unary, Post, Binary, Conditional } tag;
    string op;
    Value value;
    vector<shared_ptr<Expr>> args;
    bool grouped = false;
    Expr(Tag t, string op, vector<shared_ptr<Expr>> args = {})
        : tag(t), op(move(op)), args(move(args)) {}
};
using E = shared_ptr<Expr>;

struct Stmt {
    enum Tag { Empty, Expression, Block, Declare, If, While, Do, Return } tag;
    E expr;
    vector<shared_ptr<Stmt>> children;
    vector<Decl> declarations;
    explicit Stmt(Tag t) : tag(t) {}
};
using S = shared_ptr<Stmt>;

struct Function {
    Decl signature;
    vector<Decl> params;
    S body;
    vector<Token> definition;
};

class Parser : private TokenReader {
    static constexpr int Assignment = 2;
    static constexpr int Conditional = 3;
    vector<set<string>> localNames;
    set<string> globals;
    map<string, Function> functions;
    size_t elseLookahead = 0;
    bool nextTokenBuffered = false;

    static Type typeOf(const string& s) {
        if (s == "int") return Type::Int;
        if (s == "float") return Type::Float;
        if (s == "bool") return Type::Bool;
        if (s == "char") return Type::Char;
        if (s == "string") return Type::String;
        return Type::Void;
    }
    static bool isType(const Token& t) { return t.text == "void" || typeOf(t.text) != Type::Void; }
    static bool isReserved(const string& s) {
        static const set<string> reserved = {
            "int", "float", "bool", "char", "string", "void", "true", "false",
            "if", "else", "while", "do", "return"
        };
        return reserved.count(s) != 0;
    }
    Token identifier() {
        if (peek().kind != Kind::Word || isReserved(peek().text)) reject(peek());
        return take();
    }
    bool known(const string& name) const {
        static const set<string> builtins = {
            "Done", "cin", "cout", "ListAllVariables", "ListAllFunctions", "ListVariable", "ListFunction"
        };
        if (builtins.count(name) || globals.count(name) || functions.count(name)) return true;
        for (auto scope = localNames.rbegin(); scope != localNames.rend(); ++scope)
            if (scope->count(name)) return true;
        return false;
    }
    static int binding(const string& op) {
        if (op == ",") return 1;
        if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=") return Assignment;
        if (op == "?") return Conditional;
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
    static string decode(const string& raw) {
        string value;
        for (size_t i = 1; i + 1 < raw.size(); ++i) {
            char c = raw[i];
            if (c == '\\' && i + 2 < raw.size()) {
                c = raw[++i];
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
                else if (c == 'r') c = '\r';
                else if (c == '0') c = '\0';
            }
            value += c;
        }
        return value;
    }
    static bool canAssign(const E& e) {
        return !e->grouped && (e->tag == Expr::Name || e->tag == Expr::Index);
    }

    E primary() {
        if (eat("(")) {
            E result = expression();
            require(")");
            result->grouped = true;
            return result;
        }
        Token t = peek();
        if (t.kind == Kind::Number || t.kind == Kind::String || t.kind == Kind::Character ||
            t.text == "true" || t.text == "false") {
            take();
            E result = make_shared<Expr>(Expr::Literal, t.text);
            if (t.kind == Kind::Number)
                result->value = Value::num(t.text.find('.') == string::npos ? Type::Int : Type::Float, strtod(t.text.c_str(), nullptr));
            else if (t.kind == Kind::String) result->value = Value::str(decode(t.text));
            else if (t.kind == Kind::Character) {
                string data = decode(t.text);
                result->value = Value::num(Type::Char, data.empty() ? 0 : data[0]);
            } else result->value = Value::num(Type::Bool, t.text == "true");
            return result;
        }
        t = identifier();
        if (!known(t.text)) throw Error{ErrorKind::Undefined, t};
        if (eat("(")) {
            vector<E> args;
            if (!at(")")) {
                do { args.push_back(expression(Assignment)); } while (eat(","));
            }
            require(")");
            return make_shared<Expr>(Expr::Call, t.text, move(args));
        }
        if (eat("[")) {
            E index = expression();
            require("]");
            return make_shared<Expr>(Expr::Index, t.text, vector<E>{index});
        }
        return make_shared<Expr>(Expr::Name, t.text);
    }

    E unary(bool allowInc = true) {
        if (at("+") || at("-") || at("!")) {
            string op = take().text;
            return make_shared<Expr>(Expr::Unary, op, vector<E>{unary(false)});
        }
        if (allowInc && (at("++") || at("--"))) {
            string op = take().text;
            Token target = identifier();
            if (!known(target.text)) throw Error{ErrorKind::Undefined, target};
            E arg = make_shared<Expr>(Expr::Name, target.text);
            if (eat("[")) {
                E index = expression();
                require("]");
                arg = make_shared<Expr>(Expr::Index, target.text, vector<E>{index});
            }
            return make_shared<Expr>(Expr::Unary, op, vector<E>{arg});
        }
        E e = primary();
        if (allowInc && canAssign(e) && (at("++") || at("--")))
            e = make_shared<Expr>(Expr::Post, take().text, vector<E>{e});
        return e;
    }

    E expression(int minBinding = 1) {
        E left = unary();
        for (;;) {
            int current = binding(peek().text);
            if (current < minBinding || (current == Assignment && !canAssign(left))) break;
            string op = take().text;
            if (current == Conditional) {
                E yes = expression(Assignment);
                require(":");
                E no = expression(Assignment);
                left = make_shared<Expr>(Expr::Conditional, op, vector<E>{left, yes, no});
            } else {
                E right = expression(current + (current == Assignment ? 0 : 1));
                left = make_shared<Expr>(Expr::Binary, op, vector<E>{left, right});
            }
        }
        return left;
    }

    Decl declaration(Token type, Token name, bool reference = false) {
        Decl d{typeOf(type.text), type.text, name.text, "", 0, reference};
        if (eat("[")) {
            if (peek().kind != Kind::Number && peek().kind != Kind::Character &&
                peek().kind != Kind::String && !at("true") && !at("false")) reject(peek());
            d.sizeText = take().text;
            d.size = static_cast<int>(min(100000.0, max(0.0, strtod(d.sizeText.c_str(), nullptr))));
            require("]");
        }
        return d;
    }

    vector<Decl> declarationList(Token type, Token first) {
        vector<Decl> list{declaration(type, first)};
        while (eat(",")) list.push_back(declaration(type, identifier()));
        require(";");
        return list;
    }

    Function function(Token type, Token name, size_t start) {
        Function f;
        f.signature = {typeOf(type.text), type.text, name.text, "", 0, false};
        localNames.emplace_back();
        localNames.back().insert(name.text);
        if (!eat("void") && !at(")")) {
            do {
                if (!isType(peek()) || at("void")) reject(peek());
                Token paramType = take();
                bool ref = eat("&");
                Decl d = declaration(paramType, identifier(), ref);
                localNames.back().insert(d.name);
                f.params.push_back(move(d));
            } while (eat(","));
        }
        require(")");
        if (!at("{")) reject(peek());
        f.body = statement();
        localNames.pop_back();
        f.definition.assign(tokens.begin() + start, tokens.begin() + pos);
        return f;
    }

    S statement() {
        if (eat(";")) return make_shared<Stmt>(Stmt::Empty);
        if (eat("{")) {
            auto block = make_shared<Stmt>(Stmt::Block);
            localNames.emplace_back();
            while (!eat("}")) {
                if (isType(peek()) && !at("void")) {
                    Token type = take();
                    auto decl = make_shared<Stmt>(Stmt::Declare);
                    decl->declarations = declarationList(type, identifier());
                    for (const Decl& d : decl->declarations) localNames.back().insert(d.name);
                    block->children.push_back(move(decl));
                } else block->children.push_back(statement());
            }
            localNames.pop_back();
            return block;
        }
        if (at("if") || at("while")) {
            bool isIf = take().text == "if";
            auto result = make_shared<Stmt>(isIf ? Stmt::If : Stmt::While);
            require("(");
            result->expr = expression();
            require(")");
            result->children.push_back(statement());
            if (isIf) {
                if (eat("else")) result->children.push_back(statement());
                else elseLookahead = pos;
            }
            return result;
        }
        if (eat("do")) {
            auto result = make_shared<Stmt>(Stmt::Do);
            result->children.push_back(statement());
            require("while");
            require("(");
            result->expr = expression();
            require(")");
            require(";");
            return result;
        }
        if (eat("return")) {
            auto result = make_shared<Stmt>(Stmt::Return);
            if (!at(";")) result->expr = expression();
            require(";");
            return result;
        }
        auto result = make_shared<Stmt>(Stmt::Expression);
        result->expr = expression();
        require(";");
        return result;
    }

public:
    explicit Parser(vector<Token> t) : TokenReader(move(t)) {}
    const map<string, Function>& definitions() const { return functions; }
    bool more() const { return !ended(); }
    int line() const { return peek().line; }
    int lastLine() const { return pos ? tokens[pos - 1].line : 0; }
    bool buffered() const { return nextTokenBuffered; }
    void reset(int line) {
        localNames.clear();
        recover(line);
        nextTokenBuffered = false;
    }
    struct Command {
        vector<Decl> declarations;
        string functionName;
        bool newFunction = false;
        S stmt;
    };
    Command command() {
        Command result;
        size_t start = pos;
        elseLookahead = tokens.size();
        if (isType(peek())) {
            Token type = take();
            Token name = identifier();
            if (eat("(")) {
                Function f = function(type, name, start);
                result.functionName = name.text;
                result.newFunction = functions.count(name.text) == 0;
                functions[name.text] = move(f);
            } else {
                if (type.text == "void") reject(peek());
                result.declarations = declarationList(type, name);
                for (const Decl& d : result.declarations) globals.insert(d.name);
            }
        } else result.stmt = statement();
        nextTokenBuffered = elseLookahead == pos;
        return result;
    }
};

class OurC {
    struct Variable {
        Decl declaration;
        shared_ptr<vector<Value>> data;
        size_t offset = 0;
        Value& value(size_t index = 0) const { return (*data)[min(offset + index, data->size() - 1)]; }
    };
    struct ReturnValue { Value value; };
    struct Stop {};
    using Scope = map<string, Variable>;
    Parser parser;
    int project;
    Scope globals;
    vector<vector<Scope>> frames;
    int operations = 0;
    Variable dummy;

    static Variable variable(const Decl& d) {
        return {d, make_shared<vector<Value>>(max(1, d.size), Value::num(d.type, 0)), 0};
    }
    Variable lookup(const string& name) {
        if (!frames.empty()) {
            for (auto scope = frames.back().rbegin(); scope != frames.back().rend(); ++scope) {
                auto it = scope->find(name);
                if (it != scope->end()) return it->second;
            }
        }
        auto it = globals.find(name);
        return it == globals.end() ? dummy : it->second;
    }
    Variable lvalue(const E& e) {
        Variable v = lookup(e->op);
        if (e->tag == Expr::Index) {
            int index = eval(e->args[0]).integer();
            if (index >= 0 && static_cast<size_t>(index) < v.data->size() - v.offset) v.offset += index;
            else return dummy;
        }
        return v;
    }

    static Value binary(const string& op, const Value& a, const Value& b) {
        double lhs = a.number;
        double rhs = b.number;
        int x = a.integer(), y = b.integer();
        Type type = a.type == Type::Float || b.type == Type::Float ? Type::Float : Type::Int;
        if (op == "+" && (a.type == Type::String || b.type == Type::String))
            return Value::str(a.display() + b.display());
        if (op == "+" || op == "-" || op == "*") {
            double result = op == "+" ? lhs + rhs : op == "-" ? lhs - rhs : lhs * rhs;
            if (type == Type::Int) result = static_cast<int32_t>(static_cast<int64_t>(result));
            return Value::num(type, result);
        }
        if (op == "/") {
            double result = rhs == 0 ? 0 : lhs / rhs;
            return Value::num(type, type == Type::Int ? trunc(result) : result);
        }
        if (op == "%") return Value::num(Type::Int, y == 0 ? 0 : static_cast<int64_t>(x) % y);
        if (op == "&" || op == "|" || op == "^")
            return Value::num(Type::Int, op == "&" ? x & y : op == "|" ? x | y : x ^ y);
        if (op == "<<" || op == ">>") {
            int shift = y & 31;
            return Value::num(Type::Int, op == "<<" ? static_cast<int32_t>(static_cast<uint32_t>(x) << shift) : x >> shift);
        }
        int compare = a.type == Type::String || b.type == Type::String ? a.display().compare(b.display()) :
                      lhs < rhs ? -1 : lhs > rhs ? 1 : 0;
        return Value::num(Type::Bool, op == "==" ? compare == 0 : op == "!=" ? compare != 0 :
                          op == "<" ? compare < 0 : op == ">" ? compare > 0 :
                          op == "<=" ? compare <= 0 : compare >= 0);
    }

    static void printTokens(const vector<Token>& tokens, size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) {
            const string& s = tokens[i].text;
            if (i > begin) {
                const string& previous = tokens[i - 1].text;
                if (s != "," && s != "[" && !(s == ")" && previous == "(") &&
                    !(s == "(" && tokens[i - 1].kind == Kind::Word && previous != "if" &&
                      previous != "while" && previous != "return")) cout << ' ';
            }
            cout << s;
        }
    }

    static void printStatement(const vector<Token>& tokens, size_t& pos, size_t indent, bool prefix = true) {
        if (prefix) cout << string(indent, ' ');
        const string& kind = tokens[pos].text;
        auto body = [&] {
            if (tokens[pos].text == "{") {
                cout << ' ';
                printStatement(tokens, pos, indent, false);
            } else {
                cout << '\n';
                printStatement(tokens, pos, indent + 2);
            }
        };
        if (kind == "{") {
            cout << "{\n";
            ++pos;
            while (tokens[pos].text != "}") printStatement(tokens, pos, indent + 2);
            ++pos;
            cout << string(indent, ' ') << "}\n";
        } else if (kind == "if" || kind == "while") {
            size_t begin = pos++;
            int depth = 0;
            do {
                const string& token = tokens[pos++].text;
                if (token == "(") ++depth;
                else if (token == ")") --depth;
            } while (depth);
            printTokens(tokens, begin, pos);
            body();
            if (kind == "if" && pos < tokens.size() && tokens[pos].text == "else") {
                ++pos;
                cout << string(indent, ' ') << "else";
                body();
            }
        } else {
            if (kind == "do") {
                ++pos;
                cout << "do";
                body();
                cout << string(indent, ' ');
            }
            size_t begin = pos;
            while (tokens[pos++].text != ";") {}
            printTokens(tokens, begin, pos);
            cout << '\n';
        }
    }

    static void printFunction(const Function& f) {
        size_t body = 0;
        while (f.definition[body].text != "{") ++body;
        printTokens(f.definition, 0, body);
        cout << ' ';
        printStatement(f.definition, body, 0, false);
    }

    bool builtin(const string& name, const vector<E>& args) {
        if (name == "ListAllVariables") {
            for (const auto& entry : globals) cout << entry.first << '\n';
        } else if (name == "ListAllFunctions") {
            for (const auto& entry : parser.definitions()) cout << entry.first << "()\n";
        } else if (name == "ListVariable") {
            if (args.empty()) return true;
            auto it = globals.find(eval(args[0]).display());
            if (it != globals.end()) {
                const Decl& d = it->second.declaration;
                cout << d.typeName << ' ' << d.name;
                if (!d.sizeText.empty()) cout << "[ " << d.sizeText << " ]";
                cout << " ;\n";
            }
        } else if (name == "ListFunction") {
            if (args.empty()) return true;
            auto it = parser.definitions().find(eval(args[0]).display());
            if (it != parser.definitions().end()) printFunction(it->second);
        } else return false;
        return true;
    }

    Value call(const E& e) {
        if (e->op == "Done" && e->args.empty()) throw Stop{};
        if (builtin(e->op, e->args)) return {};
        auto it = parser.definitions().find(e->op);
        if (project == 2 || it == parser.definitions().end() || frames.size() > 200) return {};
        const Function& f = it->second;
        Scope bindings;
        for (size_t i = 0; i < f.params.size(); ++i) {
            const Decl& param = f.params[i];
            Variable v = variable(param);
            if (i < e->args.size()) {
                if ((param.reference || !param.sizeText.empty()) &&
                    (e->args[i]->tag == Expr::Name || e->args[i]->tag == Expr::Index)) v = lvalue(e->args[i]);
                else v.value() = eval(e->args[i]).converted(param.type);
            }
            bindings[param.name] = move(v);
        }
        frames.push_back({move(bindings)});
        Value result;
        try {
            execute(f.body);
        } catch (const ReturnValue& r) {
            result = r.value;
        } catch (...) {
            frames.pop_back();
            throw;
        }
        frames.pop_back();
        return result.converted(f.signature.type);
    }

    Value eval(const E& e) {
        if (!e) return {};
        const auto& args = e->args;
        const string& op = e->op;
        switch (e->tag) {
            case Expr::Literal: return e->value;
            case Expr::Name:
                if (op == "cout") return Value::num(Type::Out, 0);
                if (op == "cin") return Value::num(Type::In, 0);
                return lookup(op).value();
            case Expr::Index: return lvalue(e).value();
            case Expr::Call: return call(e);
            case Expr::Conditional: return eval(eval(args[0]).truth() ? args[1] : args[2]);
            case Expr::Unary:
            case Expr::Post:
                if (op == "++" || op == "--") {
                    Variable v = lvalue(args[0]);
                    Value old = v.value();
                    v.value().number += op == "++" ? 1 : -1;
                    return e->tag == Expr::Post ? old : v.value();
                } else {
                    Value v = eval(args[0]);
                    if (op == "!") return Value::num(Type::Bool, !v.truth());
                    if (op == "-") v.number = -v.number;
                    return v;
                }
            case Expr::Binary:
                if (op == "=" || (op.size() == 2 && op[1] == '=' && string("+-*/%").find(op[0]) != string::npos)) {
                    Variable v = lvalue(args[0]);
                    Value rhs = eval(args[1]);
                    Value old = v.value();
                    v.value() = (op == "=" ? rhs : binary(op.substr(0, 1), old, rhs)).converted(old.type);
                    return v.value();
                } else {
                    Value a = eval(args[0]);
                    if (op == "&&") return Value::num(Type::Bool, a.truth() && eval(args[1]).truth());
                    if (op == "||") return Value::num(Type::Bool, a.truth() || eval(args[1]).truth());
                    if (op == ">>" && a.type == Type::In) return a;
                    Value b = eval(args[1]);
                    if (op == "<<" && a.type == Type::Out) {
                        cout << b.display();
                        return a;
                    }
                    return op == "," ? b : binary(op, a, b);
                }
        }
        return {};
    }

    void execute(const S& s) {
        if (++operations > 1000000) throw runtime_error("execution limit");
        switch (s->tag) {
            case Stmt::Empty: break;
            case Stmt::Expression: eval(s->expr); break;
            case Stmt::Declare:
                for (const Decl& d : s->declarations) frames.back().back()[d.name] = variable(d);
                break;
            case Stmt::Block:
                frames.back().emplace_back();
                try {
                    for (const S& child : s->children) execute(child);
                } catch (...) {
                    frames.back().pop_back();
                    throw;
                }

                frames.back().pop_back();
                break;
            case Stmt::If:
                if (eval(s->expr).truth()) execute(s->children[0]);
                else if (s->children.size() > 1) execute(s->children[1]);
                break;
            case Stmt::While:
                while (eval(s->expr).truth()) execute(s->children[0]);
                break;
            case Stmt::Do:
                do { execute(s->children[0]); } while (eval(s->expr).truth());
                break;
            case Stmt::Return: throw ReturnValue{eval(s->expr)};
        }
    }

public:
    OurC(vector<Token> tokens, int project)
        : parser(move(tokens)), project(project), dummy(variable(Decl{})) {}
    void run() {
        cout << "Our-C running ...\n";
        int previous = 0;
        while (parser.more()) {
            int first = parser.line();
            int start = parser.buffered() ? first : min(first, previous + 1);
            try {
                Parser::Command c = parser.command();
                previous = parser.lastLine();
                if (!c.functionName.empty()) {
                    cout << "> " << (c.newFunction ? "Definition" : "New definition") << " of " << c.functionName << "() entered ...\n";
                } else if (!c.declarations.empty()) {
                    cout << "> ";
                    for (const Decl& d : c.declarations) {
                        cout << (globals.count(d.name) ? "New definition" : "Definition") << " of " << d.name << " entered ...\n";
                        globals[d.name] = variable(d);
                    }
                } else {
                    if (c.stmt->tag == Stmt::Expression && c.stmt->expr->tag == Expr::Call &&
                        c.stmt->expr->op == "Done" && c.stmt->expr->args.empty() &&
                        !c.stmt->expr->grouped) break;
                    cout << "> ";
                    operations = 0;
                    frames.push_back({Scope{}});
                    try {
                        if (project != 2) execute(c.stmt);
                        else if (c.stmt->tag == Stmt::Expression && c.stmt->expr->tag == Expr::Call)
                            builtin(c.stmt->expr->op, c.stmt->expr->args);
                    } catch (const Stop&) {
                        break;
                    } catch (const ReturnValue&) {
                    } catch (const runtime_error&) {
                    }
                    frames.pop_back();
                    cout << "Statement executed ...\n";
                }
            } catch (const Error& e) {
                if (e.token.kind == Kind::End) break;
                cout << "> Line " << e.token.line - start + 1 << " : ";
                if (e.kind == ErrorKind::Undefined) cout << "undefined identifier";
                else if (e.kind == ErrorKind::Unexpected) cout << "unexpected token";
                else cout << "unrecognized token with first char";
                if (project == 2) cout << " :";
                cout << " '" << (e.kind == ErrorKind::Unrecognized ? e.token.text.substr(0, 1) : e.token.text) << "'\n";
                parser.reset(e.token.line);
                previous = e.token.line;
            }
        }
        cout << "> Our-C exited ...\n";
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    string header;
    if (!getline(cin, header)) return 0;
    const string source{istreambuf_iterator<char>(cin), istreambuf_iterator<char>()};
    if (PROJECT == 1) Calculator(source).run();
    else OurC(Lexer::scan(source, false), PROJECT).run();
}
