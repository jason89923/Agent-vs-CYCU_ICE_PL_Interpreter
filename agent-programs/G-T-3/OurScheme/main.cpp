#ifndef PROJECT
#define PROJECT 4
#endif

#include <bits/stdc++.h>
using namespace std;

struct Value;
struct Scope;
using V = shared_ptr<Value>;
using Env = shared_ptr<Scope>;
struct Value {
    enum Kind { Nil, True, Integer, Real, Text, Symbol, Pair, Procedure, Message, Void, Error, InputError };
    Kind kind;
    string text;
    double number = 0;
    V first, rest;
    vector<string> params;
    vector<V> body;
    Env closure;
    explicit Value(Kind kind, string text = {}) : kind(kind), text(move(text)) {}
};
struct Scope {
    unordered_map<string, V> bindings;
    Env parent;
    explicit Scope(Env parent = {}) : parent(move(parent)) {}
};
class Forms {
protected:
    using K = Value;
    static V make(K::Kind kind, string text = {}) { return make_shared<K>(kind, move(text)); }
    static V nil() { return make(K::Nil); }
    static V boolean(bool yes) { return yes ? make(K::True) : nil(); }
    static V num(double n, bool real) {
        V v = make(real ? K::Real : K::Integer);
        v->number = n;
        return v;
    }
    static V pair(V a, V d) {
        V p = make(K::Pair);
        p->first = move(a); p->rest = move(d);
        return p;
    }
    static V list(const vector<V>& xs, V tail = nil()) {
        for (auto i = xs.rbegin(); i != xs.rend(); ++i) tail = pair(*i, tail);
        return tail;
    }
    static bool unpack(V x, vector<V>& xs) {
        for (; x->kind == K::Pair; x = x->rest) xs.push_back(x->first);
        return x->kind == K::Nil;
    }
    static bool named(V x, const string& s) { return x->kind == K::Symbol && x->text == s; }
    static bool numeric(V x) { return x->kind == K::Integer || x->kind == K::Real; }
    static bool isError(V x) { return x->kind == K::Error || x->kind == K::InputError; }
    static string print(V x, int depth = 0) {
        switch (x->kind) {
            case K::Nil: return "nil";
            case K::True: return "#t";
            case K::Integer: return to_string(static_cast<long long>(x->number));
            case K::Real: {
                ostringstream out;
                out << fixed << setprecision(3) << x->number;
                return out.str();
            }
            case K::Text: case K::Error: return "\"" + x->text + "\"";
            case K::Procedure: return "#<procedure " + x->text + ">";
            case K::Pair: {
                string out = "( " + print(x->first, depth + 2) + "\n";
                string pad(depth + 2, ' ');
                for (x = x->rest; x->kind == K::Pair; x = x->rest)
                    out += pad + print(x->first, depth + 2) + "\n";
                if (x->kind != K::Nil) out += pad + ".\n" + pad + print(x, depth + 2) + "\n";
                return out + string(depth, ' ') + ")";
            }
            default: return x->text;
        }
    }
};

struct ReadError { string message; bool eof = false; };
class Reader : private Forms {
    istream& in;
    int line = 1, col = 1, baseLine = 1, baseCol = 1;
    enum Type { End, Left, Right, Quote, Dot, Atom, String };
    struct Token { Type type; string s; int line, col; };
    optional<Token> held;

    int get() {
        int c = in.get();
        if (c == '\n') { ++line; col = 1; }
        else if (c != EOF) ++col;
        return c;
    }
    static bool ws(int c) { return c != EOF && isspace(static_cast<unsigned char>(c)); }
    static bool sep(int c) {
        return c == EOF || ws(c) || c == '(' || c == ')' || c == '\'' || c == '"' || c == ';';
    }
    string position(int l, int c) const {
        return "Line " + to_string(l - baseLine + 1) + " Column " +
               to_string(l == baseLine ? c - baseCol + 1 : c);
    }
    [[noreturn]] static void eof() {
        throw ReadError{"ERROR (no more input) : END-OF-FILE encountered", true};
    }
    Token scan() {
        while (ws(in.peek()) || in.peek() == ';') {
            if (in.peek() == ';') while (in.peek() != EOF && in.peek() != '\n') get();
            else get();
        }
        Token t{Atom, {}, line, col};
        int c = get();
        if (c == EOF) t.type = End;
        else if (c == '(') { t.type = Left; t.s = "("; }
        else if (c == ')') { t.type = Right; t.s = ")"; }
        else if (c == '\'') { t.type = Quote; t.s = "'"; }
        else if (c == '"') {
            t.type = String;
            while (in.peek() != '"') {
                if (in.peek() == EOF) eof();
                if (in.peek() == '\n' || in.peek() == '\r')
                    throw ReadError{"ERROR (no closing quote) : END-OF-LINE encountered at " + position(line, col)};
                c = get();
                if (c == '\\') {
                    switch (in.peek()) {
                        case 'n': get(); c = '\n'; break;
                        case 't': get(); c = '\t'; break;
                        case '\\': case '"': c = get(); break;
                    }
                }
                t.s += static_cast<char>(c);
            }
            get();
        } else {
            t.s += static_cast<char>(c);
            while (!sep(in.peek())) t.s += static_cast<char>(get());
            if (t.s == ".") t.type = Dot;
        }
        return t;
    }
    const Token& peek() { if (!held) held = scan(); return *held; }
    Token take() { Token t = peek(); held.reset(); return t; }
    [[noreturn]] void unexpected(const Token& t, bool close = false) const {
        throw ReadError{"ERROR (unexpected token) : " + string(close ? "')'" : "atom or '('") +
            " expected when token at " + position(t.line, t.col) + " is >>" + t.s + "<<"};
    }
    static V atom(const string& s) {
        if (s == "nil" || s == "#f") return nil();
        if (s == "t" || s == "#t") return boolean(true);
        size_t i = s[0] == '+' || s[0] == '-' ? 1 : 0;
        int dots = 0, digits = 0;
        for (; i < s.size(); ++i) {
            if (s[i] == '.') ++dots;
            else if (isdigit(static_cast<unsigned char>(s[i]))) ++digits;
            else break;
        }
        if (i == s.size() && digits && dots <= 1) return num(strtod(s.c_str(), nullptr), dots != 0);
        return make(K::Symbol, s);
    }
    V form() {
        Token t = take();
        switch (t.type) {
            case End: eof();
            case Right: case Dot: unexpected(t);
            case String: return make(K::Text, t.s);
            case Atom: return atom(t.s);
            case Quote: return list({make(K::Symbol, "quote"), form()});
            case Left: {
                vector<V> xs;
                V tail = nil();
                while (peek().type != Right) {
                    if (peek().type == Dot && !xs.empty()) {
                        take(); tail = form();
                        if (peek().type == End) eof();
                        if (peek().type != Right) unexpected(peek(), true);
                        break;
                    }
                    xs.push_back(form());
                }
                take();
                return list(xs, tail);
            }
        }
        return nil();
    }
public:
    explicit Reader(istream& in) : in(in) {}
    V read() { return form(); }
    void finish(bool discard = false) {
        held.reset();
        if (discard) {
            while (in.peek() != '\n' && in.peek() != EOF) get();
        } else {
            int savedCol = col;
            while (in.peek() == ' ' || in.peek() == '\t' || in.peek() == '\r') get();
            if (in.peek() == ';') while (in.peek() != '\n' && in.peek() != EOF) get();
            if (in.peek() != '\n' && in.peek() != EOF) {
                baseLine = line; baseCol = savedCol; return;
            }
        }
        if (in.peek() == '\n') get();
        baseLine = line; baseCol = col;
    }
};

struct EvalError { string message; V item; };
struct Exit {};
class Interpreter : private Forms {
    Reader reader;
    Env global = make_shared<Scope>();
    unordered_map<string, V> primitives;
    int project;
    int depth = 0;
    bool verbose = true;

    [[noreturn]] static void error(const string& msg, V item = {}) { throw EvalError{msg, move(item)}; }
    [[noreturn]] static void arity(const string& name) { error("incorrect number of arguments", make(K::Message, name)); }
    [[noreturn]] static void type(const string& name, V x) { error(name + " with incorrect argument type", x); }
    static void count(const string& name, const vector<V>& a, size_t lo, size_t hi) {
        if (a.size() < lo || a.size() > hi) arity(name);
    }
    static bool same(V a, V b, bool deep) {
        if (a == b) return true;
        if (a->kind != b->kind) return false;
        switch (a->kind) {
            case K::Nil: case K::True: return true;
            case K::Integer: case K::Real: return a->number == b->number;
            case K::Symbol: return a->text == b->text;
            case K::Text: case K::Error: case K::InputError: return deep && a->text == b->text;
            case K::Pair: return deep && same(a->first, b->first, true) && same(a->rest, b->rest, true);
            default: return false;
        }
    }
    V lookup(V sym, Env env) {
        for (; env; env = env->parent) {
            auto i = env->bindings.find(sym->text);
            if (i != env->bindings.end()) return i->second;
        }
        auto i = primitives.find(sym->text);
        if (i != primitives.end()) return i->second;
        error("unbound symbol", sym);
    }
    V require(V val, V expr, const string& message = "no return value") {
        if (val->kind == K::Void) error(message, message == "no return value" && val->first ? val->first : expr);
        if (val->kind == K::Message && message != "no return value") error(message, expr);
        return val;
    }
    static V noValue(V expr) {
        V v = make(K::Void);
        v->first = move(expr);
        return v;
    }
    V sequence(const vector<V>& a, size_t start, Env env) {
        V val = make(K::Void);
        for (size_t i = start; i < a.size(); ++i) val = eval(a[i], env);
        return val;
    }
    V function(const string& name, V params, const vector<V>& a, size_t start, Env env, V whole, string form) {
        vector<V> names;
        if (!unpack(params, names)) error(form + " format", whole);
        V fun = make(K::Procedure, name);
        for (V p : names) {
            if (p->kind != K::Symbol || primitives.count(p->text) ||
                find(fun->params.begin(), fun->params.end(), p->text) != fun->params.end())
                error(form + " format", whole);
            fun->params.push_back(p->text);
        }
        fun->body.assign(a.begin() + start, a.end());
        fun->closure = move(env);
        return fun;
    }
    V eval(V x, Env env, bool top = false) {
        struct Guard { int& n; ~Guard() { --n; } } guard{depth};
        if (++depth > 1000) error("no return value", x);
        if (x->kind == K::Symbol) return lookup(x, env);
        if (x->kind != K::Pair) return x;
        vector<V> a;
        if (!unpack(x->rest, a)) error("non-list", x);
        V proc = require(eval(x->first, env), x->first);
        if (proc->kind != K::Procedure) error("attempt to apply non-function", proc);
        if (proc->closure) {
            count(proc->text, a, proc->params.size(), proc->params.size());
            Env local = make_shared<Scope>(proc->closure);
            for (size_t i = 0; i < a.size(); ++i)
                local->bindings[proc->params[i]] = require(eval(a[i], env), a[i], "unbound parameter");
            V result = sequence(proc->body, 0, local);
            return result->kind == K::Void ? noValue(x) : result;
        }
        const string& op = proc->text;
        size_t many = numeric_limits<size_t>::max();
        if (op == "quote") { count(op, a, 1, 1); return a[0]; }
        if (op == "define") {
            if (!top) error("level of DEFINE");
            if (a.size() < 2) error("DEFINE format", x);
            V name = a[0], val;
            if (project >= 3 && name->kind == K::Pair) {
                name = a[0]->first;
                if (name->kind != K::Symbol || primitives.count(name->text)) error("DEFINE format", x);
                val = function(name->text, a[0]->rest, a, 1, env, x, "DEFINE");
            } else {
                if (a.size() != 2 || name->kind != K::Symbol || primitives.count(name->text)) error("DEFINE format", x);
                val = require(eval(a[1], env), a[1]);
            }
            global->bindings[name->text] = val;
            return verbose ? make(K::Message, name->text + " defined") : make(K::Message);
        }
        if (op == "exit" || op == "clean-environment") {
            if (!top) error(op == "exit" ? "level of EXIT" : "level of CLEAN-ENVIRONMENT");
            count(op, a, 0, 0);
            if (op == "exit") throw Exit{};
            global->bindings.clear();
            bool report = verbose;
            verbose = true;
            return report ? make(K::Message, "environment cleaned") : make(K::Message);
        }
        if (op == "lambda") {
            if (a.size() < 2) error("LAMBDA format", x);
            return function("lambda", a[0], a, 1, global, x, "LAMBDA");
        }
        if (op == "let") {
            vector<V> bindings;
            if (a.size() < 2 || !unpack(a[0], bindings)) error("LET format", x);
            vector<vector<V>> definitions;
            unordered_set<string> names;
            for (V binding : bindings) {
                vector<V> def;
                if (!unpack(binding, def) || def.size() != 2 || def[0]->kind != K::Symbol ||
                    primitives.count(def[0]->text) || !names.insert(def[0]->text).second)
                    error("LET format", x);
                definitions.push_back(move(def));
            }
            Env local = make_shared<Scope>(env);
            for (const auto& def : definitions)
                local->bindings[def[0]->text] = require(eval(def[1], env), def[1]);
            return sequence(a, 1, local);
        }
        if (op == "if") {
            count(op, a, 2, 3);
            if (require(eval(a[0], env), a[0], "unbound test-condition")->kind != K::Nil) return eval(a[1], env);
            if (a.size() == 3) return eval(a[2], env);
            if (project == 2) error("no return value", x);
            return noValue(x);
        }
        if (op == "cond") {
            if (a.empty()) error("COND format", x);
            vector<vector<V>> clauses;
            for (V clause : a) {
                vector<V> c;
                if (!unpack(clause, c) || c.size() < 2) error("COND format", x);
                clauses.push_back(move(c));
            }
            for (size_t i = 0; i < clauses.size(); ++i) {
                const auto& c = clauses[i];
                if ((i + 1 == clauses.size() && named(c[0], "else")) ||
                    require(eval(c[0], env), c[0], "unbound test-condition")->kind != K::Nil)
                    return sequence(c, 1, env);
            }
            if (project == 2) error("no return value", x);
            return noValue(x);
        }
        if (op == "begin") { count(op, a, 1, many); return sequence(a, 0, env); }
        if (op == "and" || op == "or") {
            count(op, a, 2, many);
            V v;
            for (V expr : a) {
                v = require(eval(expr, env), expr, "unbound condition");
                if ((v->kind == K::Nil) == (op == "and")) break;
            }
            return v;
        }
        if (op == "set!") {
            count(op, a, 2, 2);
            if (a[0]->kind != K::Symbol || primitives.count(a[0]->text)) error("SET! format", x);
            V value = require(eval(a[1], env), a[1]);
            Env scope = env;
            while (scope && !scope->bindings.count(a[0]->text)) scope = scope->parent;
            if (!scope) scope = global;
            scope->bindings[a[0]->text] = value;
            return value;
        }
        if (op == "read") {
            count(op, a, 0, 0);
            try { V v = reader.read(); reader.finish(); return v; }
            catch (const ReadError& e) { reader.finish(true); return make(K::InputError, e.message); }
        }
        if (op == "newline") { count(op, a, 0, 0); cout << '\n'; return nil(); }
        if (op == "verbose?") { count(op, a, 0, 0); return boolean(verbose); }
        bool numberOp = op == "+" || op == "-" || op == "*" || op == "/" || op == ">" ||
            op == "<" || op == ">=" || op == "<=" || op == "=";
        bool stringOp = op == "string-append" || op == "string>?" || op == "string<?" || op == "string=?";
        if (op == "list") count(op, a, 0, many);
        else if (op == "cons" || op == "eqv?" || op == "equal?") count(op, a, 2, 2);
        else if (numberOp || stringOp) count(op, a, 2, many);
        else count(op, a, 1, 1);
        vector<V> args;
        for (V expr : a) args.push_back(require(eval(expr, env), expr, "unbound parameter"));
        V v = args.empty() ? nil() : args[0];
        if (op == "verbose") { verbose = v->kind != K::Nil; return boolean(verbose); }
        if (op == "list") return list(args);
        if (op == "cons") return pair(v, args[1]);
        if (op == "car" || op == "cdr") {
            if (v->kind != K::Pair) type(op, v);
            return op == "car" ? v->first : v->rest;
        }
        if (op == "atom?") return boolean(v->kind != K::Pair);
        if (op == "pair?") return boolean(v->kind == K::Pair);
        if (op == "list?") { vector<V> scratch; return boolean(unpack(v, scratch)); }
        if (op == "null?" || op == "not") return boolean(v->kind == K::Nil);
        if (op == "integer?") return boolean(v->kind == K::Integer);
        if (op == "real?" || op == "number?") return boolean(numeric(v));
        if (op == "string?") return boolean(v->kind == K::Text);
        if (op == "boolean?") return boolean(v->kind == K::Nil || v->kind == K::True);
        if (op == "symbol?") return boolean(v->kind == K::Symbol);
        if (op == "eqv?" || op == "equal?") return boolean(same(v, args[1], op == "equal?"));
        if (op == "eval") {
            V result = eval(v, global, true);
            if (!top && result->kind == K::Message) {
                if (!result->text.empty()) cout << result->text << '\n';
                return make(K::Message);
            }
            return result;
        }
        if (op == "write" || op == "display-string") {
            if (op == "display-string" && v->kind != K::Text && !isError(v)) type(op, v);
            cout << (op == "write" ? print(v) : v->text);
            return v;
        }
        if (op == "symbol->string" || op == "number->string") {
            if ((op == "symbol->string" && v->kind != K::Symbol) ||
                (op == "number->string" && !numeric(v))) type(op, v);
            return make(K::Text, print(v));
        }
        if (op == "create-error-object") {
            if (v->kind != K::Text) type(op, v);
            return make(K::Error, v->text);
        }
        if (op == "error-object?") return boolean(isError(v));
        if (stringOp) {
            for (V item : args) if (item->kind != K::Text) type(op, item);
            if (op == "string-append") {
                string s;
                for (V item : args) s += item->text;
                return make(K::Text, s);
            }
            for (size_t i = 1; i < args.size(); ++i) {
                const string& l = args[i-1]->text;
                const string& r = args[i]->text;
                if (!(op == "string>?" ? l > r : op == "string<?" ? l < r : l == r)) return nil();
            }
            return boolean(true);
        }
        bool real = false;
        for (V item : args) {
            if (!numeric(item)) type(op, item);
            real = real || item->kind == K::Real;
        }
        double result = v->number;
        bool resultReal = v->kind == K::Real;
        for (size_t i = 1; i < args.size(); ++i) {
            double next = args[i]->number;
            if (op == "+") result += next;
            else if (op == "-") result -= next;
            else if (op == "*") result *= next;
            else if (op == "/") {
                if (next == 0) error("division by zero", make(K::Message, "/"));
                resultReal = resultReal || args[i]->kind == K::Real;
                result = resultReal ? result / next : trunc(result / next);
            } else {
                double prev = args[i-1]->number;
                if (!(op == ">" ? prev > next : op == "<" ? prev < next :
                      op == ">=" ? prev >= next : op == "<=" ? prev <= next : prev == next)) return nil();
            }
        }
        return op == "+" || op == "-" || op == "*" || op == "/" ? num(result, real) : boolean(true);
    }
public:
    Interpreter(istream& in, int project) : reader(in), project(project) {
        vector<string> names = {"quote", "define", "exit", "clean-environment", "if", "cond", "begin",
            "and", "or", "not", "cons", "list", "car", "cdr", "atom?", "pair?", "list?", "null?",
            "integer?", "real?", "number?", "string?", "boolean?", "symbol?", "eqv?", "equal?",
            "+", "-", "*", "/", ">", "<", ">=", "<=", "=", "string-append", "string>?", "string<?", "string=?"};
        if (project >= 3) names.insert(names.end(), {"let", "lambda"});
        if (project >= 4) names.insert(names.end(), {"set!", "read", "write", "display-string", "newline",
            "symbol->string", "number->string", "create-error-object", "error-object?", "eval", "verbose", "verbose?"});
        for (const string& name : names) primitives[name] = make(K::Procedure, name);
    }
    void run() {
        cout << "Welcome to OurScheme!\n\n";
        for (;;) {
            cout << "> " << flush;
            try {
                V expr = reader.read();
                reader.finish();
                if (expr->kind == K::Pair && named(expr->first, "exit") && expr->rest->kind == K::Nil) throw Exit{};
                V result = project == 1 ? expr : require(eval(expr, global, true), expr);
                if (result->kind == K::Message && result->text.empty()) cout << '\n';
                else cout << print(result) << "\n\n";
            } catch (const ReadError& e) {
                cout << e.message << '\n';
                if (e.eof) break;
                cout << '\n';
                reader.finish(true);
            } catch (const EvalError& e) {
                cout << "ERROR (" << e.message << ')';
                if (e.item) cout << " : " << print(e.item);
                cout << "\n\n";
            } catch (const Exit&) {
                cout << '\n';
                break;
            }
        }
        global->bindings.clear();
        cout << "Thanks for using OurScheme!\n";
    }
};

int main() {
    string header;
    getline(cin, header);
    Interpreter(cin, PROJECT).run();
}
