#define PROJECT 4

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace scheme {

struct Node;
struct Scope;
using Value = std::shared_ptr<Node>;
using Environment = std::shared_ptr<Scope>;
using Values = std::vector<Value>;

enum class Kind { Nil, True, Integer, Real, String, Symbol, Pair, Primitive, Closure, Error, Silent };

struct Scope {
    Environment parent;
    std::unordered_map<std::string, Value> bindings;
    explicit Scope(Environment outer) : parent(std::move(outer)) {}
};

struct Node {
    Kind kind;
    std::string text;
    long long integer = 0;
    double real = 0;
    Value first, rest;
    std::weak_ptr<Scope> scope;
    std::vector<std::string> parameters;
    Values body;

    explicit Node(Kind type, std::string spelling = {})
        : kind(type), text(std::move(spelling)) {}

    static Value nil() {
        static const Value value = std::make_shared<Node>(Kind::Nil);
        return value;
    }

    static Value boolean(bool truth) {
        static const Value yes = std::make_shared<Node>(Kind::True);
        return truth ? yes : nil();
    }

    static Value number(long long n) {
        auto value = std::make_shared<Node>(Kind::Integer);
        value->integer = n;
        return value;
    }

    static Value number(double n) {
        auto value = std::make_shared<Node>(Kind::Real);
        value->real = n;
        return value;
    }

    static Value cons(Value first, Value rest) {
        auto value = std::make_shared<Node>(Kind::Pair);
        value->first = std::move(first);
        value->rest = std::move(rest);
        return value;
    }

    static Value list(const Values &items, Value tail = nil()) {
        for (auto it = items.rbegin(); it != items.rend(); ++it)
            tail = cons(*it, std::move(tail));
        return tail;
    }

    static bool unpack(Value value, Values &items) {
        while (value->kind == Kind::Pair) {
            items.push_back(value->first);
            value = value->rest;
        }
        return value->kind == Kind::Nil;
    }
};

class Printer {
    static void print(std::ostream &out, Value value, std::size_t indent) {
        if (value->kind != Kind::Pair) {
            out << atom(value);
            return;
        }
        out << "( ";
        print(out, value->first, indent + 2);
        value = value->rest;
        const std::string padding(indent + 2, ' ');
        while (value->kind == Kind::Pair) {
            out << '\n' << padding;
            print(out, value->first, indent + 2);
            value = value->rest;
        }
        if (value->kind != Kind::Nil) {
            out << '\n' << padding << ".\n" << padding;
            print(out, value, indent + 2);
        }
        out << '\n' << std::string(indent, ' ') << ')';
    }

public:
    static std::string atom(const Value &value) {
        switch (value->kind) {
        case Kind::Nil: return "nil";
        case Kind::True: return "#t";
        case Kind::Integer: return std::to_string(value->integer);
        case Kind::Real: {
            std::ostringstream result;
            result << std::fixed << std::setprecision(3) << value->real;
            return result.str();
        }
        case Kind::String:
        case Kind::Error: return '"' + value->text + '"';
        case Kind::Primitive:
        case Kind::Closure: return "#<procedure " + value->text + '>';
        default: return value->text;
        }
    }

    static void write(std::ostream &out, const Value &value) {
        print(out, value, 0);
    }

    static std::string render(const Value &value) {
        std::ostringstream out;
        write(out, value);
        return out.str();
    }
};

struct ReadError {
    enum Type { Eof, Unclosed, ExpectedExpression, ExpectedClose };
    Type type;
    int line = 0, column = 0;
    std::string token;

    std::string message(bool fromRead = false) const {
        if (type == Eof)
            return fromRead ? "ERROR : END-OF-FILE encountered when there should be more input"
                            : "ERROR (no more input) : END-OF-FILE encountered";
        const std::string where = "Line " + std::to_string(line) +
                                  " Column " + std::to_string(column);
        if (type == Unclosed)
            return "ERROR (no closing quote) : END-OF-LINE encountered at " + where;
        return std::string("ERROR (unexpected token) : ") +
               (type == ExpectedClose ? "')'" : "atom or '('") +
               " expected when token at " + where + " is >>" + token + "<<";
    }
};

class Reader {
    enum class Type { Open, Close, Dot, Quote, Atom, Eof };
    struct Token {
        Type type;
        int line, column;
        std::string raw;
        Value value;
    };

    std::istream &input;
    int line = 1, column = 1;

    int take() {
        int ch = input.get();
        if (ch == '\n') {
            ++line;
            column = 1;
        } else if (ch != EOF) {
            ++column;
        }
        return ch;
    }

    static bool space(int ch) {
        return ch != EOF && std::isspace(static_cast<unsigned char>(ch));
    }

    static bool separator(int ch) {
        return ch == EOF || space(ch) || ch == '(' || ch == ')' ||
               ch == '\'' || ch == '"' || ch == ';';
    }

    void discardLine() {
        while (input.peek() != EOF && take() != '\n') {}
    }

    static Value classify(const std::string &word) {
        if (word == "nil" || word == "#f") return Node::nil();
        if (word == "t" || word == "#t") return Node::boolean(true);
        std::size_t i = word.front() == '+' || word.front() == '-';
        bool decimal = false, digit = false;
        for (; i < word.size(); ++i) {
            const char ch = word[i];
            if (ch >= '0' && ch <= '9') digit = true;
            else if (ch == '.' && !decimal) decimal = true;
            else break;
        }
        if (digit && i == word.size()) {
            if (decimal) return Node::number(std::strtod(word.c_str(), nullptr));
            return Node::number(std::strtoll(word.c_str(), nullptr, 10));
        }
        return std::make_shared<Node>(Kind::Symbol, word);
    }

    Token next() {
        while (true) {
            const int ch = input.peek();
            if (space(ch)) take();
            else if (ch == ';') discardLine();
            else break;
        }
        Token token{Type::Atom, line, column, {}, {}};
        const int ch = take();
        if (ch == EOF) {
            token.type = Type::Eof;
            return token;
        }
        token.raw += static_cast<char>(ch);
        if (ch == '(') token.type = Type::Open;
        else if (ch == ')') token.type = Type::Close;
        else if (ch == '\'') token.type = Type::Quote;
        else if (ch == '"') {
            std::string decoded;
            for (;;) {
                int next = input.peek();
                if (next == '\n' || next == '\r' || next == EOF)
                    throw ReadError{ReadError::Unclosed, line, column, {}};
                take();
                token.raw += static_cast<char>(next);
                if (next == '"') break;
                if (next == '\\') {
                    int escaped = input.peek();
                    if (escaped == 'n' || escaped == 't' || escaped == '"' || escaped == '\\') {
                        take();
                        token.raw += static_cast<char>(escaped);
                        next = escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped;
                    }
                }
                decoded += static_cast<char>(next);
            }
            token.value = std::make_shared<Node>(Kind::String, std::move(decoded));
        } else {
            while (!separator(input.peek())) token.raw += static_cast<char>(take());
            if (token.raw == ".") token.type = Type::Dot;
            else token.value = classify(token.raw);
        }
        return token;
    }

    [[noreturn]] static void unexpected(const Token &token, ReadError::Type why) {
        if (token.type == Type::Eof) throw ReadError{ReadError::Eof, 0, 0, {}};
        throw ReadError{why, token.line, token.column, token.raw};
    }

    Value parse(Token token) {
        switch (token.type) {
        case Type::Atom: return token.value;
        case Type::Quote:
            return Node::list({std::make_shared<Node>(Kind::Symbol, "quote"), parse(next())});
        case Type::Open: {
            Values items;
            Token current = next();
            while (current.type != Type::Close) {
                if (current.type == Type::Dot && !items.empty()) {
                    auto tail = parse(next());
                    auto close = next();
                    if (close.type != Type::Close)
                        unexpected(close, ReadError::ExpectedClose);
                    return Node::list(items, std::move(tail));
                }
                items.push_back(parse(std::move(current)));
                current = next();
            }
            return Node::list(items);
        }
        default: unexpected(token, ReadError::ExpectedExpression);
        }
    }

    void finishExpression() {
        line = column = 1;
        while (space(input.peek()) && input.peek() != '\n') take();
        if (input.peek() == ';' || input.peek() == '\n') {
            discardLine();
            line = column = 1;
        }
    }

public:
    explicit Reader(std::istream &source) : input(source) {}

    Value read() {
        try {
            auto result = parse(next());
            finishExpression();
            return result;
        } catch (const ReadError &error) {
            if (error.type != ReadError::Eof) discardLine();
            line = column = 1;
            throw;
        }
    }

};

struct EvalError {
    std::string message;
};

struct Exit {};

class Evaluator {
    enum class InputType { Any, Pair, Number, String, Symbol, IntegerOrReal };
    struct Primitive {
        int minimum, maximum;
        InputType type;
        Value value;
    };

    Reader &reader;
    std::ostream &out;
    std::unordered_map<std::string, Primitive> primitives;
    std::unordered_map<std::string, Value> globals;
    bool verbose = true;
    int depth = 0;

    struct Depth {
        int &active;
        explicit Depth(int &count) : active(count) { ++active; }
        ~Depth() { --active; }
    };

    static bool isSymbol(const Value &value, const std::string &text) {
        return value->kind == Kind::Symbol && value->text == text;
    }

    static bool truth(const Value &value) { return value->kind != Kind::Nil; }

    static bool numeric(const Value &value) {
        return value->kind == Kind::Integer || value->kind == Kind::Real;
    }

    static bool stringlike(const Value &value) {
        return value->kind == Kind::String || value->kind == Kind::Error;
    }

    static bool proper(Value value) {
        while (value->kind == Kind::Pair) value = value->rest;
        return value->kind == Kind::Nil;
    }

    static long double number(const Value &value) {
        return value->kind == Kind::Integer ? static_cast<long double>(value->integer)
                                            : static_cast<long double>(value->real);
    }

    static bool equal(const Value &a, const Value &b, bool deep) {
        if (a == b) return true;
        if (deep && stringlike(a) && stringlike(b)) return a->text == b->text;
        if (a->kind != b->kind) return false;
        switch (a->kind) {
        case Kind::Nil:
        case Kind::True: return true;
        case Kind::Integer: return a->integer == b->integer;
        case Kind::Real: return a->real == b->real;
        case Kind::Symbol: return a->text == b->text;
        case Kind::Pair: return deep && equal(a->first, b->first, true) &&
                                       equal(a->rest, b->rest, true);
        default: return false;
        }
    }

    static bool accepts(InputType type, const Value &value) {
        switch (type) {
        case InputType::Pair: return value->kind == Kind::Pair;
        case InputType::Number:
        case InputType::IntegerOrReal: return numeric(value);
        case InputType::String: return stringlike(value);
        case InputType::Symbol: return value->kind == Kind::Symbol;
        default: return true;
        }
    }

    [[noreturn]] static void fail(const std::string &category, const std::string &detail = {}) {
        throw EvalError{"ERROR (" + category + ")" + (detail.empty() ? "" : " : " + detail)};
    }

    [[noreturn]] static void fail(const std::string &category, const Value &detail) {
        fail(category, Printer::render(detail));
    }

    static std::string upper(std::string name) {
        for (auto &ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return name;
    }

    void add(const std::string &name, int min, int max, InputType type = InputType::Any) {
        primitives.emplace(name, Primitive{min, max, type,
                           std::make_shared<Node>(Kind::Primitive, name)});
    }

    bool bindable(const Value &value) const {
        return value->kind == Kind::Symbol && primitives.count(value->text) == 0;
    }

    Value lookup(const std::string &name, Environment env) const {
        for (; env; env = env->parent) {
            const auto local = env->bindings.find(name);
            if (local != env->bindings.end()) return local->second;
        }
        const auto global = globals.find(name);
        if (global != globals.end()) return global->second;
        const auto native = primitives.find(name);
        if (native != primitives.end()) return native->second.value;
        fail("unbound symbol", name);
    }

    static bool noValue(const Value &value) {
        return !value || value->kind == Kind::Silent;
    }

    Value require(const Value &expr, const Environment &env, const std::string &context) {
        auto value = eval(expr, env, false);
        if (noValue(value)) fail(context, expr);
        return value;
    }

    Value sequence(const Values &code, std::size_t start, const Environment &env) {
        Value result;
        for (; start < code.size(); ++start) result = eval(code[start], env, false);
        return result;
    }

    Value closure(const std::string &name, const Values &params, const Values &code,
                  const Environment &env) const {
        auto function = std::make_shared<Node>(Kind::Closure, name);
        function->scope = env;
        for (const auto &param : params) function->parameters.push_back(param->text);
        function->body = code;
        return function;
    }

    Value assignment(const std::string &name, const Value &expr, const Values &args,
                     const Environment &env) {
        const auto format = upper(name) + " format";
        const bool defining = name == "define";
        if (args.size() == 2 && bindable(args[0])) {
            auto value = require(args[1], env, "no return value");
            const auto &symbol = args[0]->text;
            if (!defining) {
                for (auto local = env; local; local = local->parent) {
                    auto binding = local->bindings.find(symbol);
                    if (binding != local->bindings.end()) {
                        binding->second = value;
                        return value;
                    }
                }
            }
            globals[symbol] = value;
            if (!defining) return value;
            if (verbose) out << symbol << " defined\n";
            return std::make_shared<Node>(Kind::Silent);
        }
        if (PROJECT >= 3 && defining && args.size() >= 2 && args[0]->kind == Kind::Pair) {
            Values form;
            if (Node::unpack(args[0], form) &&
                std::all_of(form.begin(), form.end(), [this](const Value &v) { return bindable(v); })) {
                const auto &symbol = form.front()->text;
                globals[symbol] = closure(symbol, Values(form.begin() + 1, form.end()),
                                          Values(args.begin() + 1, args.end()), env);
                if (verbose) out << symbol << " defined\n";
                return std::make_shared<Node>(Kind::Silent);
            }
        }
        fail(format, expr);
    }

    Value localForm(const std::string &name, const Value &expr, const Values &args,
                    const Environment &env) {
        const auto format = upper(name) + " format";
        Values form;
        if (args.size() < 2 || !Node::unpack(args[0], form)) fail(format, expr);
        if (name == "lambda") {
            for (const auto &param : form) if (!bindable(param)) fail(format, expr);
            return closure("lambda", form, Values(args.begin() + 1, args.end()), env);
        }
        std::vector<Values> bindings(form.size());
        for (std::size_t i = 0; i < form.size(); ++i) {
            if (!Node::unpack(form[i], bindings[i]) || bindings[i].size() != 2 ||
                !bindable(bindings[i][0])) fail(format, expr);
        }
        auto local = std::make_shared<Scope>(env);
        for (const auto &binding : bindings)
            local->bindings[binding[0]->text] = require(binding[1], env, "no return value");
        return sequence(args, 1, local);
    }

    Value conditional(const Value &expr, const Values &args, const Environment &env) {
        if (args.empty()) fail("COND format", expr);
        std::vector<Values> clauses(args.size());
        for (std::size_t i = 0; i < args.size(); ++i)
            if (!Node::unpack(args[i], clauses[i]) || clauses[i].size() < 2)
                fail("COND format", expr);
        for (std::size_t i = 0; i < clauses.size(); ++i) {
            const auto &clause = clauses[i];
            if ((i + 1 == clauses.size() && isSymbol(clause[0], "else")) ||
                truth(require(clause[0], env, "unbound test-condition")))
                return sequence(clause, 1, env);
        }
        return {};
    }

    static Value math(const std::string &name, const Values &args) {
        const bool allIntegers = std::all_of(args.begin(), args.end(),
            [](const Value &v) { return v->kind == Kind::Integer; });
        long double result = number(args.front());
        for (std::size_t i = 1; i < args.size(); ++i) {
            const auto right = number(args[i]);
            if (name == "+") result += right;
            else if (name == "-") result -= right;
            else if (name == "*") result *= right;
            else {
                if (right == 0) fail("division by zero", "/");
                result /= right;
                if (allIntegers) result = std::trunc(result);
            }
        }
        const auto min = static_cast<long double>(std::numeric_limits<long long>::min());
        if (allIntegers && result >= min && result < -min)
            return Node::number(static_cast<long long>(result));
        return Node::number(static_cast<double>(result));
    }

    static Value compare(const std::string &name, const Values &args) {
        for (std::size_t i = 1; i < args.size(); ++i) {
            const auto &a = args[i - 1], &b = args[i];
            bool pass;
            if (name == "string>?") pass = a->text > b->text;
            else if (name == "string<?") pass = a->text < b->text;
            else if (name == "string=?") pass = a->text == b->text;
            else if (name == ">") pass = number(a) > number(b);
            else if (name == ">=") pass = number(a) >= number(b);
            else if (name == "<") pass = number(a) < number(b);
            else if (name == "<=") pass = number(a) <= number(b);
            else pass = number(a) == number(b);
            if (!pass) return Node::nil();
        }
        return Node::boolean(true);
    }

    Value apply(const std::string &name, const Values &args, const Environment &env) {
        if (name == "list") return Node::list(args);
        if (name == "clean-environment") {
            globals.clear();
            if (verbose) out << "environment cleaned\n";
            return std::make_shared<Node>(Kind::Silent);
        }
        if (name == "exit") throw Exit{};
        if (name == "verbose?") return Node::boolean(verbose);
        if (name == "newline") {
            out << '\n';
            return Node::nil();
        }
        if (name == "read") {
            try {
                return reader.read();
            } catch (const ReadError &error) {
                return std::make_shared<Node>(Kind::Error, error.message(true));
            }
        }
        const auto &a = args.front();
        if (name == "cons") return Node::cons(a, args[1]);
        if (name == "car") return a->first;
        if (name == "cdr") return a->rest;
        if (name == "not") return Node::boolean(!truth(a));
        if (name == "atom?") return Node::boolean(a->kind != Kind::Pair);
        if (name == "pair?") return Node::boolean(a->kind == Kind::Pair);
        if (name == "list?") return Node::boolean(proper(a));
        if (name == "null?") return Node::boolean(a->kind == Kind::Nil);
        if (name == "integer?") return Node::boolean(a->kind == Kind::Integer);
        if (name == "real?" || name == "number?") return Node::boolean(numeric(a));
        if (name == "string?") return Node::boolean(stringlike(a));
        if (name == "boolean?") return Node::boolean(a->kind == Kind::Nil || a->kind == Kind::True);
        if (name == "symbol?") return Node::boolean(a->kind == Kind::Symbol);
        if (name == "eqv?" || name == "equal?") return Node::boolean(equal(a, args[1], name == "equal?"));
        if (name == "+" || name == "-" || name == "*" || name == "/") return math(name, args);
        if (name == "string-append") {
            std::string result;
            for (const auto &item : args) result += item->text;
            return std::make_shared<Node>(Kind::String, std::move(result));
        }
        if (name == "verbose") {
            verbose = truth(a);
            return Node::boolean(verbose);
        }
        if (name == "create-error-object") return std::make_shared<Node>(Kind::Error, a->text);
        if (name == "error-object?") return Node::boolean(a->kind == Kind::Error);
        if (name == "write") {
            Printer::write(out, a);
            return a;
        }
        if (name == "display-string") {
            out << a->text;
            return a;
        }
        if (name == "symbol->string" || name == "number->string")
            return std::make_shared<Node>(Kind::String, Printer::atom(a));
        if (name == "eval") return eval(a, env, true);
        return compare(name, args);
    }

public:
    Evaluator(Reader &source, std::ostream &output) : reader(source), out(output) {
        add("cons", 2, 2);
        add("list", 0, -1);
        add("quote", 1, 1);
        add("define", 2, -1);
        for (const auto *name : {"car", "cdr"}) add(name, 1, 1, InputType::Pair);
        for (const auto *name : {"atom?", "pair?", "list?", "null?", "integer?", "real?",
                                 "number?", "string?", "boolean?", "symbol?", "not"})
            add(name, 1, 1);
        for (const auto *name : {"+", "-", "*", "/", ">", ">=", "<", "<=", "="})
            add(name, 2, -1, InputType::Number);
        for (const auto *name : {"string-append", "string>?", "string<?", "string=?"})
            add(name, 2, -1, InputType::String);
        for (const auto *name : {"and", "or"}) add(name, 2, -1);
        for (const auto *name : {"eqv?", "equal?"}) add(name, 2, 2);
        add("begin", 1, -1);
        add("if", 2, 3);
        add("cond", 1, -1);
        add("clean-environment", 0, 0);
        add("exit", 0, 0);
        if (PROJECT >= 3) {
            add("let", 2, -1);
            add("lambda", 2, -1);
            add("verbose", 1, 1);
            add("verbose?", 0, 0);
        }
        if (PROJECT >= 4) {
            add("set!", 2, 2);
            add("create-error-object", 1, 1, InputType::String);
            add("error-object?", 1, 1);
            add("read", 0, 0);
            add("write", 1, 1);
            add("display-string", 1, 1, InputType::String);
            add("newline", 0, 0);
            add("symbol->string", 1, 1, InputType::Symbol);
            add("number->string", 1, 1, InputType::IntegerOrReal);
            add("eval", 1, 1);
        }
    }

    Value eval(const Value &expr, const Environment &env, bool top) {
        Depth call(depth);
        if (depth > 1024) fail("evaluation depth exceeded");
        if (expr->kind == Kind::Symbol) return lookup(expr->text, env);
        if (expr->kind != Kind::Pair) return expr;

        Values args;
        if (!Node::unpack(expr->rest, args)) fail("non-list", expr);
        const auto &head = expr->first;
        auto function = require(head, env, "no return value");
        const auto &name = function->text;
        if (function->kind == Kind::Closure) {
            if (args.size() != function->parameters.size())
                fail("incorrect number of arguments", name);
            auto local = std::make_shared<Scope>(function->scope.lock());
            for (std::size_t i = 0; i < args.size(); ++i)
                local->bindings[function->parameters[i]] = require(args[i], env, "unbound parameter");
            return sequence(function->body, 0, local);
        }
        if (function->kind != Kind::Primitive) fail("attempt to apply non-function", function);
        if (!top && (name == "define" || name == "clean-environment" || name == "exit"))
            fail("level of " + upper(name));
        if (name == "define" || name == "set!") return assignment(name, expr, args, env);
        if (name == "lambda" || name == "let") return localForm(name, expr, args, env);
        if (name == "cond") {
            auto result = conditional(expr, args, env);
            if (!result && PROJECT == 2) fail("no return value", expr);
            return result;
        }
        const auto &rule = primitives.at(name);
        if (args.size() < static_cast<std::size_t>(rule.minimum) ||
            (rule.maximum >= 0 && args.size() > static_cast<std::size_t>(rule.maximum)))
            fail("incorrect number of arguments", name);
        if (name == "quote") return args.front();
        if (name == "begin") return sequence(args, 0, env);
        if (name == "if") {
            if (truth(require(args[0], env, "unbound test-condition"))) return eval(args[1], env, false);
            if (args.size() == 3) return eval(args[2], env, false);
            if (PROJECT == 2) fail("no return value", expr);
            return {};
        }
        if (name == "and" || name == "or") {
            Value value;
            for (const auto &arg : args) {
                value = require(arg, env, "unbound condition");
                if (truth(value) == (name == "or")) break;
            }
            return value;
        }
        for (auto &arg : args) {
            arg = require(arg, env, "unbound parameter");
            if (!accepts(rule.type, arg)) fail(name + " with incorrect argument type", arg);
        }
        return apply(name, args, env);
    }

    Value run(const Value &expr) {
        auto result = eval(expr, {}, true);
        if (!result) fail("no return value", expr);
        return result;
    }
};

class Interpreter {
    Reader reader;
    std::ostream &out;
    Evaluator evaluator;

public:
    Interpreter(std::istream &input, std::ostream &output)
        : reader(input), out(output), evaluator(reader, out) {}

    void run() {
        out << "Welcome to OurScheme!\n\n";
        bool eof = false;
        for (;;) {
            out << "> " << std::flush;
            try {
                auto input = reader.read();
                if (PROJECT == 1 && input->kind == Kind::Pair &&
                    input->first->kind == Kind::Symbol && input->first->text == "exit" &&
                    input->rest->kind == Kind::Nil) break;
                auto result = PROJECT == 1 ? input : evaluator.run(input);
                if (result->kind != Kind::Silent) {
                    Printer::write(out, result);
                    out << '\n';
                }
                out << '\n';
            } catch (const Exit &) {
                break;
            } catch (const EvalError &error) {
                out << error.message << "\n\n";
            } catch (const ReadError &error) {
                out << error.message() << '\n';
                if (error.type == ReadError::Eof) {
                    eof = true;
                    break;
                }
                out << '\n';
            }
        }
        if (!eof) out << '\n';
        out << "Thanks for using OurScheme!\n";
    }
};

} // namespace scheme

int main() {
    std::cin.tie(nullptr);
    std::string header;
    if (!std::getline(std::cin, header)) return 0;
    scheme::Interpreter(std::cin, std::cout).run();
}
