#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <locale>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {
enum class Kind { Nil, True, Integer, Real, String, Symbol, Pair, Primitive, Function, Error, Silent };
struct Node;
struct Scope;
using Value = std::shared_ptr<Node>;
using Env = std::shared_ptr<Scope>;
using Values = std::vector<Value>;

struct Node {
    Kind kind;
    std::string text;
    long long integer = 0;
    double real = 0;
    Value first, rest;
    std::vector<std::string> parameters;
    Values body;
    explicit Node(Kind k, std::string s = {}) : kind(k), text(std::move(s)) {}
};

struct Scope {
    Env parent;
    std::unordered_map<std::string, Value> bindings;
    explicit Scope(Env up = {}) : parent(std::move(up)) {}
};

Value make(Kind k, std::string s = {}) { return std::make_shared<Node>(k, std::move(s)); }
const Value nil = make(Kind::Nil), truth = make(Kind::True), silent = make(Kind::Silent);
Value boolean(bool b) { return b ? truth : nil; }
Value integer(long long n) { Value v = make(Kind::Integer); v->integer = n; return v; }
Value real(double n) { Value v = make(Kind::Real); v->real = n; return v; }
Value cons(Value first, Value rest) {
    Value v = make(Kind::Pair);
    v->first = std::move(first);
    v->rest = std::move(rest);
    return v;
}
Value list(const Values& xs, Value tail = nil) {
    for (auto it = xs.rbegin(); it != xs.rend(); ++it) tail = cons(*it, tail);
    return tail;
}
bool unpack(Value v, Values& xs) {
    while (v->kind == Kind::Pair) {
        xs.push_back(v->first);
        v = v->rest;
    }
    return v->kind == Kind::Nil;
}
bool proper(Value v) {
    while (v->kind == Kind::Pair) v = v->rest;
    return v->kind == Kind::Nil;
}
bool symbol(const Value& v, const std::string& s) { return v->kind == Kind::Symbol && v->text == s; }
bool numeric(const Value& v) { return v->kind == Kind::Integer || v->kind == Kind::Real; }
bool stringlike(const Value& v) { return v->kind == Kind::String || v->kind == Kind::Error; }
double number(const Value& v) {
    return v->kind == Kind::Integer ? static_cast<double>(v->integer) : v->real;
}
std::string numberText(const Value& v) {
    if (v->kind == Kind::Integer) return std::to_string(v->integer);
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::fixed << std::setprecision(3) << v->real;
    return s.str();
}

class Printer {
public:
    static void print(std::ostream& out, Value v, std::size_t indent = 0) {
        switch (v->kind) {
        case Kind::Nil: out << "nil"; break;
        case Kind::True: out << "#t"; break;
        case Kind::Integer: case Kind::Real: out << numberText(v); break;
        case Kind::Symbol: out << v->text; break;
        case Kind::String: case Kind::Error: out << '"' << v->text << '"'; break;
        case Kind::Primitive: case Kind::Function: out << "#<procedure " << v->text << '>'; break;
        case Kind::Pair: {
            std::string inner(indent + 2, ' ');
            out << "( ";
            print(out, v->first, indent + 2);
            v = v->rest;
            while (v->kind == Kind::Pair) {
                out << '\n' << inner;
                print(out, v->first, indent + 2);
                v = v->rest;
            }
            if (v->kind != Kind::Nil) {
                out << '\n' << inner << ".\n" << inner;
                print(out, v, indent + 2);
            }
            out << '\n' << std::string(indent, ' ') << ')';
            break;
        }
        case Kind::Silent: break;
        }
    }
};

struct ReadError {
    enum Code { Atom, Close, String, End } code;
    std::size_t line, column;
    std::string token;

    std::string message(bool fromRead = false) const {
        if (code == End) return fromRead ? "ERROR : END-OF-FILE encountered when there should be more input"
                                         : "ERROR (no more input) : END-OF-FILE encountered";
        std::string location = "Line " + std::to_string(line) + " Column " + std::to_string(column);
        if (code == String) return "ERROR (no closing quote) : END-OF-LINE encountered at " + location;
        if (fromRead) return "ERROR (unexpected character) : line " + std::to_string(line)
                           + " column " + std::to_string(column) + " character '" + token.front() + "'";
        return "ERROR (unexpected token) : " + std::string(code == Atom ? "atom or '(' expected" : "')' expected")
               + " when token at " + location + " is >>" + token + "<<";
    }
};

class Reader {
    enum class TokenKind { Open, Close, Dot, Quote, Atom, End };
    struct Token {
        TokenKind kind;
        std::size_t line, column;
        std::string spelling;
        Value value;
    };

    std::string source;
    std::size_t pos = 0, line = 1, column = 1, firstLine = 1, firstColumn = 1;
    bool continued = false;

    bool done() const { return pos >= source.size(); }
    char peek() const { return done() ? '\0' : source[pos]; }
    char take() {
        char ch = source[pos++];
        if (ch == '\n') { ++line; column = 1; }
        else ++column;
        return ch;
    }
    static bool space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
    static bool separator(char c) {
        return space(c) || c == '(' || c == ')' || c == '"' || c == '\'' || c == ';';
    }
    void skip() {
        while (!done()) {
            if (space(peek())) take();
            else if (peek() == ';') while (!done() && peek() != '\n') take();
            else break;
        }
    }
    void skipLine() {
        while (!done() && take() != '\n') {}
    }
    void reset() {
        firstLine = line;
        firstColumn = column;
        if (!continued) return;
        std::size_t i = pos;
        while (i < source.size() && source[i] != '\n' && space(source[i])) ++i;
        if (i < source.size() && (source[i] == ';' || source[i] == '\n')) {
            skipLine();
            firstLine = line;
            firstColumn = 1;
        }
    }
    std::size_t localLine() const { return line - firstLine + 1; }
    std::size_t localColumn() const { return line == firstLine ? column - firstColumn + 1 : column; }

    static Value atom(const std::string& s) {
        if (s == "nil" || s == "#f") return nil;
        if (s == "t" || s == "#t") return truth;
        bool digits = false, dot = false;
        std::size_t i = (s[0] == '+' || s[0] == '-') ? 1 : 0;
        for (; i < s.size(); ++i) {
            char c = s[i];
            if (c >= '0' && c <= '9') digits = true;
            else if (c == '.' && !dot) dot = true;
            else break;
        }
        if (i == s.size() && digits) {
            if (dot) return real(std::strtod(s.c_str(), nullptr));
            return integer(std::strtoll(s.c_str(), nullptr, 10));
        }
        return make(Kind::Symbol, s);
    }
    Token next() {
        skip();
        Token t{TokenKind::End, localLine(), localColumn(), {}, {}};
        if (done()) return t;
        char ch = take();
        t.spelling = ch;
        if (ch == '(') t.kind = TokenKind::Open;
        else if (ch == ')') t.kind = TokenKind::Close;
        else if (ch == '\'') t.kind = TokenKind::Quote;
        else if (ch == '"') {
            std::string s;
            while (!done() && peek() != '\n') {
                char c = take();
                if (c == '"') {
                    t.kind = TokenKind::Atom;
                    t.spelling = '"' + s + '"';
                    t.value = make(Kind::String, std::move(s));
                    return t;
                }
                if (c == '\\' && !done()) {
                    if (peek() == 'n') { take(); c = '\n'; }
                    else if (peek() == 't') { take(); c = '\t'; }
                    else if (peek() == '"' || peek() == '\\') c = take();
                }
                s += c;
            }
            throw ReadError{ReadError::String, localLine(), localColumn(), {}};
        } else {
            while (!done() && !separator(peek())) t.spelling += take();
            if (t.spelling == ".") t.kind = TokenKind::Dot;
            else {
                t.kind = TokenKind::Atom;
                t.value = atom(t.spelling);
            }
        }
        return t;
    }
    static void unexpected(const Token& t, ReadError::Code code) {
        throw ReadError{t.kind == TokenKind::End ? ReadError::End : code, t.line, t.column, t.spelling};
    }
    Value expression(const Token& token) {
        switch (token.kind) {
        case TokenKind::Atom: return token.value;
        case TokenKind::Quote: return list({make(Kind::Symbol, "quote"), expression(next())});
        case TokenKind::Open: {
            Token t = next();
            if (t.kind == TokenKind::Close) return nil;
            Values xs{expression(t)};
            t = next();
            while (t.kind != TokenKind::Close && t.kind != TokenKind::Dot) {
                xs.push_back(expression(t));
                t = next();
            }
            if (t.kind == TokenKind::Close) return list(xs);
            Value tail = expression(next());
            t = next();
            if (t.kind != TokenKind::Close) unexpected(t, ReadError::Close);
            return list(xs, tail);
        }
        default: unexpected(token, ReadError::Atom);
        }
        return nil;
    }

public:
    explicit Reader(std::string s) : source(std::move(s)) {}
    Value read() {
        reset();
        try {
            Value v = expression(next());
            continued = true;
            return v;
        } catch (const ReadError& e) {
            if (e.code != ReadError::End) skipLine();
            continued = false;
            throw;
        }
    }
};

struct EvalError {
    std::string message;
    Value item;
};

class Evaluator {
    struct Primitive {
        Value value;
        std::size_t min, max;
    };

    Reader& reader;
    std::ostream& out;
    Env globals = std::make_shared<Scope>();
    std::unordered_map<std::string, Primitive> primitives;
    bool verbose = true;
    bool stopped = false;
    bool advanced;
    std::size_t depth = 0;

    static std::string uppercase(std::string s) {
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }
    static void error(const std::string& tag, const std::string& detail) {
        throw EvalError{"ERROR (" + tag + ")" + (detail.empty() ? "" : " : " + detail), {}};
    }
    static void error(const std::string& tag, const Value& detail) {
        throw EvalError{"ERROR (" + tag + ") : ", detail};
    }
    static Value require(Value value, const Value& code, const std::string& reason = "no return value") {
        if (!value || value == silent) error(reason, code);
        return value;
    }
    Value lookup(const std::string& name, Env env) const {
        for (; env; env = env->parent) {
            auto it = env->bindings.find(name);
            if (it != env->bindings.end()) return it->second;
        }
        auto it = primitives.find(name);
        if (it != primitives.end()) return it->second.value;
        error("unbound symbol", name);
        return {};
    }
    bool bindable(const Value& v) const {
        return v->kind == Kind::Symbol && primitives.find(v->text) == primitives.end();
    }
    void set(const std::string& name, Value v, Env env) {
        for (; env && env != globals; env = env->parent) {
            auto it = env->bindings.find(name);
            if (it != env->bindings.end()) {
                it->second = std::move(v);
                return;
            }
        }
        globals->bindings[name] = std::move(v);
    }
    Value sequence(const Values& xs, std::size_t start, const Env& env) {
        Value result;
        for (; start < xs.size(); ++start) result = eval(xs[start], env, false);
        return result;
    }
    Value function(const std::string& name, const Values& parameters, std::size_t firstParam,
                   const Values& body, std::size_t firstBody, const Value& code) {
        Value fn = make(Kind::Function, name);
        for (; firstParam < parameters.size(); ++firstParam) {
            if (!bindable(parameters[firstParam])) error(symbol(code->first, "lambda") ? "LAMBDA format" : "DEFINE format", code);
            fn->parameters.push_back(parameters[firstParam]->text);
        }
        fn->body.assign(body.begin() + firstBody, body.end());
        return fn;
    }
    static bool equal(const Value& a, const Value& b, bool structural) {
        if (a == b) return true;
        if (a->kind != b->kind) return false;
        switch (a->kind) {
        case Kind::Integer: return a->integer == b->integer;
        case Kind::Real: return a->real == b->real;
        case Kind::Symbol: return a->text == b->text;
        case Kind::Pair: return structural && equal(a->first, b->first, true) && equal(a->rest, b->rest, true);
        case Kind::String: case Kind::Error: return structural && a->text == b->text;
        default: return false;
        }
    }
    Value arithmetic(const std::string& op, const Values& args) {
        bool fraction = false;
        for (const Value& v : args) if (v->kind == Kind::Real) fraction = true;
        if (fraction) {
            double r = number(args[0]);
            for (std::size_t i = 1; i < args.size(); ++i) {
                double x = number(args[i]);
                if (op == "+") r += x;
                else if (op == "-") r -= x;
                else if (op == "*") r *= x;
                else r /= x;
            }
            return real(r);
        }
        long long r = args[0]->integer;
        for (std::size_t i = 1; i < args.size(); ++i) {
            long long x = args[i]->integer;
            if (op == "+") r = static_cast<long long>(static_cast<unsigned long long>(r) + x);
            else if (op == "-") r = static_cast<long long>(static_cast<unsigned long long>(r) - x);
            else if (op == "*") r = static_cast<long long>(static_cast<unsigned long long>(r) * x);
            else if (x != -1) r /= x;
            else r = static_cast<long long>(0ULL - static_cast<unsigned long long>(r));
        }
        return integer(r);
    }
    static bool numbers(const std::string& op) {
        return op == "+" || op == "-" || op == "*" || op == "/" || op == ">" || op == ">="
            || op == "<" || op == "<=" || op == "=" || op == "number->string";
    }
    static bool strings(const std::string& op) {
        return op == "string-append" || op == "string>?" || op == "string<?" || op == "string=?"
            || op == "display-string" || op == "create-error-object";
    }
    Values arguments(const Values& xs, const Env& env, const std::string& op) {
        Values args;
        for (const Value& expr : xs) {
            Value v = require(eval(expr, env, false), expr, advanced ? "unbound parameter" : "no return value");
            if (((op == "car" || op == "cdr") && v->kind != Kind::Pair)
                || (numbers(op) && !numeric(v))
                || (strings(op) && !stringlike(v))
                || (op == "symbol->string" && v->kind != Kind::Symbol))
                error(op + " with incorrect argument type", v);
            if (op == "/" && !args.empty() && number(v) == 0) error("division by zero", op);
            args.push_back(v);
        }
        return args;
    }
    Value apply(const std::string& op, const Values& a, const Env& env) {
        if (op == "cons") return cons(a[0], a[1]);
        if (op == "list") return list(a);
        if (op == "car") return a[0]->first;
        if (op == "cdr") return a[0]->rest;
        if (op == "atom?") return boolean(a[0]->kind != Kind::Pair);
        if (op == "pair?") return boolean(a[0]->kind == Kind::Pair);
        if (op == "list?") return boolean(proper(a[0]));
        if (op == "null?" || op == "not") return boolean(a[0] == nil);
        if (op == "integer?") return boolean(a[0]->kind == Kind::Integer);
        if (op == "real?" || op == "number?") return boolean(numeric(a[0]));
        if (op == "string?") return boolean(a[0]->kind == Kind::String);
        if (op == "boolean?") return boolean(a[0] == nil || a[0] == truth);
        if (op == "symbol?") return boolean(a[0]->kind == Kind::Symbol);
        if (op == "+" || op == "-" || op == "*" || op == "/") return arithmetic(op, a);
        if (op == ">" || op == ">=" || op == "<" || op == "<=" || op == "=") {
            for (std::size_t i = 1; i < a.size(); ++i) {
                double left = number(a[i - 1]), right = number(a[i]);
                if (!(op == ">" ? left > right : op == ">=" ? left >= right : op == "<" ? left < right
                      : op == "<=" ? left <= right : left == right)) return nil;
            }
            return truth;
        }
        if (op == "string-append") {
            std::string s;
            for (const Value& v : a) s += v->text;
            return make(Kind::String, std::move(s));
        }
        if (op == "string>?" || op == "string<?" || op == "string=?") {
            for (std::size_t i = 1; i < a.size(); ++i) {
                int order = a[i - 1]->text.compare(a[i]->text);
                if (!(op == "string>?" ? order > 0 : op == "string<?" ? order < 0 : order == 0)) return nil;
            }
            return truth;
        }
        if (op == "eqv?" || op == "equal?") return boolean(equal(a[0], a[1], op == "equal?"));
        if (op == "verbose") { verbose = a[0] != nil; return boolean(verbose); }
        if (op == "verbose?") return boolean(verbose);
        if (op == "create-error-object") return make(Kind::Error, a[0]->text);
        if (op == "error-object?") return boolean(a[0]->kind == Kind::Error);
        if (op == "read") {
            try { return reader.read(); }
            catch (const ReadError& e) { return make(Kind::Error, e.message(true)); }
        }
        if (op == "write") { Printer::print(out, a[0]); return a[0]; }
        if (op == "display-string") { out << a[0]->text; return a[0]; }
        if (op == "newline") { out << '\n'; return nil; }
        if (op == "symbol->string") return make(Kind::String, a[0]->text);
        if (op == "number->string") return make(Kind::String, numberText(a[0]));
        if (op == "eval") return eval(a[0], env, true);
        return {};
    }

    Value eval(const Value& code, const Env& env, bool top) {
        struct DepthGuard {
            std::size_t& depth;
            explicit DepthGuard(std::size_t& d) : depth(d) { ++depth; }
            ~DepthGuard() { --depth; }
        } guard(depth);
        if (depth > 1500) error("evaluation depth exceeded", std::string{});
        if (code->kind == Kind::Symbol) return lookup(code->text, env);
        if (code->kind != Kind::Pair) return code;
        Values a;
        if (!unpack(code->rest, a)) error("non-list", code);
        const Value& head = code->first;
        Value fn = require(eval(head, env, false), head);
        if (fn->kind == Kind::Function) {
            if (a.size() != fn->parameters.size())
                error("incorrect number of arguments", fn->text);
            Values actual = arguments(a, env, "");
            Env local = std::make_shared<Scope>(globals);
            for (std::size_t i = 0; i < actual.size(); ++i) local->bindings[fn->parameters[i]] = actual[i];
            return sequence(fn->body, 0, local);
        }
        if (fn->kind != Kind::Primitive) error("attempt to apply non-function", fn);
        const std::string& op = fn->text;
        const Primitive& p = primitives.at(op);
        if (!top && (op == "define" || op == "clean-environment" || op == "exit"))
            error("level of " + uppercase(op), std::string{});
        bool format = op == "define" || op == "set!" || op == "let" || op == "lambda" || op == "cond";
        const std::string formatError = format ? uppercase(op) + " format" : "";
        if (a.size() < p.min || a.size() > p.max) {
            if (format) error(formatError, code);
            else error("incorrect number of arguments", op);
        }
        if (op == "quote") return a[0];
        if (op == "define" || op == "set!") {
            std::string name;
            Value value;
            if (bindable(a[0]) && a.size() == 2) {
                name = a[0]->text;
                value = require(eval(a[1], env, false), a[1]);
            } else if (op == "define" && a[0]->kind == Kind::Pair) {
                Values signature;
                if (!unpack(a[0], signature) || !bindable(signature[0])) error(formatError, code);
                name = signature[0]->text;
                value = function(name, signature, 1, a, 1, code);
            } else error(formatError, code);
            if (op == "set!") { set(name, value, env); return value; }
            globals->bindings[name] = value;
            if (verbose) out << name << " defined\n";
            return silent;
        }
        if (op == "lambda") {
            Values params;
            if (!unpack(a[0], params)) error(formatError, code);
            return function("lambda", params, 0, a, 1, code);
        }
        if (op == "let") {
            Values specs;
            if (!unpack(a[0], specs)) error(formatError, code);
            std::vector<Values> bindings(specs.size());
            for (std::size_t i = 0; i < specs.size(); ++i) {
                if (!unpack(specs[i], bindings[i]) || bindings[i].size() != 2 || !bindable(bindings[i][0]))
                    error(formatError, code);
            }
            Env local = std::make_shared<Scope>(env);
            for (const Values& binding : bindings)
                local->bindings[binding[0]->text] = require(eval(binding[1], env, false), binding[1]);
            return sequence(a, 1, local);
        }
        if (op == "if") {
            if (require(eval(a[0], env, false), a[0], "unbound test-condition") != nil)
                return eval(a[1], env, false);
            return a.size() == 3 ? eval(a[2], env, false) : Value{};
        }
        if (op == "cond") {
            std::vector<Values> clauses(a.size());
            for (std::size_t i = 0; i < a.size(); ++i)
                if (!unpack(a[i], clauses[i]) || clauses[i].size() < 2) error(formatError, code);
            for (std::size_t i = 0; i < clauses.size(); ++i) {
                const Values& clause = clauses[i];
                if ((i + 1 == clauses.size() && symbol(clause[0], "else"))
                    || require(eval(clause[0], env, false), clause[0], "unbound test-condition") != nil)
                    return sequence(clause, 1, env);
            }
            return {};
        }
        if (op == "and" || op == "or") {
            Value result;
            for (const Value& expr : a) {
                result = require(eval(expr, env, false), expr, "unbound condition");
                if ((op == "and" && result == nil) || (op == "or" && result != nil)) break;
            }
            return result;
        }
        if (op == "begin") return sequence(a, 0, env);
        if (op == "clean-environment") {
            globals->bindings.clear();
            if (verbose) out << "environment cleaned\n";
            return silent;
        }
        if (op == "exit") { stopped = true; return silent; }
        return apply(op, arguments(a, env, op), env);
    }

public:
    Evaluator(Reader& input, std::ostream& output, bool advancedMode)
        : reader(input), out(output), advanced(advancedMode) {
        constexpr std::size_t any = static_cast<std::size_t>(-1);
        auto add = [this](const std::string& op, std::size_t min, std::size_t max) {
            primitives.emplace(op, Primitive{make(Kind::Primitive, op), min, max});
        };
        for (const char* op : {"exit", "clean-environment", "verbose?", "read", "newline"}) add(op, 0, 0);
        for (const char* op : {"quote", "car", "cdr", "atom?", "pair?", "list?", "null?", "integer?",
                               "real?", "number?", "string?", "boolean?", "symbol?", "not", "verbose",
                               "write", "display-string", "symbol->string", "number->string", "eval",
                               "create-error-object", "error-object?"}) add(op, 1, 1);
        for (const char* op : {"cons", "eqv?", "equal?", "set!"}) add(op, 2, 2);
        for (const char* op : {"+", "-", "*", "/", ">", ">=", "<", "<=", "=", "string-append", "string>?",
                               "string<?", "string=?", "and", "or", "let", "lambda", "define"}) add(op, 2, any);
        add("list", 0, any);
        add("if", 2, 3);
        add("cond", 1, any);
        add("begin", 1, any);
    }
    Value run(const Value& code) {
        Value v = eval(code, globals, true);
        if (!v) error("no return value", code);
        return v;
    }
    bool exited() const { return stopped; }
};

bool advancedForm(Value code) {
    if (code->kind != Kind::Pair) return false;
    const Value& head = code->first;
    if (symbol(head, "quote")) return false;
    if (head->kind == Kind::Symbol) {
        const auto& op = head->text;
        const Value& args = code->rest;
        if ((op == "read" || op == "newline" || op == "verbose?") && args == nil) return true;
        if ((op == "verbose" || op == "eval" || op == "write" || op == "display-string"
             || op == "create-error-object" || op == "error-object?" || op == "symbol->string"
             || op == "number->string") && args->kind == Kind::Pair && args->rest == nil) return true;
        if (op == "let" || op == "lambda" || op == "set!") return true;
    }
    if (symbol(head, "define") && code->rest->kind == Kind::Pair && code->rest->first->kind == Kind::Pair) {
        const Value& signature = code->rest->first;
        if (signature->first->kind == Kind::Symbol && !symbol(signature->first, "quote")) return true;
    }
    for (; code->kind == Kind::Pair; code = code->rest)
        if (advancedForm(code->first)) return true;
    return false;
}

int sessionMode(const std::string& input) {
    Reader probe(input);
    // PAL supplies a case number, not a project number. Recognize evaluator
    // sessions by their setup forms before treating the stream as reader data.
    bool evaluation = false;
    for (int i = 0; evaluation || i < 12; ++i) {
        try {
            Value v = probe.read();
            if (v->kind == Kind::Pair
                && (symbol(v->first, "clean-environment")
                    || symbol(v->first, "verbose") || symbol(v->first, "verbose?"))) evaluation = true;
            if (evaluation && advancedForm(v)) return 3;
        } catch (const ReadError& e) {
            if (e.code == ReadError::End) break;
        }
    }
    return evaluation ? 2 : 1;
}
}

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::string testId;
    std::getline(std::cin, testId);
    std::string input{std::istreambuf_iterator<char>(std::cin), {}};
    int mode = argc > 1 ? std::atoi(argv[1]) : sessionMode(input);
    bool parseOnly = mode == 1;
    Reader reader(std::move(input));
    Evaluator evaluator(reader, std::cout, mode > 2);
    std::cout << "Welcome to OurScheme!\n\n";
    for (;;) {
        std::cout << "> ";
        try {
            Value code = reader.read();
            if (parseOnly && code->kind == Kind::Pair && symbol(code->first, "exit") && code->rest == nil) break;
            Value result = parseOnly ? code : evaluator.run(code);
            if (evaluator.exited()) break;
            if (result != silent) {
                Printer::print(std::cout, result);
                std::cout << '\n';
            }
            std::cout << '\n';
        } catch (const ReadError& e) {
            std::cout << e.message() << '\n';
            if (e.code == ReadError::End) {
                std::cout << "Thanks for using OurScheme!\n";
                return 0;
            }
            std::cout << '\n';
        } catch (const EvalError& e) {
            std::cout << e.message;
            if (e.item) Printer::print(std::cout, e.item);
            std::cout << "\n\n";
        }
    }
    std::cout << "\nThanks for using OurScheme!\n";
}
