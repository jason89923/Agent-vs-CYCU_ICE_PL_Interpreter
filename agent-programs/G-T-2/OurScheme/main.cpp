#ifndef PROJECT
#define PROJECT 4
#endif

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace scheme {
using std::string;
using std::vector;
enum class Type { nil, truth, integer, real, text, symbol, pair, procedure, error, missing };
struct Object;
struct Environment;
using Value = std::shared_ptr<Object>;
using Scope = std::shared_ptr<Environment>;

struct Object {
    Type type;
    string text;
    long long integer = 0;
    double real = 0;
    Value first, rest;
    std::weak_ptr<Environment> scope;
    vector<string> params;
    vector<Value> body;
    bool builtin = false;

    explicit Object(Type kind, string name = {}) : type(kind), text(std::move(name)) {}
    static Value atom(Type kind, string name = {}) {
        return std::make_shared<Object>(kind, std::move(name));
    }
    static Value boolean(bool val) { return atom(val ? Type::truth : Type::nil); }
    static Value number(long long val) {
        auto obj = atom(Type::integer);
        obj->integer = val;
        return obj;
    }
    static Value decimal(double val) {
        auto obj = atom(Type::real);
        obj->real = val;
        return obj;
    }
    static Value cons(Value a, Value d) {
        auto obj = atom(Type::pair);
        obj->first = std::move(a);
        obj->rest = std::move(d);
        return obj;
    }
    static Value list(const vector<Value>& values, Value tail = boolean(false)) {
        for (auto it = values.rbegin(); it != values.rend(); ++it) tail = cons(*it, tail);
        return tail;
    }
    static bool unpack(Value obj, vector<Value>& elements) {
        for (; obj->type == Type::pair; obj = obj->rest) elements.push_back(obj->first);
        return obj->type == Type::nil;
    }
    bool isNumber() const { return type == Type::integer || type == Type::real; }
    double numeric() const { return type == Type::integer ? static_cast<double>(integer) : real; }
    bool isSymbol(const string& name) const { return type == Type::symbol && text == name; }
};

struct Environment {
    std::unordered_map<string, Value> bindings;
    Scope parent;
    explicit Environment(Scope outer = {}) : parent(std::move(outer)) {}
    Value* find(const string& name) {
        auto it = bindings.find(name);
        if (it != bindings.end()) return &it->second;
        return parent ? parent->find(name) : nullptr;
    }
};

class Printer {
    static string indent(int level) { return string(2 * level, ' '); }
    static void print(std::ostream& out, Value val, int level) {
        if (val->type != Type::pair) {
            out << atom(val);
            return;
        }
        out << "( ";
        print(out, val->first, level + 1);
        out << '\n';
        val = val->rest;
        while (val->type == Type::pair) {
            out << indent(level + 1);
            print(out, val->first, level + 1);
            out << '\n';
            val = val->rest;
        }
        if (val->type != Type::nil) {
            out << indent(level + 1) << ".\n" << indent(level + 1);
            print(out, val, level + 1);
            out << '\n';
        }
        out << indent(level) << ')';
    }
public:
    static string atom(const Value& val) {
        switch (val->type) {
            case Type::nil: return "nil";
            case Type::truth: return "#t";
            case Type::integer: return std::to_string(val->integer);
            case Type::real: {
                std::ostringstream out;
                out << std::fixed << std::setprecision(3) << val->real;
                return out.str();
            }
            case Type::text: case Type::error: return '"' + val->text + '"';
            case Type::procedure: return "#<procedure " + val->text + ">";
            default: return val->text;
        }
    }
    static string render(const Value& val) {
        std::ostringstream out;
        print(out, val, 0);
        return out.str();
    }
};

struct ReadError : std::runtime_error {
    bool eof;
    explicit ReadError(string message, bool atEnd = false)
        : std::runtime_error(std::move(message)), eof(atEnd) {}
};

class Reader {
    enum class Kind { open, close, dot, quote, literal };
    struct Token {
        Kind kind;
        string text;
        int line, column;
        Value value;
    };
    std::istream& in;
    int line = 1, column = 1;
    int nextColumn = 1;

    static bool space(int ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }
    static bool delimiter(int ch) {
        return ch == EOF || space(ch) || ch == '(' || ch == ')' ||
               ch == '"' || ch == '\'' || ch == ';';
    }
    int take() {
        int ch = in.get();
        if (ch == '\n') { ++line; column = 1; }
        else if (ch != EOF) ++column;
        return ch;
    }
    static string location(int l, int c) {
        return "Line " + std::to_string(l) + " Column " + std::to_string(c);
    }
    [[noreturn]] static void end() {
        throw ReadError("ERROR (no more input) : END-OF-FILE encountered", true);
    }
    [[noreturn]] static void unexpected(const Token& token, bool expectClose) {
        throw ReadError("ERROR (unexpected token) : " +
            string(expectClose ? "')' expected" : "atom or '(' expected") +
            " when token at " + location(token.line, token.column) + " is >>" + token.text + "<<");
    }
    static Value parseAtom(const string& str) {
        if (str == "nil" || str == "#f") return Object::boolean(false);
        if (str == "t" || str == "#t") return Object::boolean(true);
        unsigned dots = 0, digits = 0;
        for (size_t i = (str.front() == '+' || str.front() == '-'); i < str.size(); ++i) {
            if (str[i] == '.') ++dots;
            else if (str[i] >= '0' && str[i] <= '9') ++digits;
            else return Object::atom(Type::symbol, str);
        }
        if (digits && !dots) return Object::number(std::strtoll(str.c_str(), nullptr, 10));
        if (digits && dots == 1) return Object::decimal(std::strtod(str.c_str(), nullptr));
        return Object::atom(Type::symbol, str);
    }
    Token next() {
        for (;;) {
            while (space(in.peek())) take();
            if (in.peek() != ';') break;
            while (in.peek() != EOF && in.peek() != '\n') take();
        }
        Token token{Kind::literal, {}, line, column, {}};
        int ch = take();
        if (ch == EOF) end();
        token.text = static_cast<char>(ch);
        if (ch == '(') token.kind = Kind::open;
        else if (ch == ')') token.kind = Kind::close;
        else if (ch == '\'') token.kind = Kind::quote;
        else if (ch == '"') {
            string contents;
            while (in.peek() != '"') {
                int c = in.peek();
                if (c == EOF) end();
                if (c == '\n' || c == '\r')
                    throw ReadError("ERROR (no closing quote) : END-OF-LINE encountered at " +
                                    location(line, column));
                c = take();
                if (c == '\\') {
                    switch (in.peek()) {
                        case 'n': take(); c = '\n'; break;
                        case 't': take(); c = '\t'; break;
                        case '\\': case '"': c = take(); break;
                        default: break;
                    }
                }
                contents += static_cast<char>(c);
            }
            take();
            token.text = '"' + contents + '"';
            token.value = Object::atom(Type::text, contents);
        } else {
            while (!delimiter(in.peek())) token.text += static_cast<char>(take());
            if (token.text == ".") token.kind = Kind::dot;
            else token.value = parseAtom(token.text);
        }
        return token;
    }
    Value parse(Token token) {
        if (token.kind == Kind::literal) return token.value;
        if (token.kind == Kind::quote)
            return Object::list({Object::atom(Type::symbol, "quote"), parse(next())});
        if (token.kind != Kind::open) unexpected(token, false);
        vector<Value> values;
        Token item = next();
        while (item.kind != Kind::close) {
            if (item.kind == Kind::dot && !values.empty()) {
                Value tail = parse(next());
                Token close = next();
                if (close.kind != Kind::close) unexpected(close, true);
                return Object::list(values, tail);
            }
            values.push_back(parse(std::move(item)));
            item = next();
        }
        return Object::list(values);
    }
public:
    explicit Reader(std::istream& input) : in(input) {}
    Value read() {
        line = 1;
        column = nextColumn;
        nextColumn = 1;
        auto result = parse(next());
        int endColumn = column;
        while (space(in.peek()) && in.peek() != '\n') take();
        if (in.peek() == ';') while (in.peek() != EOF && in.peek() != '\n') take();
        if (in.peek() == '\n') take();
        else nextColumn = column - endColumn + 1;
        return result;
    }
    void recover() {
        while (in.peek() != EOF && take() != '\n') {}
    }
};

struct EvalError : std::runtime_error {
    explicit EvalError(string message) : std::runtime_error(std::move(message)) {}
};
struct Stop {};

class Evaluator {
    const std::unordered_set<string> base{
        "cons", "list", "quote", "define", "car", "cdr", "atom?", "pair?", "list?",
        "null?", "integer?", "real?", "number?", "string?", "boolean?", "symbol?",
        "+", "-", "*", "/", "not", "and", "or", ">", ">=", "<", "<=", "=",
        "string-append", "string>?", "string<?", "string=?", "eqv?", "equal?", "begin",
        "if", "cond", "clean-environment", "exit"
    };
    const std::unordered_set<string> extended{"let", "lambda"};
    const std::unordered_set<string> interactive{
        "read", "write", "display-string", "newline", "eval", "set!", "symbol->string",
        "number->string", "create-error-object", "error-object?", "verbose", "verbose?"
    };
    Scope global = std::make_shared<Environment>();
    Reader& reader;
    std::ostream& out;
    bool verbose = true;
    unsigned depth = 0;

    struct Frame {
        unsigned& depth;
        explicit Frame(unsigned& d) : depth(d) { ++depth; }
        ~Frame() { --depth; }
    };
    bool reserved(const string& name) const {
        return base.count(name) || (PROJECT >= 3 && extended.count(name)) ||
               (PROJECT >= 4 && interactive.count(name));
    }
    static bool falseValue(const Value& val) { return val->type == Type::nil; }
    [[noreturn]] static void fail(const string& message) { throw EvalError("ERROR " + message); }
    [[noreturn]] static void show(const string& message, const Value& obj) {
        fail("(" + message + ") : " + Printer::render(obj));
    }
    static void arity(const string& name, size_t count, size_t min, size_t max = size_t(-1)) {
        if (count < min || count > max) fail("(incorrect number of arguments) : " + name);
    }
    static void exact(const string& name, size_t count, size_t n) { arity(name, count, n, n); }
    static Value noValue(const Value& expr) {
        auto obj = Object::atom(Type::missing);
        obj->first = expr;
        return obj;
    }
    static Value need(Value val, const string& context = "no return value") {
        if (val->type == Type::missing) show(context, val->first);
        return val;
    }
    Value sequence(const vector<Value>& exprs, size_t from, const Scope& env) {
        Value val = Object::boolean(false);
        for (; from < exprs.size(); ++from) {
            val = eval(exprs[from], env);
            if (PROJECT == 2) need(val);
        }
        return val;
    }
    static bool equal(const Value& a, const Value& b, bool structural) {
        if (a == b) return true;
        if (a->type != b->type) return false;
        switch (a->type) {
            case Type::nil: case Type::truth: return true;
            case Type::integer: return a->integer == b->integer;
            case Type::real: return a->real == b->real;
            case Type::symbol: return a->text == b->text;
            case Type::text: case Type::error: return structural && a->text == b->text;
            case Type::procedure: return a->builtin && b->builtin && a->text == b->text;
            case Type::pair:
                return structural && equal(a->first, b->first, true) && equal(a->rest, b->rest, true);
            default: return false;
        }
    }
    static Value procedure(const string& name, vector<string> params, vector<Value> body, const Scope& env) {
        auto proc = Object::atom(Type::procedure, name);
        proc->params = std::move(params);
        proc->body = std::move(body);
        proc->scope = env;
        return proc;
    }
    bool parameters(const vector<Value>& xs, size_t start, vector<string>& params) const {
        for (size_t i = start; i < xs.size(); ++i) {
            const auto& x = xs[i];
            if (x->type != Type::symbol) return false;
            params.push_back(x->text);
        }
        return true;
    }
    Value special(const string& name, const vector<Value>& a, const Value& expr, const Scope& env,
                  bool top) {
        size_t n = a.size();
        if (name == "quote") {
            exact(name, n, 1);
            return a[0];
        }
        if (name == "define") {
            if (!top) fail("(level of DEFINE)");
            if (n < 2) show("DEFINE format", expr);
            string key;
            Value value;
            if (a[0]->type == Type::symbol && n == 2 && !reserved(a[0]->text)) {
                key = a[0]->text;
                value = need(eval(a[1], env));
            } else if (PROJECT >= 3 && a[0]->type == Type::pair) {
                vector<Value> signature;
                vector<string> params;
                if (!Object::unpack(a[0], signature) || signature.front()->type != Type::symbol ||
                    reserved(signature.front()->text) || !parameters(signature, 1, params))
                    show("DEFINE format", expr);
                key = signature.front()->text;
                value = procedure(key, std::move(params), {a.begin() + 1, a.end()}, env);
            } else show("DEFINE format", expr);
            global->bindings[key] = value;
            if (verbose) out << key << " defined\n";
            return {};
        }
        if (name == "lambda") {
            vector<Value> xs;
            vector<string> params;
            if (n < 2 || !Object::unpack(a[0], xs) || !parameters(xs, 0, params))
                show("LAMBDA format", expr);
            return procedure("lambda", std::move(params), {a.begin() + 1, a.end()}, global);
        }
        if (name == "let") {
            vector<Value> defs;
            vector<string> keys;
            vector<Value> initializers;
            if (n < 2 || !Object::unpack(a[0], defs)) show("LET format", expr);
            for (const auto& def : defs) {
                vector<Value> parts;
                if (!Object::unpack(def, parts) || parts.size() != 2 ||
                    !parameters({parts[0]}, 0, keys)) show("LET format", expr);
                initializers.push_back(parts[1]);
            }
                auto local = std::make_shared<Environment>(env);
            for (size_t i = 0; i < keys.size(); ++i)
                local->bindings[keys[i]] = need(eval(initializers[i], env));
            return sequence(a, 1, local);
        }
        if (name == "set!") {
            if (n != 2 || a[0]->type != Type::symbol || reserved(a[0]->text))
                show("SET! format", expr);
            auto val = need(eval(a[1], env));
            if (auto* existing = env->find(a[0]->text)) *existing = val;
            else global->bindings[a[0]->text] = val;
            return val;
        }
        if (name == "clean-environment" || name == "exit") {
            if (!top) fail(name == "exit" ? "(level of EXIT)" : "(level of CLEAN-ENVIRONMENT)");
            exact(name, n, 0);
            if (name == "exit") throw Stop{};
            global->bindings.clear();
            if (verbose) out << "environment cleaned\n";
            return {};
        }
        if (name == "begin") {
            arity(name, n, 1);
            return sequence(a, 0, env);
        }
        if (name == "if") {
            arity(name, n, 2, 3);
            if (!falseValue(need(eval(a[0], env), PROJECT == 2 ? "no return value" : "unbound test-condition")))
                return eval(a[1], env);
            return n == 3 ? eval(a[2], env) : noValue(expr);
        }
        if (name == "cond") {
            vector<vector<Value>> clauses(n);
            if (n == 0) show("COND format", expr);
            for (size_t i = 0; i < n; ++i)
                if (!Object::unpack(a[i], clauses[i]) || clauses[i].size() < 2)
                    show("COND format", expr);
            for (size_t i = 0; i < n; ++i)
                if ((i + 1 == n && clauses[i][0]->isSymbol("else")) ||
                    !falseValue(need(eval(clauses[i][0], env), PROJECT == 2 ? "no return value" : "unbound test-condition")))
                    return sequence(clauses[i], 1, env);
            return noValue(expr);
        }
        if (name == "and" || name == "or") {
            arity(name, n, 2);
            bool isAnd = name == "and";
            Value val;
            for (const auto& arg : a) {
                val = need(eval(arg, env), PROJECT == 2 ? "no return value" : "unbound condition");
                if (falseValue(val) == isAnd) return val;
            }
            return val;
        }
        return {};
    }
    static bool isSpecial(const string& name) {
        return name == "quote" || name == "define" || name == "lambda" || name == "let" ||
               name == "set!" || name == "clean-environment" || name == "exit" || name == "begin" ||
               name == "if" || name == "cond" || name == "and" || name == "or";
    }
    static void checkBuiltinArity(const string& name, size_t n) {
        if (name == "list") return;
        if (name == "cons" || name == "eqv?" || name == "equal?") exact(name, n, 2);
        else if (name == "read" || name == "newline" || name == "verbose?") exact(name, n, 0);
        else if (name == "+" || name == "-" || name == "*" || name == "/" ||
                 name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=" ||
                 name == "string-append" || name == "string>?" || name == "string<?" || name == "string=?")
            arity(name, n, 2);
        else exact(name, n, 1);
    }
    static void checkType(const string& name, const Value& x, bool ok) {
        if (!ok) show(name + " with incorrect argument type", x);
    }
    Value builtin(const string& name, const vector<Value>& a, const Scope& env) {
        if (name == "list") return Object::list(a);
        if (name == "read") {
            try { return reader.read(); }
            catch (const ReadError& err) {
                if (!err.eof) reader.recover();
                return Object::atom(Type::error, err.what());
            }
        }
        if (name == "newline") { out << '\n'; return Object::boolean(true); }
        if (name == "verbose?") return Object::boolean(verbose);
        const auto& x = a[0];
        Type type = x->type;
        if (name == "cons") return Object::cons(x, a[1]);
        if (name == "car" || name == "cdr") {
            checkType(name, x, type == Type::pair);
            return name == "car" ? x->first : x->rest;
        }
        if (name == "atom?") return Object::boolean(type != Type::pair);
        if (name == "pair?") return Object::boolean(type == Type::pair);
        if (name == "list?") {
            auto tail = x;
            while (tail->type == Type::pair) tail = tail->rest;
            return Object::boolean(tail->type == Type::nil);
        }
        if (name == "null?") return Object::boolean(type == Type::nil);
        if (name == "integer?") return Object::boolean(type == Type::integer);
        if (name == "real?" || name == "number?") return Object::boolean(x->isNumber());
        if (name == "string?") return Object::boolean(type == Type::text);
        if (name == "boolean?") return Object::boolean(type == Type::nil || type == Type::truth);
        if (name == "symbol?") return Object::boolean(type == Type::symbol);
        if (name == "not") return Object::boolean(falseValue(x));
        if (name == "eqv?" || name == "equal?") return Object::boolean(equal(x, a[1], name == "equal?"));
        if (name == "error-object?") return Object::boolean(type == Type::error);
        if (name == "create-error-object") {
            checkType(name, x, type == Type::text);
            return Object::atom(Type::error, x->text);
        }
        if (name == "write") { out << Printer::render(x); return x; }
        if (name == "display-string") {
            checkType(name, x, type == Type::text || type == Type::error);
            out << x->text;
            return x;
        }
        if (name == "symbol->string" || name == "number->string") {
            checkType(name, x, name == "symbol->string" ? type == Type::symbol : x->isNumber());
            return Object::atom(Type::text, Printer::atom(x));
        }
        if (name == "eval") return eval(x, env, true);
        if (name == "verbose") {
            verbose = !falseValue(x);
            return Object::boolean(verbose);
        }
        if (name.compare(0, 7, "string-") == 0 || name.compare(0, 6, "string") == 0) {
            for (const auto& item : a) checkType(name, item, item->type == Type::text);
            if (name == "string-append") {
                string text;
                for (const auto& item : a) text += item->text;
                return Object::atom(Type::text, std::move(text));
            }
            for (size_t i = 1; i < a.size(); ++i) {
                int comp = a[i - 1]->text.compare(a[i]->text);
                if (!(name == "string>?" ? comp > 0 : name == "string<?" ? comp < 0 : comp == 0))
                    return Object::boolean(false);
            }
            return Object::boolean(true);
        }
        for (const auto& item : a) checkType(name, item, item->isNumber());
        bool real = std::any_of(a.begin(), a.end(), [](const Value& v) { return v->type == Type::real; });
        if (name == "+" || name == "-" || name == "*" || name == "/") {
            long long integer = x->integer;
            double number = x->numeric();
            for (size_t i = 1; i < a.size(); ++i) {
                double rhs = a[i]->numeric();
                long long irhs = a[i]->integer;
                if (name == "/" && rhs == 0) fail("(division by zero) : /");
                if (real) {
                    if (name == "+") number += rhs;
                    else if (name == "-") number -= rhs;
                    else if (name == "*") number *= rhs;
                    else number /= rhs;
                } else {
                    if (name == "+") integer = static_cast<long long>(static_cast<unsigned long long>(integer) + irhs);
                    else if (name == "-") integer = static_cast<long long>(static_cast<unsigned long long>(integer) - irhs);
                    else if (name == "*") integer = static_cast<long long>(static_cast<unsigned long long>(integer) * irhs);
                    else if (irhs != -1) integer /= irhs;
                    else integer = static_cast<long long>(0ULL - static_cast<unsigned long long>(integer));
                }
            }
            return real ? Object::decimal(number) : Object::number(integer);
        }
        for (size_t i = 1; i < a.size(); ++i) {
            double l = a[i - 1]->numeric(), r = a[i]->numeric();
            if (!(name == ">" ? l > r : name == ">=" ? l >= r : name == "<" ? l < r :
                  name == "<=" ? l <= r : l == r)) return Object::boolean(false);
        }
        return Object::boolean(true);
    }
    Value eval(const Value& expr, const Scope& env, bool top = false) {
        Frame frame(depth);
        if (depth > 2500) fail("(evaluation depth exceeded)");
        if (expr->type == Type::symbol) {
            if (auto* value = env->find(expr->text)) return *value;
            if (reserved(expr->text)) {
                auto proc = Object::atom(Type::procedure, expr->text);
                proc->builtin = true;
                return proc;
            }
            fail("(unbound symbol) : " + expr->text);
        }
        if (expr->type != Type::pair) return expr;
        vector<Value> args;
        if (!Object::unpack(expr->rest, args)) show("non-list", expr);
        auto proc = need(eval(expr->first, env));
        if (proc->type != Type::procedure) show("attempt to apply non-function", proc);
        const string& name = proc->text;
        if (proc->builtin && isSpecial(name)) return special(name, args, expr, env, top);
        if (proc->builtin) checkBuiltinArity(name, args.size());
        else exact(name, args.size(), proc->params.size());
        for (auto& arg : args)
            arg = need(eval(arg, env), PROJECT == 2 ? "no return value" : "unbound parameter");
        if (proc->builtin) {
            auto result = builtin(name, args, env);
            return result || top ? result : noValue(expr);
        }
        auto outer = proc->scope.lock();
        auto local = std::make_shared<Environment>(outer ? outer : global);
        for (size_t i = 0; i < args.size(); ++i) local->bindings[proc->params[i]] = args[i];
        auto result = sequence(proc->body, 0, local);
        return result->type == Type::missing ? noValue(expr) : result;
    }
public:
    Evaluator(Reader& input, std::ostream& output) : reader(input), out(output) {}
    ~Evaluator() { global->bindings.clear(); }
    Value evaluate(const Value& expr) {
        auto result = eval(expr, global, true);
        return result ? need(result) : result;
    }
};

class Interpreter {
    std::istream& in;
    std::ostream& out;
public:
    Interpreter(std::istream& input, std::ostream& output) : in(input), out(output) {}
    void run() {
        int test;
        if (!(in >> test)) return;
        while (in.peek() != EOF && in.get() != '\n') {}
        Reader reader(in);
        Evaluator evaluator(reader, out);
        out << "Welcome to OurScheme!\n\n";
        for (;;) {
            out << "> " << std::flush;
            try {
                Value expr = reader.read();
                if (PROJECT == 1 && expr->type == Type::pair && expr->first->isSymbol("exit") &&
                    expr->rest->type == Type::nil) throw Stop{};
                auto result = PROJECT == 1 ? expr : evaluator.evaluate(expr);
                if (result) out << Printer::render(result) << '\n';
            } catch (const Stop&) {
                out << '\n';
                break;
            } catch (const ReadError& err) {
                out << err.what() << '\n';
                if (err.eof) break;
                reader.recover();
            } catch (const EvalError& err) {
                out << err.what() << '\n';
            }
            out << '\n';
        }
        out << "Thanks for using OurScheme!\n";
    }
};
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    scheme::Interpreter(std::cin, std::cout).run();
}
