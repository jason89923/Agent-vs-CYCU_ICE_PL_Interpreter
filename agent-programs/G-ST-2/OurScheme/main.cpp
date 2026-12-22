#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef PROJECT
#define PROJECT 4
#endif

enum class Type { Nil, True, Integer, Real, Text, Error, Symbol, Pair, Procedure };

struct Value;
struct Scope;
using Obj = std::shared_ptr<Value>;
using Env = std::shared_ptr<Scope>;
using List = std::vector<Obj>;

struct Procedure {
    std::vector<std::string> params;
    List body;
};

struct Value {
    Type type;
    std::string text;
    long long integer = 0;
    double real = 0;
    Obj car, cdr;
    std::shared_ptr<Procedure> procedure;

    explicit Value(Type t, const std::string& str = "") : type(t), text(str) {}
    static Obj atom(Type t, const std::string& str = "") {
        return std::make_shared<Value>(t, str);
    }
    static Obj nil() { return atom(Type::Nil); }
    static Obj boolean(bool b) { return atom(b ? Type::True : Type::Nil); }
    static Obj whole(long long n) {
        auto v = atom(Type::Integer);
        v->integer = n;
        return v;
    }
    static Obj decimal(double n) {
        auto v = atom(Type::Real);
        v->real = n;
        return v;
    }
    static Obj pair(const Obj& first, const Obj& rest) {
        auto v = atom(Type::Pair);
        v->car = first;
        v->cdr = rest;
        return v;
    }
    static Obj list(const List& xs, Obj tail = nil()) {
        for (auto it = xs.rbegin(); it != xs.rend(); ++it) tail = pair(*it, tail);
        return tail;
    }
    static bool unpack(Obj x, List& result) {
        while (x->type == Type::Pair) {
            result.push_back(x->car);
            x = x->cdr;
        }
        return x->type == Type::Nil;
    }
    bool number() const { return type == Type::Integer || type == Type::Real; }
    bool string() const { return type == Type::Text || type == Type::Error; }
    bool truth() const { return type != Type::Nil; }
    double numeric() const { return type == Type::Integer ? double(integer) : real; }
};

class Printer {
public:
    static std::string render(const Obj& obj) {
        std::ostringstream stream;
        print(stream, obj);
        return stream.str();
    }
    static void print(std::ostream& out, Obj obj, int depth = 0) {
        switch (obj->type) {
            case Type::Nil: out << "nil"; break;
            case Type::True: out << "#t"; break;
            case Type::Integer: out << obj->integer; break;
            case Type::Real: out << std::fixed << std::setprecision(3) << obj->real; break;
            case Type::Text:
            case Type::Error: out << '"' << obj->text << '"'; break;
            case Type::Symbol: out << obj->text; break;
            case Type::Procedure: out << "#<procedure " << obj->text << '>'; break;
            case Type::Pair:
                out << "( ";
                print(out, obj->car, depth + 1);
                obj = obj->cdr;
                while (obj->type == Type::Pair) {
                    out << '\n' << std::string((depth + 1) * 2, ' ');
                    print(out, obj->car, depth + 1);
                    obj = obj->cdr;
                }
                if (obj->type != Type::Nil) {
                    const std::string indent((depth + 1) * 2, ' ');
                    out << '\n' << indent << ".\n" << indent;
                    print(out, obj, depth + 1);
                }
                out << '\n' << std::string(depth * 2, ' ') << ')';
                break;
        }
    }
};

class ReadError : public std::runtime_error {
public:
    const bool eof;
    ReadError(const std::string& message, bool end = false)
        : std::runtime_error(message), eof(end) {}
};

class Scanner {
public:
    enum class Kind { Open, Close, Dot, Quote, Atom };
    struct Token {
        Kind kind;
        int line, col;
        std::string spelling;
        Obj value;
    };

private:
    std::istream& in;
    int line = 1, col = 1;
    bool afterExpression = false;

    int get() {
        int c = in.get();
        if (c == '\n') { ++line; col = 1; }
        else if (c != EOF) ++col;
        return c;
    }
    static bool separator(int c) {
        return c == EOF || std::isspace(c) || c == '(' || c == ')' ||
               c == '\'' || c == '"' || c == ';';
    }
    void skip() {
        while (true) {
            int c = in.peek();
            if (c == ';') {
                while (in.peek() != EOF && in.peek() != '\n') get();
            } else if (c != EOF && std::isspace(c)) {
                get();
                if (afterExpression && c == '\n') {
                    line = 1;
                    afterExpression = false;
                }
            } else break;
        }
        afterExpression = false;
    }
    static Obj classify(const std::string& s) {
        if (s == "nil" || s == "#f") return Value::nil();
        if (s == "t" || s == "#t") return Value::boolean(true);
        size_t i = s[0] == '+' || s[0] == '-' ? 1 : 0;
        bool dot = false, digit = false;
        for (; i < s.size(); ++i) {
            if (s[i] >= '0' && s[i] <= '9') digit = true;
            else if (s[i] == '.' && !dot) dot = true;
            else return Value::atom(Type::Symbol, s);
        }
        if (!digit) return Value::atom(Type::Symbol, s);
        if (dot) return Value::decimal(std::strtod(s.c_str(), nullptr));
        return Value::whole(std::strtoll(s.c_str(), nullptr, 10));
    }

public:
    explicit Scanner(std::istream& input) : in(input) {}
    void success() {
        line = col = 1;
        afterExpression = true;
    }
    void recover() {
        while (in.peek() != EOF && in.peek() != '\n') get();
        if (in.peek() == '\n') get();
        line = col = 1;
        afterExpression = false;
    }
    static std::string location(int line, int col) {
        return "Line " + std::to_string(line) + " Column " + std::to_string(col);
    }
    Token next() {
        skip();
        Token t{Kind::Atom, line, col, "", nullptr};
        int c = get();
        if (c == EOF) throw ReadError("ERROR (no more input) : END-OF-FILE encountered", true);
        t.spelling += char(c);
        switch (c) {
            case '(': t.kind = Kind::Open; return t;
            case ')': t.kind = Kind::Close; return t;
            case '\'': t.kind = Kind::Quote; return t;
            case '"': {
                std::string value;
                while (in.peek() != '\n' && in.peek() != '\r' && in.peek() != EOF) {
                    c = get();
                    if (c == '"') {
                        t.value = Value::atom(Type::Text, value);
                        return t;
                    }
                    if (c == '\\') {
                        switch (in.peek()) {
                            case 'n': get(); c = '\n'; break;
                            case 't': get(); c = '\t'; break;
                            case '"': c = get(); break;
                            case '\\': c = get(); break;
                        }
                    }
                    value += char(c);
                }
                throw ReadError("ERROR (no closing quote) : END-OF-LINE encountered at " +
                                location(line, col));
            }
        }
        while (!separator(in.peek())) t.spelling += char(get());
        if (t.spelling == ".") t.kind = Kind::Dot;
        else t.value = classify(t.spelling);
        return t;
    }
};

class Parser {
    Scanner scanner;
    using Kind = Scanner::Kind;
    using Token = Scanner::Token;

    static void unexpected(const Token& t, bool close = false) {
        throw ReadError("ERROR (unexpected token) : " +
                        std::string(close ? "')'" : "atom or '('") +
                        " expected when token at " + Scanner::location(t.line, t.col) +
                        " is >>" + t.spelling + "<<");
    }
    Obj expression(const Token& t) {
        if (t.kind == Kind::Atom) return t.value;
        if (t.kind == Kind::Quote)
            return Value::list({Value::atom(Type::Symbol, "quote"), expression(scanner.next())});
        if (t.kind != Kind::Open) unexpected(t);
        Token item = scanner.next();
        if (item.kind == Kind::Close) return Value::nil();
        List items{expression(item)};
        for (;;) {
            item = scanner.next();
            if (item.kind == Kind::Close) return Value::list(items);
            if (item.kind == Kind::Dot) {
                auto tail = expression(scanner.next());
                const Token end = scanner.next();
                if (end.kind != Kind::Close) unexpected(end, true);
                return Value::list(items, tail);
            }
            items.push_back(expression(item));
        }
    }

public:
    explicit Parser(std::istream& input) : scanner(input) {}
    Obj read() {
        try {
            auto obj = expression(scanner.next());
            scanner.success();
            return obj;
        } catch (const ReadError& e) {
            if (!e.eof) scanner.recover();
            throw;
        }
    }
};

struct Scope {
    std::unordered_map<std::string, Obj> vars;
    Env parent;
    explicit Scope(Env enclosing = nullptr) : parent(enclosing) {}
    Obj* find(const std::string& name) {
        for (auto cursor = this; cursor; cursor = cursor->parent.get()) {
            auto it = cursor->vars.find(name);
            if (it != cursor->vars.end()) return &it->second;
        }
        return nullptr;
    }
};

class EvalError : public std::runtime_error {
public:
    explicit EvalError(const std::string& msg) : std::runtime_error(msg) {}
};

class Evaluator {
    struct Arity { size_t minimum, maximum; };
    const size_t any = std::numeric_limits<size_t>::max();
    std::unordered_map<std::string, Arity> arities;
    std::unordered_map<std::string, Obj> builtins;
    Env globals = std::make_shared<Scope>();
    Parser& parser;
    std::ostream& out;
    bool verbose = true;
    bool exited = false;
    bool announced = false;

    [[noreturn]] static void error(const std::string& type, const std::string& detail = "") {
        throw EvalError("ERROR (" + type + ")" + (detail.empty() ? "" : " : " + detail));
    }
    [[noreturn]] static void error(const std::string& type, const Obj& value) {
        error(type, Printer::render(value));
    }
    static std::string upper(std::string s) {
        for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }
    void add(const std::string& name, size_t min, size_t max) {
        arities.emplace(name, Arity{min, max});
        builtins.emplace(name, Value::atom(Type::Procedure, name));
    }
    bool variable(const Obj& o) const {
        return o->type == Type::Symbol && !builtins.count(o->text);
    }
    bool parameters(const List& xs, std::vector<std::string>& names) const {
        for (const auto& x : xs) {
            if (!variable(x)) return false;
            names.push_back(x->text);
        }
        return true;
    }
    static Obj function(const std::string& name, std::vector<std::string> params,
                        const List& form, size_t start) {
        auto fn = Value::atom(Type::Procedure, name);
        fn->procedure = std::make_shared<Procedure>(
            Procedure{std::move(params), List(form.begin() + start, form.end())});
        return fn;
    }
    void announce(const std::string& msg) {
        announced = true;
        if (verbose) out << msg << '\n';
    }
    Obj sequence(const List& xs, size_t first, const Env& env) {
        Obj result;
        for (size_t i = first; i < xs.size() && !exited; ++i) result = eval(xs[i], env);
        return result;
    }
    Obj required(const Obj& object, const Env& env, const std::string& reason) {
        auto result = eval(object, env);
        if (!result) error(PROJECT == 2 ? "no return value" : reason, object);
        return result;
    }
    static bool equivalent(const Obj& a, const Obj& b, bool deep) {
        if (a == b) return true;
        if (a->type != b->type && !(deep && a->string() && b->string())) return false;
        switch (a->type) {
            case Type::Pair:
                return deep && equivalent(a->car, b->car, true) && equivalent(a->cdr, b->cdr, true);
            case Type::Text:
            case Type::Error: return deep && a->text == b->text;
            case Type::Symbol: return a->text == b->text;
            case Type::Integer: return a->integer == b->integer;
            case Type::Real: return a->real == b->real;
            case Type::Nil:
            case Type::True: return true;
            case Type::Procedure: return false;
        }
        return false;
    }
    static bool relation(const std::string& op, int cmp) {
        if (op == ">" || op == "string>?") return cmp > 0;
        if (op == "<" || op == "string<?") return cmp < 0;
        if (op == ">=") return cmp >= 0;
        if (op == "<=") return cmp <= 0;
        return cmp == 0;
    }
    Obj compute(const std::string& op, const List& args, bool floating) {
        if (op == "+" || op == "-" || op == "*" || op == "/") {
            double result = args[0]->numeric();
            for (size_t i = 1; i < args.size(); ++i) {
                const double n = args[i]->numeric();
                if (op == "+") result += n;
                else if (op == "-") result -= n;
                else if (op == "*") result *= n;
                else {
                    if (n == 0) error("division by zero", op);
                    result = floating ? result / n : std::trunc(result / n);
                }
            }
            if (floating) return Value::decimal(result);
            if (result >= double(std::numeric_limits<long long>::max()) ||
                result < double(std::numeric_limits<long long>::min()) || !std::isfinite(result))
                error("integer overflow", op);
            return Value::whole(static_cast<long long>(result));
        }
        if (op == "string-append") {
            std::string result;
            for (const auto& arg : args) result += arg->text;
            return Value::atom(Type::Text, result);
        }
        const bool strings = op.compare(0, 6, "string") == 0;
        for (size_t i = 1; i < args.size(); ++i) {
            int cmp;
            if (strings) cmp = args[i - 1]->text.compare(args[i]->text);
            else {
                const double lhs = args[i - 1]->numeric(), rhs = args[i]->numeric();
                cmp = (lhs > rhs) - (lhs < rhs);
            }
            if (!relation(op, cmp)) return Value::boolean(false);
        }
        return Value::boolean(true);
    }
    Obj special(const std::string& name, const Obj& expr, const List& args,
                const Env& env) {
        const auto format = [&]() { error(upper(name) + " format", expr); };
        if (name == "define" || name == "set!") {
            if (args.size() == 2 && variable(args[0])) {
                const auto& symbol = args[0]->text;
                auto val = required(args[1], env, "no return value");
                if (name == "set!") {
                    Obj* target = env->find(symbol);
                    if (target) *target = val;
                    else globals->vars[symbol] = val;
                    return val;
                }
                globals->vars[symbol] = val;
                announce(symbol + " defined");
            } else {
                List signature;
                std::vector<std::string> names;
                if (PROJECT < 3 || name != "define" || args.size() < 2 ||
                    !Value::unpack(args[0], signature) || signature.empty() ||
                    !parameters(signature, names)) format();
                const std::string symbol = names.front();
                names.erase(names.begin());
                globals->vars[symbol] = function(symbol, std::move(names), args, 1);
                announce(symbol + " defined");
            }
            return nullptr;
        }
        if (name == "lambda") {
            List items;
            std::vector<std::string> params;
            if (args.size() < 2 || !Value::unpack(args[0], items) || !parameters(items, params))
                format();
            return function("lambda", std::move(params), args, 1);
        }
        if (name == "let") {
            List bindings;
            std::vector<List> definitions;
            if (args.size() < 2 || !Value::unpack(args[0], bindings)) format();
            for (const auto& entry : bindings) {
                List pair;
                if (!Value::unpack(entry, pair) || pair.size() != 2 || !variable(pair[0])) format();
                definitions.push_back(std::move(pair));
            }
            auto local = std::make_shared<Scope>(env);
            for (const auto& def : definitions)
                local->vars[def[0]->text] = required(def[1], env, "no return value");
            return sequence(args, 1, local);
        }
        if (name == "cond") {
            std::vector<List> clauses;
            if (args.empty()) format();
            for (const auto& arg : args) {
                List clause;
                if (!Value::unpack(arg, clause) || clause.size() < 2) format();
                clauses.push_back(std::move(clause));
            }
            for (size_t i = 0; i < clauses.size(); ++i) {
                const auto& test = clauses[i][0];
                if ((i + 1 == clauses.size() && test->type == Type::Symbol && test->text == "else") ||
                    required(test, env, "unbound test-condition")->truth())
                    return sequence(clauses[i], 1, env);
            }
            return nullptr;
        }
        const auto arity = arities.at(name);
        if (args.size() < arity.minimum || args.size() > arity.maximum)
            error("incorrect number of arguments", name);
        if (name == "quote") return args[0];
        if (name == "begin") return sequence(args, 0, env);
        if (name == "if") {
            if (required(args[0], env, "unbound test-condition")->truth()) return eval(args[1], env);
            return args.size() == 3 ? eval(args[2], env) : nullptr;
        }
        if (name == "and" || name == "or") {
            Obj current;
            for (const auto& arg : args) {
                current = required(arg, env, "unbound condition");
                if (current->truth() == (name == "or")) return current;
            }
            return current;
        }
        if (name == "clean-environment") {
            globals->vars.clear();
            announce("environment cleaned");
            return nullptr;
        }
        if (name == "exit") {
            exited = true;
            return nullptr;
        }
        const bool strings = name == "string-append" || name == "string>?" || name == "string<?" ||
                             name == "string=?";
        const bool numbers = name == "+" || name == "-" || name == "*" || name == "/" ||
                             name == ">" || name == "<" || name == ">=" || name == "<=" || name == "=";
        List values;
        bool floating = false;
        for (const auto& arg : args) {
            auto val = required(arg, env, "unbound parameter");
            if (((strings || name == "display-string" || name == "create-error-object") && !val->string()) ||
                ((numbers || name == "number->string") && !val->number()) ||
                ((name == "car" || name == "cdr") && val->type != Type::Pair) ||
                (name == "symbol->string" && val->type != Type::Symbol))
                error(name + " with incorrect argument type", val);
            floating |= val->type == Type::Real;
            values.push_back(val);
        }
        if (numbers || strings) return compute(name, values, floating);
        if (name == "list") return Value::list(values);
        if (name == "cons") return Value::pair(values[0], values[1]);
        if (name == "eqv?" || name == "equal?")
            return Value::boolean(equivalent(values[0], values[1], name == "equal?"));
        if (name == "verbose?") return Value::boolean(verbose);
        if (name == "newline") {
            out << '\n';
            return Value::nil();
        }
        if (name == "read") {
            try {
                return parser.read();
            } catch (const ReadError& e) {
                return Value::atom(Type::Error, e.what());
            }
        }
        const auto& v = values[0];
        if (name == "car") return v->car;
        if (name == "cdr") return v->cdr;
        if (name == "not" || name == "null?") return Value::boolean(!v->truth());
        if (name == "pair?") return Value::boolean(v->type == Type::Pair);
        if (name == "atom?") return Value::boolean(v->type != Type::Pair);
        if (name == "list?") {
            List list;
            return Value::boolean(v->type == Type::Pair && Value::unpack(v, list));
        }
        if (name == "integer?") return Value::boolean(v->type == Type::Integer);
        if (name == "number?" || name == "real?") return Value::boolean(v->number());
        if (name == "string?") return Value::boolean(v->string());
        if (name == "boolean?") return Value::boolean(v->type == Type::True || v->type == Type::Nil);
        if (name == "symbol?") return Value::boolean(v->type == Type::Symbol);
        if (name == "verbose") {
            verbose = v->truth();
            return Value::boolean(verbose);
        }
        if (name == "create-error-object") return Value::atom(Type::Error, v->text);
        if (name == "error-object?") return Value::boolean(v->type == Type::Error);
        if (name == "write") {
            Printer::print(out, v);
            return v;
        }
        if (name == "display-string") {
            out << v->text;
            return v;
        }
        if (name == "number->string" || name == "symbol->string")
            return Value::atom(Type::Text, Printer::render(v));
        if (name == "eval") return eval(v, globals, true);
        throw std::logic_error("unimplemented primitive: " + name);
    }
    Obj eval(const Obj& expr, const Env& env, bool top = false) {
        if (expr->type == Type::Symbol) {
            if (const auto binding = env->find(expr->text)) return *binding;
            const auto it = builtins.find(expr->text);
            if (it != builtins.end()) return it->second;
            error("unbound symbol", expr);
        }
        if (expr->type != Type::Pair) return expr;
        List args;
        if (!Value::unpack(expr->cdr, args)) error("non-list", expr);
        const auto op = required(expr->car, env, "no return value");
        if (op->type != Type::Procedure) error("attempt to apply non-function", op);
        if (!op->procedure) {
            if (!top && (op->text == "define" || op->text == "exit" || op->text == "clean-environment"))
                error("level of " + upper(op->text));
            auto result = special(op->text, expr, args, env);
            if (!result && PROJECT == 2 && !announced && !exited) error("no return value", expr);
            return result;
        }
        const auto& fn = *op->procedure;
        if (args.size() != fn.params.size())
            error("incorrect number of arguments", op->text);
        auto local = std::make_shared<Scope>(globals);
        for (size_t i = 0; i < args.size(); ++i)
            local->vars[fn.params[i]] = required(args[i], env, "unbound parameter");
        return sequence(fn.body, 0, local);
    }

public:
    Evaluator(Parser& input, std::ostream& output) : parser(input), out(output) {
        for (const auto& name : {"quote", "car", "cdr", "atom?", "pair?", "list?", "null?", "integer?",
             "real?", "number?", "string?", "boolean?", "symbol?", "not"}) add(name, 1, 1);
        for (const auto& name : {"cons", "eqv?", "equal?"}) add(name, 2, 2);
        for (const auto& name : {"+", "-", "*", "/", ">", ">=", "<", "<=", "=", "string>?",
             "string<?", "string=?", "string-append", "and", "or"}) add(name, 2, any);
        add("list", 0, any);
        add("begin", 1, any);
        add("cond", 1, any);
        add("if", 2, 3);
        add("define", 2, any);
        add("clean-environment", 0, 0);
        add("exit", 0, 0);
        if (PROJECT >= 3) {
            add("let", 2, any);
            add("lambda", 2, any);
            add("verbose", 1, 1);
            add("verbose?", 0, 0);
        }
        if (PROJECT >= 4) {
            for (const auto& name : {"write", "display-string", "symbol->string", "number->string",
                 "create-error-object", "error-object?", "eval"}) add(name, 1, 1);
            add("read", 0, 0);
            add("newline", 0, 0);
            add("set!", 2, 2);
        }
    }
    Obj run(const Obj& expr) {
        announced = false;
        auto value = eval(expr, globals, true);
        if (!value && !announced && !exited) error("no return value", expr);
        return value;
    }
    bool done() const { return exited; }
};

class Interpreter {
    static bool isExit(const Obj& obj) {
        return obj->type == Type::Pair && obj->car->type == Type::Symbol &&
               obj->car->text == "exit" && obj->cdr->type == Type::Nil;
    }

public:
    void run(std::istream& input, std::ostream& out) {
        int testNumber;
        if (!(input >> testNumber)) return;
        input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        Parser parser(input);
        Evaluator evaluator(parser, out);
        out << "Welcome to OurScheme!\n\n";
        while (true) {
            out << "> ";
            try {
                auto value = parser.read();
                if (isExit(value)) break;
                if (PROJECT != 1) value = evaluator.run(value);
                if (evaluator.done()) break;
                if (value) {
                    Printer::print(out, value);
                    out << '\n';
                }
            } catch (const ReadError& e) {
                out << e.what() << '\n';
                if (e.eof) {
                    out << "Thanks for using OurScheme!\n";
                    return;
                }
            } catch (const EvalError& e) {
                out << e.what() << '\n';
            }
            out << '\n';
        }
        out << "\nThanks for using OurScheme!\n";
    }
};

int main() {
    Interpreter().run(std::cin, std::cout);
}
