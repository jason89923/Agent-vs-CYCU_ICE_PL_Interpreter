#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <stdexcept>
#include <set>

#ifndef PROJECT
#define PROJECT 2
#endif

class Object;
using Ptr = std::shared_ptr<Object>;

class Object {
public:
    virtual ~Object() {}
    virtual std::string repr(int indent = 0) const = 0;
};

class NilObject : public Object {
public:
    std::string repr(int) const override { return "nil"; }
};
class BoolObject : public Object {
public:
    bool value;
    explicit BoolObject(bool v) : value(v) {}
    std::string repr(int) const override { return value ? "#t" : "nil"; }
};
class NumberObject : public Object {
public:
    bool isInt;
    long long iVal;
    double dVal;
    NumberObject(long long v) : isInt(true), iVal(v), dVal((double)v) {}
    NumberObject(double v) : isInt(false), iVal(0), dVal(v) {}
    double doubleValue() const { return isInt ? (double)iVal : dVal; }
    std::string repr(int) const override {
        if (isInt) return std::to_string(iVal);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.3f", dVal);
        return std::string(buf);
    }
};
class StringObject : public Object {
public:
    std::string value;
    explicit StringObject(std::string v) : value(std::move(v)) {}
    std::string repr(int) const override { return "\"" + value + "\""; }
};
class SymbolObject : public Object {
public:
    std::string name;
    explicit SymbolObject(std::string n) : name(std::move(n)) {}
    std::string repr(int) const override { return name; }
};
class ConsObject : public Object {
public:
    Ptr car, cdr;
    ConsObject(Ptr a, Ptr d) : car(std::move(a)), cdr(std::move(d)) {}
    std::string repr(int indent = 0) const override;
};
static std::string spaces(int n) { return std::string(n > 0 ? n : 0, ' '); }
std::string ConsObject::repr(int indent) const {
    std::string s = "( ";
    s += car ? car->repr(indent + 2) : "nil";
    Ptr cur = cdr;
    while (cur) {
        if (auto c = std::dynamic_pointer_cast<ConsObject>(cur)) {
            s += "\n" + spaces(indent + 2);
            s += c->car ? c->car->repr(indent + 2) : "nil";
            cur = c->cdr;
        } else if (std::dynamic_pointer_cast<NilObject>(cur)) {
            break;
        } else {
            s += "\n" + spaces(indent + 2) + ".\n" + spaces(indent + 2) + cur->repr(indent + 2);
            break;
        }
    }
    s += "\n" + spaces(indent) + ")";
    return s;
}
class MessageObject : public Object {
public:
    std::string text;
    explicit MessageObject(std::string t) : text(std::move(t)) {}
    std::string repr(int) const override { return text; }
};
class ErrorObject : public StringObject {
public:
    explicit ErrorObject(std::string t) : StringObject(std::move(t)) {}
};
class NoValueObject : public Object {
public:
    std::string repr(int) const override { return ""; }
};
class Environment;
using EnvPtr = std::shared_ptr<Environment>;
class Evaluator;
class ProcObject : public Object {
public:
    std::string name;
    std::vector<std::string> params;
    std::vector<Ptr> body;
    EnvPtr closure;
    int minArgs = 0, maxArgs = -1;
    std::function<Ptr(std::vector<Ptr>&, Evaluator&)> primitive;
    bool isPrimitive = false;
    explicit ProcObject(std::string n) : name(std::move(n)) {}
    std::string repr(int) const override { return "#<procedure " + name + ">"; }
};
class Environment {
public:
    EnvPtr parent;
    std::unordered_map<std::string, Ptr> vars;
    explicit Environment(EnvPtr p = nullptr) : parent(std::move(p)) {}
    Ptr lookup(const std::string& name) {
        auto it = vars.find(name);
        if (it != vars.end()) return it->second;
        return parent ? parent->lookup(name) : nullptr;
    }
    bool setExisting(const std::string& name, Ptr v) {
        auto it = vars.find(name);
        if (it != vars.end()) { it->second = std::move(v); return true; }
        return parent ? parent->setExisting(name, std::move(v)) : false;
    }
    void define(const std::string& name, Ptr v) { vars[name] = std::move(v); }
};

class ReadException : public std::exception {
public:
    std::string message;
    bool skipLine, isEof, isNormalEof;
    ReadException(std::string m, bool skip, bool eof, bool normalEof = false)
        : message(std::move(m)), skipLine(skip), isEof(eof), isNormalEof(normalEof) {}
    const char* what() const noexcept override { return message.c_str(); }
};
enum class TokType { LPAREN, RPAREN, DOT, QUOTE, STRING, ATOM, END };
struct Token {
    TokType type = TokType::END;
    std::string text;
    int line = 1, col = 1;
};
class Scanner {
public:
    std::string input;
    size_t pos = 0;
    long long physLine = 1;
    long long prevEndLine = 1;
    long long readStartLine = -1;
    int col = 1;
    explicit Scanner(std::string s) : input(std::move(s)) {}
    bool eof() const { return pos >= input.size(); }
    char peek() const { return pos < input.size() ? input[pos] : '\0'; }
    char get() {
        if (pos >= input.size()) return '\0';
        char c = input[pos++];
        if (c == '\n') { physLine++; col = 1; } else col++;
        return c;
    }
    void startRead() { readStartLine = -1; }
    void onDatumSuccess() { prevEndLine = physLine; col = 1; readStartLine = -1; }
    void onErrorRecovery() { prevEndLine = physLine; col = 1; readStartLine = -1; }
    int reportedLine() const {
        long long s = (readStartLine == prevEndLine) ? 1 : 0;
        long long v = (physLine - prevEndLine) + s;
        if (v < 1) v = 1;
        return (int)v;
    }
    void skipSpacesAndComments() {
        while (!eof()) {
            char c = peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') get();
            else if (c == ';') { while (!eof() && peek() != '\n') get(); if (!eof()) get(); }
            else break;
        }
    }
    void skipToEndOfLine() { while (!eof()) { if (get() == '\n') break; } }
    Token nextToken() {
        skipSpacesAndComments();
        Token t;
        if (eof()) { t.type = TokType::END; return t; }
        if (readStartLine < 0) readStartLine = physLine;
        t.line = reportedLine();
        t.col = col;
        char c = peek();
        if (c == '(') { get(); t.type = TokType::LPAREN; t.text = "("; return t; }
        if (c == ')') { get(); t.type = TokType::RPAREN; t.text = ")"; return t; }
        if (c == '\'') { get(); t.type = TokType::QUOTE; t.text = "'"; return t; }
        if (c == '"') {
            get();
            std::string s;
            while (true) {
                if (eof()) throw ReadException("ERROR (no closing quote) : END-OF-FILE encountered", true, true, false);
                char ch = peek();
                if (ch == '\n') {
                    throw ReadException("ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                        std::to_string(reportedLine()) + " Column " + std::to_string(col), true, false, false);
                }
                if (ch == '\\') {
                    get();
                    if (eof()) throw ReadException("ERROR (no closing quote) : END-OF-FILE encountered", true, true, false);
                    char n = get();
                    if (n == 'n') s.push_back('\n');
                    else if (n == 't') s.push_back('\t');
                    else if (n == '"') s.push_back('"');
                    else if (n == '\\') s.push_back('\\');
                    else { s.push_back('\\'); s.push_back(n); }
                } else if (ch == '"') { get(); break; }
                else { get(); s.push_back(ch); }
            }
            t.type = TokType::STRING; t.text = s; return t;
        }
        std::string tok;
        while (!eof()) {
            char ch = peek();
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '(' || ch == ')' ||
                ch == '"' || ch == '\'' || ch == ';') break;
            tok.push_back(get());
        }
        t.text = tok;
        t.type = (tok == ".") ? TokType::DOT : TokType::ATOM;
        return t;
    }
};

class Reader {
public:
    Scanner& sc;
    Token look;
    bool hasLook = false;
    explicit Reader(Scanner& s) : sc(s) {}
    Token& peekTok() { if (!hasLook) { look = sc.nextToken(); hasLook = true; } return look; }
    Token takeTok() { Token t = peekTok(); hasLook = false; return t; }
    void clearLook() { hasLook = false; }
    static bool tryParseNumber(const std::string& s, Ptr& out) {
        if (s.empty()) return false;
        size_t i = 0;
        if (s[i] == '+' || s[i] == '-') i++;
        if (i >= s.size()) return false;
        int digits = 0; bool dot = false;
        while (i < s.size() && std::isdigit((unsigned char)s[i])) { i++; digits++; }
        if (i < s.size() && s[i] == '.') {
            dot = true; i++;
            while (i < s.size() && std::isdigit((unsigned char)s[i])) { i++; digits++; }
        }
        if (i != s.size() || digits == 0) return false;
        try {
            if (dot) out = std::make_shared<NumberObject>(std::stod(s));
            else out = std::make_shared<NumberObject>(std::stoll(s));
        } catch (...) { return false; }
        return true;
    }
    Ptr makeAtom(const std::string& tok) {
        if (tok == "#t" || tok == "t") return std::make_shared<BoolObject>(true);
        if (tok == "#f" || tok == "nil") return std::make_shared<NilObject>();
        Ptr num;
        if (tryParseNumber(tok, num)) return num;
        return std::make_shared<SymbolObject>(tok);
    }
    ReadException unexpected(const Token& t) {
        return ReadException("ERROR (unexpected token) : atom or '(' expected when token at Line " +
            std::to_string(t.line) + " Column " + std::to_string(t.col) + " is >>" + t.text + "<<", true, false, false);
    }
    Ptr readDatum() {
        Token t = takeTok();
        if (t.type == TokType::END)
            throw ReadException("ERROR (no more input) : END-OF-FILE encountered", false, true, true);
        if (t.type == TokType::RPAREN || t.type == TokType::DOT) throw unexpected(t);
        if (t.type == TokType::LPAREN) return readList();
        if (t.type == TokType::QUOTE) {
            Ptr inner = readDatum();
            Ptr head = std::make_shared<SymbolObject>("quote");
            return std::make_shared<ConsObject>(head, std::make_shared<ConsObject>(inner, std::make_shared<NilObject>()));
        }
        if (t.type == TokType::STRING) return std::make_shared<StringObject>(t.text);
        return makeAtom(t.text);
    }
    Ptr readList() {
        std::vector<Ptr> elems;
        Ptr tail;
        while (true) {
            Token& t = peekTok();
            if (t.type == TokType::END)
                throw ReadException("ERROR (no closing parenthesis) : END-OF-FILE encountered", false, true, false);
            if (t.type == TokType::RPAREN) {
                takeTok();
                Ptr cur = tail ? tail : std::make_shared<NilObject>();
                for (int i = (int)elems.size() - 1; i >= 0; --i)
                    cur = std::make_shared<ConsObject>(elems[i], cur);
                return cur;
            }
            if (t.type == TokType::DOT) {
                Token dt = takeTok();
                if (tail || elems.empty()) throw unexpected(dt);
                Token& nt = peekTok();
                if (nt.type == TokType::END)
                    throw ReadException("ERROR (no closing parenthesis) : END-OF-FILE encountered", false, true, false);
                if (nt.type == TokType::RPAREN || nt.type == TokType::DOT) throw unexpected(takeTok());
                tail = readDatum();
                Token& after = peekTok();
                if (after.type == TokType::RPAREN) {
                    takeTok();
                    Ptr cur = tail;
                    for (int i = (int)elems.size() - 1; i >= 0; --i)
                        cur = std::make_shared<ConsObject>(elems[i], cur);
                    return cur;
                }
                if (after.type == TokType::END)
                    throw ReadException("ERROR (no closing parenthesis) : END-OF-FILE encountered", false, true, false);
                Token bad = takeTok();
                throw ReadException("ERROR (unexpected token) : ')' expected when token at Line " +
                    std::to_string(bad.line) + " Column " + std::to_string(bad.col) + " is >>" + bad.text + "<<",
                    true, false, false);
            }
            elems.push_back(readDatum());
        }
    }
    Ptr readTopLevel() {
        clearLook();
        sc.startRead();
        Ptr v = readDatum();
        clearLook();
        sc.onDatumSuccess();
        return v;
    }
};

class Evaluator {
public:
    class EvalException : public std::exception {
    public:
        std::string message;
        explicit EvalException(std::string m) : message(std::move(m)) {}
        const char* what() const noexcept override { return message.c_str(); }
    };
    EnvPtr global;
    Reader& reader;
    Ptr nilObj, trueObj, noValueObj;
    explicit Evaluator(Reader& r) : reader(r) {
        nilObj = std::make_shared<NilObject>();
        trueObj = std::make_shared<BoolObject>(true);
        noValueObj = std::make_shared<NoValueObject>();
        resetEnvironment();
    }
    Ptr nil() { return nilObj; }
    Ptr noValue() { return noValueObj; }
    bool isNoValue(const Ptr& p) const { return p.get() == noValueObj.get(); }
    Ptr truth(bool b) { return b ? trueObj : nilObj; }
    static bool isNil(Ptr p) { return std::dynamic_pointer_cast<NilObject>(p) != nullptr; }
    static bool isTrue(Ptr p) { return !isNil(p); }
    static bool isCons(Ptr p) { return std::dynamic_pointer_cast<ConsObject>(p) != nullptr; }
    static Ptr car(Ptr p) { return std::dynamic_pointer_cast<ConsObject>(p)->car; }
    static Ptr cdr(Ptr p) { return std::dynamic_pointer_cast<ConsObject>(p)->cdr; }
    static bool isNumber(Ptr p) { return std::dynamic_pointer_cast<NumberObject>(p) != nullptr; }
    static std::shared_ptr<NumberObject> asNum(Ptr p) { return std::dynamic_pointer_cast<NumberObject>(p); }
    static Ptr makeList(const std::vector<Ptr>& items) {
        Ptr cur = std::make_shared<NilObject>();
        for (int i = (int)items.size() - 1; i >= 0; --i)
            cur = std::make_shared<ConsObject>(items[i], cur);
        return cur;
    }
    static std::vector<Ptr> listToVector(Ptr p) {
        std::vector<Ptr> v;
        while (auto c = std::dynamic_pointer_cast<ConsObject>(p)) { v.push_back(c->car); p = c->cdr; }
        return v;
    }
    static bool deepEqual(const Ptr& x, const Ptr& y) {
        if (x.get() == y.get()) return true;
        if (isNil(x) && isNil(y)) return true;
        auto xi = std::dynamic_pointer_cast<NumberObject>(x);
        auto yi = std::dynamic_pointer_cast<NumberObject>(y);
        if (xi && yi) return (xi->isInt && yi->isInt) ? xi->iVal == yi->iVal : xi->doubleValue() == yi->doubleValue();
        auto xs = std::dynamic_pointer_cast<StringObject>(x);
        auto ys = std::dynamic_pointer_cast<StringObject>(y);
        if (xs && ys) return xs->value == ys->value;
        auto xm = std::dynamic_pointer_cast<SymbolObject>(x);
        auto ym = std::dynamic_pointer_cast<SymbolObject>(y);
        if (xm && ym) return xm->name == ym->name;
        auto xc = std::dynamic_pointer_cast<ConsObject>(x);
        auto yc = std::dynamic_pointer_cast<ConsObject>(y);
        if (xc && yc) return deepEqual(xc->car, yc->car) && deepEqual(xc->cdr, yc->cdr);
        auto xb = std::dynamic_pointer_cast<BoolObject>(x);
        auto yb = std::dynamic_pointer_cast<BoolObject>(y);
        if (xb && yb) return xb->value == yb->value;
        return false;
    }
    static Ptr numberAdd(Ptr a, Ptr b, char op) {
        auto x = asNum(a); auto y = asNum(b);
        if (!x || !y) throw EvalException("ERROR (wrong type) : arithmetic");
        if (x->isInt && y->isInt) {
            long long u = x->iVal, v = y->iVal;
            if (op == '+') return std::make_shared<NumberObject>(u + v);
            if (op == '-') return std::make_shared<NumberObject>(u - v);
            if (op == '*') return std::make_shared<NumberObject>(u * v);
            if (v == 0) throw EvalException("ERROR (division by zero) : /");
            return std::make_shared<NumberObject>(u / v);
        }
        double u = x->doubleValue(), v = y->doubleValue();
        if (op == '+') return std::make_shared<NumberObject>(u + v);
        if (op == '-') return std::make_shared<NumberObject>(u - v);
        if (op == '*') return std::make_shared<NumberObject>(u * v);
        if (v == 0) throw EvalException("ERROR (division by zero) : /");
        return std::make_shared<NumberObject>(u / v);
    }
    void addPrimitive(const std::string& name, int minA, int maxA,
                      std::function<Ptr(std::vector<Ptr>&, Evaluator&)> fn) {
        auto p = std::make_shared<ProcObject>(name);
        p->isPrimitive = true; p->minArgs = minA; p->maxArgs = maxA; p->primitive = std::move(fn);
        global->define(name, p);
    }
    bool verboseMode = true;
    void resetEnvironment() {
        global = std::make_shared<Environment>();
        verboseMode = true;
        installPrimitives();
    }
    Ptr lookup(const std::string& name, EnvPtr env) {
        Ptr v = env ? env->lookup(name) : nullptr;
        if (!v) throw EvalException("ERROR (unbound symbol) : " + name);
        return v;
    }
    static std::string pretty(const Ptr& p) { return p ? p->repr(0) : "nil"; }
    static bool isProperList(const Ptr& p) {
        Ptr cur = p;
        while (auto c = std::dynamic_pointer_cast<ConsObject>(cur)) cur = c->cdr;
        return isNil(cur);
    }
    static bool isReservedName(const std::string& name) {
        static const std::set<std::string> reserved = {
            "cons","car","cdr","list","not","pair?","null?","atom?","list?",
            "integer?","real?","number?","string?","symbol?","boolean?",
            "+","-","*","/","=",">",">=","<","<=","string-append",
            "string=?","string>?","string<?","symbol->string","string->symbol",
            "number->string","eqv?","equal?","display-string","newline","read",
            "eval","create-error-object","error-object?","clean-environment","exit",
            "write","verbose","verbose?",
            "define","lambda","if","cond","begin","and","or","let","set!","quote"
        };
        return reserved.count(name) != 0;
    }
    void installPrimitives() {
        addPrimitive("cons", 2, 2, [](std::vector<Ptr>& a, Evaluator&) {
            return std::make_shared<ConsObject>(a[0], a[1]);
        });
        addPrimitive("car", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            if (!isCons(a[0])) throw EvalException("ERROR (car with incorrect argument type) : " + pretty(a[0]));
            return car(a[0]);
        });
        addPrimitive("cdr", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            if (!isCons(a[0])) throw EvalException("ERROR (cdr with incorrect argument type) : " + pretty(a[0]));
            return cdr(a[0]);
        });
        addPrimitive("list", 0, -1, [](std::vector<Ptr>& a, Evaluator&) { return makeList(a); });
        addPrimitive("not", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(isNil(a[0])); });
        addPrimitive("pair?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(isCons(a[0])); });
        addPrimitive("null?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(isNil(a[0])); });
        addPrimitive("atom?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(!isCons(a[0])); });
        addPrimitive("list?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            Ptr cur = a[0];
            while (isCons(cur)) cur = cdr(cur);
            return e.truth(isNil(cur));
        });
        addPrimitive("integer?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) {
            auto n = std::dynamic_pointer_cast<NumberObject>(a[0]);
            return e.truth(n && n->isInt);
        });
        addPrimitive("real?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(isNumber(a[0])); });
        addPrimitive("number?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) { return e.truth(isNumber(a[0])); });
        addPrimitive("string?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) {
            return e.truth(std::dynamic_pointer_cast<StringObject>(a[0]) != nullptr);
        });
        addPrimitive("symbol?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) {
            return e.truth(std::dynamic_pointer_cast<SymbolObject>(a[0]) != nullptr);
        });
        addPrimitive("boolean?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) {
            return e.truth(isNil(a[0]) || std::dynamic_pointer_cast<BoolObject>(a[0]) != nullptr);
        });
        auto arith = [](char op, const std::string& name) {
            return [op, name](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
                if (a.size() < 2) throw EvalException("ERROR (incorrect number of arguments) : " + name);
                for (auto& p : a)
                    if (!isNumber(p)) throw EvalException("ERROR (" + name + " with incorrect argument type) : " + pretty(p));
                Ptr r = a[0];
                for (size_t i = 1; i < a.size(); ++i) {
                    auto x = asNum(r); auto y = asNum(a[i]);
                    if (x->isInt && y->isInt) {
                        long long u = x->iVal, v = y->iVal;
                        if (op == '+') r = std::make_shared<NumberObject>(u + v);
                        else if (op == '-') r = std::make_shared<NumberObject>(u - v);
                        else if (op == '*') r = std::make_shared<NumberObject>(u * v);
                        else {
                            if (v == 0) throw EvalException("ERROR (division by zero) : /");
                            r = std::make_shared<NumberObject>(u / v);
                        }
                    } else {
                        double u = x->doubleValue(), v = y->doubleValue();
                        if (op == '+') r = std::make_shared<NumberObject>(u + v);
                        else if (op == '-') r = std::make_shared<NumberObject>(u - v);
                        else if (op == '*') r = std::make_shared<NumberObject>(u * v);
                        else {
                            if (v == 0) throw EvalException("ERROR (division by zero) : /");
                            r = std::make_shared<NumberObject>(u / v);
                        }
                    }
                }
                return r;
            };
        };
        addPrimitive("+", 2, -1, arith('+', "+"));
        addPrimitive("-", 2, -1, arith('-', "-"));
        addPrimitive("*", 2, -1, arith('*', "*"));
        addPrimitive("/", 2, -1, arith('/', "/"));
        auto cmp = [](int kind, const std::string& name) {
            return [kind, name](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
                if (a.size() < 2) throw EvalException("ERROR (incorrect number of arguments) : " + name);
                for (auto& p : a)
                    if (!isNumber(p)) throw EvalException("ERROR (" + name + " with incorrect argument type) : " + pretty(p));
                for (size_t i = 0; i + 1 < a.size(); ++i) {
                    double u = asNum(a[i])->doubleValue(), v = asNum(a[i + 1])->doubleValue();
                    bool ok = (kind == 0) ? (u == v) : (kind == 1) ? (u > v) : (kind == 2) ? (u >= v) :
                              (kind == 3) ? (u < v) : (u <= v);
                    if (!ok) return e.nil();
                }
                return e.truth(true);
            };
        };
        addPrimitive("=", 2, -1, cmp(0, "="));
        addPrimitive(">", 2, -1, cmp(1, ">"));
        addPrimitive(">=", 2, -1, cmp(2, ">="));
        addPrimitive("<", 2, -1, cmp(3, "<"));
        addPrimitive("<=", 2, -1, cmp(4, "<="));
        addPrimitive("string-append", 2, -1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            std::string s;
            for (auto& p : a) {
                auto sp = std::dynamic_pointer_cast<StringObject>(p);
                if (!sp) throw EvalException("ERROR (string-append with incorrect argument type) : " + pretty(p));
                s += sp->value;
            }
            return std::make_shared<StringObject>(s);
        });
        auto strCmp = [](int kind, const std::string& name) {
            return [kind, name](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
                if (a.size() < 2) throw EvalException("ERROR (incorrect number of arguments) : " + name);
                for (auto& p : a)
                    if (!std::dynamic_pointer_cast<StringObject>(p))
                        throw EvalException("ERROR (" + name + " with incorrect argument type) : " + pretty(p));
                for (size_t i = 0; i + 1 < a.size(); ++i) {
                    auto x = std::dynamic_pointer_cast<StringObject>(a[i]);
                    auto y = std::dynamic_pointer_cast<StringObject>(a[i + 1]);
                    bool ok = (kind == 0) ? (x->value == y->value) : (kind == 1) ? (x->value > y->value) : (x->value < y->value);
                    if (!ok) return e.nil();
                }
                return e.truth(true);
            };
        };
        addPrimitive("string=?", 2, -1, strCmp(0, "string=?"));
        addPrimitive("string>?", 2, -1, strCmp(1, "string>?"));
        addPrimitive("string<?", 2, -1, strCmp(2, "string<?"));
        addPrimitive("symbol->string", 1, 1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            auto s = std::dynamic_pointer_cast<SymbolObject>(a[0]);
            if (!s) throw EvalException("ERROR (symbol->string with incorrect argument type) : " + pretty(a[0]));
            return std::make_shared<StringObject>(s->name);
        });
        addPrimitive("string->symbol", 1, 1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            auto s = std::dynamic_pointer_cast<StringObject>(a[0]);
            if (!s) throw EvalException("ERROR (string->symbol with incorrect argument type) : " + pretty(a[0]));
            return std::make_shared<SymbolObject>(s->value);
        });
        addPrimitive("number->string", 1, 1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            auto n = std::dynamic_pointer_cast<NumberObject>(a[0]);
            if (!n) throw EvalException("ERROR (number->string with incorrect argument type) : " + pretty(a[0]));
            return std::make_shared<StringObject>(n->repr(0));
        });
        addPrimitive("eqv?", 2, 2, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            Ptr x = a[0], y = a[1];
            if (x.get() == y.get()) return e.truth(true);
            if (isNil(x) && isNil(y)) return e.truth(true);
            auto xi = std::dynamic_pointer_cast<NumberObject>(x);
            auto yi = std::dynamic_pointer_cast<NumberObject>(y);
            if (xi && yi) {
                if (xi->isInt && yi->isInt) return e.truth(xi->iVal == yi->iVal);
                if (!xi->isInt && !yi->isInt) return e.truth(xi->dVal == yi->dVal);
                return e.truth(false);
            }
            auto xs = std::dynamic_pointer_cast<SymbolObject>(x);
            auto ys = std::dynamic_pointer_cast<SymbolObject>(y);
            if (xs && ys) return e.truth(xs->name == ys->name);
            auto xb = std::dynamic_pointer_cast<BoolObject>(x);
            auto yb = std::dynamic_pointer_cast<BoolObject>(y);
            if (xb && yb) return e.truth(xb->value == yb->value);
            return e.truth(false);
        });
        addPrimitive("equal?", 2, 2, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            return e.truth(deepEqual(a[0], a[1]));
        });
        addPrimitive("display-string", 1, 1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            auto s = std::dynamic_pointer_cast<StringObject>(a[0]);
            if (!s) throw EvalException("ERROR (display-string with incorrect argument type) : " + pretty(a[0]));
            std::cout << s->value;
            return std::make_shared<BoolObject>(true);
        });
        addPrimitive("newline", 0, 0, [](std::vector<Ptr>&, Evaluator&) -> Ptr {
            std::cout << "\n";
            return std::make_shared<BoolObject>(true);
        });
        addPrimitive("read", 0, 0, [](std::vector<Ptr>&, Evaluator& e) -> Ptr {
            try { return e.reader.readTopLevel(); }
            catch (ReadException& re) {
                if (re.isEof) throw EvalException("ERROR (no more input) : END-OF-FILE encountered");
                throw EvalException(re.message);
            }
        });
        addPrimitive("eval", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            Ptr res = e.eval(a[0], e.global, true);
            if (e.verboseMode) {
                if (auto msg = std::dynamic_pointer_cast<MessageObject>(res))
                    std::cout << msg->repr(0) << "\n";
            }
            return res;
        });
        addPrimitive("write", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            std::cout << pretty(a[0]);
            return e.truth(true);
        });
        addPrimitive("verbose?", 0, 0, [](std::vector<Ptr>&, Evaluator& e) -> Ptr {
            return e.truth(e.verboseMode);
        });
        addPrimitive("verbose", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            e.verboseMode = e.isTrue(a[0]);
            return e.truth(true);
        });
        addPrimitive("create-error-object", 1, 1, [](std::vector<Ptr>& a, Evaluator&) -> Ptr {
            auto s = std::dynamic_pointer_cast<StringObject>(a[0]);
            if (!s) throw EvalException("ERROR (create-error-object with incorrect argument type) : " + pretty(a[0]));
            return std::make_shared<ErrorObject>(s->value);
        });
        addPrimitive("error-object?", 1, 1, [](std::vector<Ptr>& a, Evaluator& e) -> Ptr {
            return e.truth(std::dynamic_pointer_cast<ErrorObject>(a[0]) != nullptr);
        });
        addPrimitive("clean-environment", 0, 0, [](std::vector<Ptr>&, Evaluator& e) -> Ptr {
            e.resetEnvironment();
            return std::make_shared<MessageObject>("environment cleaned");
        });
        addPrimitive("exit", 0, 0, [](std::vector<Ptr>&, Evaluator&) -> Ptr {
            throw EvalException("__EXIT__");
        });
    }
    Ptr evalCondition(Ptr expr, EnvPtr env) {
        Ptr v = eval(expr, env, false);
        if (isNoValue(v)) throw EvalException("ERROR (unbound condition) : " + pretty(expr));
        return v;
    }
    Ptr eval(Ptr expr, EnvPtr env, bool topLevel = false) {
        if (!expr) return nil();
        if (auto sym = std::dynamic_pointer_cast<SymbolObject>(expr)) return lookup(sym->name, env);
        if (std::dynamic_pointer_cast<NumberObject>(expr) || std::dynamic_pointer_cast<StringObject>(expr) ||
            std::dynamic_pointer_cast<BoolObject>(expr) || isNil(expr)) return expr;
        if (auto cons = std::dynamic_pointer_cast<ConsObject>(expr)) return evalList(cons, env, topLevel);
        return expr;
    }
    Ptr evalList(std::shared_ptr<ConsObject> cons, EnvPtr env, bool topLevel) {
        Ptr orig = cons;
        Ptr head = cons->car;
        if (auto sym = std::dynamic_pointer_cast<SymbolObject>(head)) {
            const std::string& op = sym->name;
            if (op == "quote") {
                Ptr args = cons->cdr;
                if (!isCons(args) || !isProperList(args) || !isNil(cdr(args)))
                    throw EvalException("ERROR (incorrect number of arguments) : quote");
                return car(args);
            }
            if (op == "exit") {
                if (!topLevel) throw EvalException("ERROR (level of EXIT)");
                if (!isNil(cons->cdr)) throw EvalException("ERROR (incorrect number of arguments) : exit");
                throw EvalException("__EXIT__");
            }
            if (op == "clean-environment") {
                if (!topLevel) throw EvalException("ERROR (level of CLEAN-ENVIRONMENT)");
                if (!isNil(cons->cdr)) throw EvalException("ERROR (incorrect number of arguments) : clean-environment");
                resetEnvironment();
                return std::make_shared<MessageObject>("environment cleaned");
            }
            if (op == "define") {
                if (!topLevel) throw EvalException("ERROR (level of DEFINE)");
                return handleDefine(orig);
            }
            if (op == "lambda") return handleLambda(orig);
            if (op == "if") {
                if (!isProperList(cons->cdr)) throw EvalException("ERROR (non-list) : " + pretty(orig));
                auto args = listToVector(cons->cdr);
                if (args.size() != 2 && args.size() != 3)
                    throw EvalException("ERROR (incorrect number of arguments) : if");
                if (isTrue(evalCondition(args[0], env))) return eval(args[1], env, false);
                if (args.size() == 3) return eval(args[2], env, false);
                return noValue();
            }
            if (op == "cond") {
                if (!isProperList(cons->cdr)) throw EvalException("ERROR (COND format) : " + pretty(orig));
                auto clauses = listToVector(cons->cdr);
                if (clauses.empty()) throw EvalException("ERROR (COND format) : " + pretty(orig));
                for (auto& clause : clauses) {
                    if (!isCons(clause) || !isProperList(clause))
                        throw EvalException("ERROR (COND format) : " + pretty(orig));
                    if (listToVector(clause).size() < 2)
                        throw EvalException("ERROR (COND format) : " + pretty(orig));
                }
                for (size_t i = 0; i < clauses.size(); ++i) {
                    Ptr clause = clauses[i];
                    Ptr test = car(clause);
                    bool isLast = (i + 1 == clauses.size());
                    bool ok = false;
                    if (auto ts = std::dynamic_pointer_cast<SymbolObject>(test))
                        if (ts->name == "else" && isLast) ok = true;
                    if (!ok) ok = isTrue(evalCondition(test, env));
                    if (ok) {
                        auto parts = listToVector(clause);
                        Ptr res = nil();
                        for (size_t j = 1; j < parts.size(); ++j) res = eval(parts[j], env, false);
                        return res;
                    }
                }
                return noValue();
            }
            if (op == "begin") {
                if (!isProperList(cons->cdr)) throw EvalException("ERROR (non-list) : " + pretty(orig));
                auto args = listToVector(cons->cdr);
                if (args.empty()) throw EvalException("ERROR (incorrect number of arguments) : begin");
                Ptr res = nil();
                for (auto& ae : args) res = eval(ae, env, false);
                return res;
            }
            if (op == "and") {
                if (!isProperList(cons->cdr)) throw EvalException("ERROR (non-list) : " + pretty(orig));
                auto args = listToVector(cons->cdr);
                if (args.empty()) return truth(true);
                Ptr res = truth(true);
                for (auto& ae : args) {
                    res = evalCondition(ae, env);
                    if (isNil(res)) return nil();
                }
                return res;
            }
            if (op == "or") {
                if (!isProperList(cons->cdr)) throw EvalException("ERROR (non-list) : " + pretty(orig));
                auto args = listToVector(cons->cdr);
                for (auto& ae : args) {
                    Ptr res = evalCondition(ae, env);
                    if (isTrue(res)) return res;
                }
                return nil();
            }
            if (op == "let") return handleLet(orig, env);
            if (op == "set!") {
                auto args = listToVector(cons->cdr);
                if (args.size() != 2) throw EvalException("ERROR (SET! format) : ");
                auto s = std::dynamic_pointer_cast<SymbolObject>(args[0]);
                if (!s) throw EvalException("ERROR (SET! format) : ");
                Ptr val = eval(args[1], env, false);
                if (isNoValue(val)) throw EvalException("ERROR (no return value) : " + pretty(args[1]));
                if (!env->setExisting(s->name, val)) global->define(s->name, val);
                return val;
            }
        }
        if (!isProperList(cons->cdr))
            throw EvalException("ERROR (non-list) : " + pretty(orig));
        Ptr proc = eval(head, env, false);
        if (isNoValue(proc)) throw EvalException("ERROR (no return value) : " + pretty(head));
        auto p = std::dynamic_pointer_cast<ProcObject>(proc);
        if (!p) throw EvalException("ERROR (attempt to apply non-function) : " + pretty(proc));
        auto argExprs = listToVector(cons->cdr);
        if ((int)argExprs.size() < p->minArgs || (p->maxArgs >= 0 && (int)argExprs.size() > p->maxArgs))
            throw EvalException("ERROR (incorrect number of arguments) : " + p->name);
        std::vector<Ptr> args;
        for (auto& ae : argExprs) {
            Ptr av = eval(ae, env, false);
            if (isNoValue(av))
                throw EvalException("ERROR (unbound parameter) : " + pretty(ae));
            args.push_back(av);
        }
        return apply(proc, args);
    }
    Ptr handleDefine(Ptr expr) {
        auto c = std::dynamic_pointer_cast<ConsObject>(expr);
        Ptr rest = c->cdr;
        if (!isProperList(rest)) throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
        auto args = listToVector(rest);
        if (args.empty()) throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
        Ptr target = args[0];
        if (auto sym = std::dynamic_pointer_cast<SymbolObject>(target)) {
            if (args.size() != 2 || isReservedName(sym->name))
                throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
            Ptr val = eval(args[1], global, false);
            if (isNoValue(val)) throw EvalException("ERROR (no return value) : " + pretty(args[1]));
            global->define(sym->name, val);
            return std::make_shared<MessageObject>(sym->name + " defined");
        }
        if (auto sig = std::dynamic_pointer_cast<ConsObject>(target)) {
            if (!isProperList(target) || args.size() < 2)
                throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
            auto sigv = listToVector(target);
            if (sigv.empty()) throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
            auto nameSym = std::dynamic_pointer_cast<SymbolObject>(sigv[0]);
            if (!nameSym || isReservedName(nameSym->name))
                throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
            auto proc = std::make_shared<ProcObject>(nameSym->name);
            for (size_t i = 1; i < sigv.size(); ++i) {
                auto ps = std::dynamic_pointer_cast<SymbolObject>(sigv[i]);
                if (!ps) throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
                proc->params.push_back(ps->name);
            }
            proc->body.assign(args.begin() + 1, args.end());
            proc->closure = global;
            proc->minArgs = proc->maxArgs = (int)proc->params.size();
            global->define(nameSym->name, proc);
            return std::make_shared<MessageObject>(nameSym->name + " defined");
        }
        throw EvalException("ERROR (DEFINE format) : " + pretty(expr));
    }
    Ptr handleLambda(Ptr expr) {
        auto c = std::dynamic_pointer_cast<ConsObject>(expr);
        Ptr rest = c->cdr;
        if (!isProperList(rest)) throw EvalException("ERROR (LAMBDA format) : " + pretty(expr));
        auto args = listToVector(rest);
        if (args.size() < 2) throw EvalException("ERROR (LAMBDA format) : " + pretty(expr));
        Ptr paramsSpec = args[0];
        if (!isNil(paramsSpec) && !isCons(paramsSpec))
            throw EvalException("ERROR (LAMBDA format) : " + pretty(expr));
        if (!isProperList(paramsSpec))
            throw EvalException("ERROR (LAMBDA format) : " + pretty(expr));
        auto proc = std::make_shared<ProcObject>("lambda");
        if (isCons(paramsSpec)) {
            for (auto& ps : listToVector(paramsSpec)) {
                auto sym = std::dynamic_pointer_cast<SymbolObject>(ps);
                if (!sym) throw EvalException("ERROR (LAMBDA format) : " + pretty(expr));
                proc->params.push_back(sym->name);
            }
        }
        proc->body.assign(args.begin() + 1, args.end());
        proc->closure = global;
        proc->minArgs = proc->maxArgs = (int)proc->params.size();
        return proc;
    }
    Ptr handleLet(Ptr expr, EnvPtr env) {
        auto c = std::dynamic_pointer_cast<ConsObject>(expr);
        Ptr rest = c->cdr;
        if (!isProperList(rest)) throw EvalException("ERROR (LET format) : " + pretty(expr));
        auto args = listToVector(rest);
        if (args.size() < 2) throw EvalException("ERROR (LET format) : " + pretty(expr));
        Ptr bindings = args[0];
        if (!isProperList(bindings)) throw EvalException("ERROR (LET format) : " + pretty(expr));
        auto binds = listToVector(bindings);
        std::vector<std::pair<std::string, Ptr>> items;
        for (auto& b : binds) {
            if (!isCons(b) || !isProperList(b)) throw EvalException("ERROR (LET format) : " + pretty(expr));
            auto bv = listToVector(b);
            if (bv.size() != 2) throw EvalException("ERROR (LET format) : " + pretty(expr));
            auto sym = std::dynamic_pointer_cast<SymbolObject>(bv[0]);
            if (!sym || isReservedName(sym->name)) throw EvalException("ERROR (LET format) : " + pretty(expr));
            items.push_back({sym->name, bv[1]});
        }
        auto newEnv = std::make_shared<Environment>(env);
        for (auto& item : items) {
            Ptr v = eval(item.second, env, false);
            if (isNoValue(v)) throw EvalException("ERROR (no return value) : " + pretty(item.second));
            newEnv->define(item.first, v);
        }
        Ptr res = nil();
        for (size_t i = 1; i < args.size(); ++i) res = eval(args[i], newEnv, false);
        return res;
    }
    Ptr apply(Ptr proc, std::vector<Ptr>& args) {
        auto p = std::dynamic_pointer_cast<ProcObject>(proc);
        if (!p) throw EvalException("ERROR (attempt to apply non-function) : " + pretty(proc));
        if ((int)args.size() < p->minArgs || (p->maxArgs >= 0 && (int)args.size() > p->maxArgs))
            throw EvalException("ERROR (incorrect number of arguments) : " + p->name);
        if (p->isPrimitive) return p->primitive(args, *this);
        auto newEnv = std::make_shared<Environment>(p->closure);
        for (size_t i = 0; i < p->params.size(); ++i) newEnv->define(p->params[i], args[i]);
        Ptr res = nil();
        for (auto& b : p->body) res = eval(b, newEnv, false);
        return res;
    }
};

class Printer {
public:
    static std::string print(Ptr p) { return p ? p->repr(0) : "nil"; }
};

class Interpreter {
public:
    Scanner scanner;
    Reader reader;
    std::unique_ptr<Evaluator> evaluator;
    int project;
    Interpreter(std::string input, int proj)
        : scanner(std::move(input)), reader(scanner), project(proj) {
        if (project >= 2) evaluator = std::make_unique<Evaluator>(reader);
    }
    bool isExitForm(Ptr p) {
        auto c = std::dynamic_pointer_cast<ConsObject>(p);
        if (!c) return false;
        auto s = std::dynamic_pointer_cast<SymbolObject>(c->car);
        if (!s || s->name != "exit") return false;
        return std::dynamic_pointer_cast<NilObject>(c->cdr) != nullptr;
    }
    void run() {
        std::cout << "Welcome to OurScheme!\n\n";
        if (project == 1) runReader(); else runEvaluator();
    }
    void runReader() {
        while (true) {
            std::cout << "> ";
            try {
                Ptr v = reader.readTopLevel();
                if (isExitForm(v)) { std::cout << "\nThanks for using OurScheme!\n"; return; }
                std::cout << Printer::print(v) << "\n\n";
            } catch (ReadException& e) {
                if (e.isNormalEof) { std::cout << e.message << "\nThanks for using OurScheme!\n"; return; }
                if (e.skipLine) { scanner.onErrorRecovery(); scanner.skipToEndOfLine(); scanner.readStartLine = -1; reader.clearLook(); }
                if (e.isEof) { std::cout << e.message << "\nThanks for using OurScheme!\n"; return; }
                std::cout << e.message << "\n\n";
            }
        }
    }
    void runEvaluator() {
        while (true) {
            std::cout << "> ";
            try {
                Ptr v = reader.readTopLevel();
                if (isExitForm(v)) { std::cout << "\nThanks for using OurScheme!\n"; return; }
                try {
                    Ptr res = evaluator->eval(v, evaluator->global, true);
                    if (evaluator->isNoValue(res))
                        std::cout << "ERROR (no return value) : " << Evaluator::pretty(v) << "\n\n";
                    else
                        std::cout << Printer::print(res) << "\n\n";
                } catch (Evaluator::EvalException& ee) {
                    if (ee.message == "__EXIT__") { std::cout << "\nThanks for using OurScheme!\n"; return; }
                    std::cout << ee.message << "\n\n";
                }
            } catch (ReadException& e) {
                if (e.isEof && e.message.find("no closing quote") != std::string::npos &&
                    e.message.find("END-OF-FILE") != std::string::npos) {
                    std::cout << "ERROR (no closing quote) : END-OF-LINE encountered at Line "
                              << scanner.reportedLine() << " Column " << scanner.col << "\n\n";
                    reader.clearLook();
                    continue;
                }
                if (e.isNormalEof) { std::cout << e.message << "\nThanks for using OurScheme!\n"; return; }
                if (e.skipLine) { scanner.onErrorRecovery(); scanner.skipToEndOfLine(); scanner.readStartLine = -1; reader.clearLook(); }
                if (e.isEof) {
                    std::string msg = e.message;
                    if (msg.find("no closing parenthesis") != std::string::npos)
                        msg = "ERROR (no more input) : END-OF-FILE encountered";
                    std::cout << msg << "\nThanks for using OurScheme!\n";
                    return;
                }
                std::cout << e.message << "\n\n";
            }
        }
    }
};

int main() {
    std::ios::sync_with_stdio(false);
    std::string input((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    {
        size_t p = 0;
        while (p < input.size() && (input[p] == ' ' || input[p] == '\t' || input[p] == '\r')) p++;
        size_t q = p;
        while (q < input.size() && std::isdigit((unsigned char)input[q])) q++;
        if (q > p) {
            size_t r = q;
            while (r < input.size() && (input[r] == ' ' || input[r] == '\t' || input[r] == '\r')) r++;
            if (r < input.size() && input[r] == '\n') input = input.substr(r + 1);
            else if (r >= input.size()) input.clear();
        }
    }
    Interpreter interp(std::move(input), PROJECT);
    interp.run();
    return 0;
}
