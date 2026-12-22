#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <cmath>
#include <cctype>
#include <iomanip>
#include <algorithm>
#include <stdexcept>

#ifndef PROJECT
#define PROJECT 1
#endif

using namespace std;

class Value;
using Val = shared_ptr<Value>;
class Env;

enum class VType { NIL, TRUEV, FALSEV, INT, REAL, STRING, SYMBOL, PAIR, PROC, DEFINED, CLEANED, NOVALUE };

struct ProcData {
    enum class Kind { USER, PRIM } kind;
    string name;
    vector<string> params;
    string restParam;
    vector<Val> body;
    shared_ptr<Env> closure;
    string primName;
};

struct Value {
    VType type = VType::NIL;
    long long ival = 0;
    double rval = 0;
    string str;
    Val car, cdr;
    shared_ptr<ProcData> proc;
    explicit Value(VType t) : type(t) {}
};

class Vals {
public:
    static Val nil() { static Val v = make_shared<Value>(VType::NIL); return v; }
    static Val truev() { static Val v = make_shared<Value>(VType::TRUEV); return v; }
    static Val falsev() { static Val v = make_shared<Value>(VType::FALSEV); return v; }
    static Val makeInt(long long x) { auto v = make_shared<Value>(VType::INT); v->ival = x; return v; }
    static Val makeReal(double x) { auto v = make_shared<Value>(VType::REAL); v->rval = x; return v; }
    static Val makeString(const string& s) { auto v = make_shared<Value>(VType::STRING); v->str = s; return v; }
    static Val makeSymbol(const string& s) { auto v = make_shared<Value>(VType::SYMBOL); v->str = s; return v; }
    static Val makePair(Val a, Val d) {
        auto v = make_shared<Value>(VType::PAIR); v->car = a; v->cdr = d; return v;
    }
    static Val makeDefined(const string& s) { auto v = make_shared<Value>(VType::DEFINED); v->str = s; return v; }
    static Val makeCleaned() { return make_shared<Value>(VType::CLEANED); }
    static Val noValue() { static Val v = make_shared<Value>(VType::NOVALUE); return v; }
};

class Printer {
    bool evalMode;
    static string spaces(int n) { return string(n, ' '); }
    void printPair(const Val& p, int indent, string& out) {
        out += "(";
        bool first = true;
        Val cur = p;
        while (cur && cur->type == VType::PAIR) {
            if (first) {
                out += " ";
                printRec(cur->car, indent + 2, out);
                first = false;
            } else {
                out += "\n" + spaces(indent + 2);
                printRec(cur->car, indent + 2, out);
            }
            cur = cur->cdr;
        }
        if (cur && cur->type != VType::NIL) {
            out += "\n" + spaces(indent + 2) + ".";
            out += "\n" + spaces(indent + 2);
            printRec(cur, indent + 2, out);
        }
        out += "\n" + spaces(indent) + ")";
    }
    void printRec(const Val& v, int indent, string& out) {
        if (!v) { out += "nil"; return; }
        switch (v->type) {
            case VType::NIL: out += "nil"; break;
            case VType::TRUEV: out += "#t"; break;
            case VType::FALSEV: out += "nil"; break;
            case VType::INT: out += to_string(v->ival); break;
            case VType::REAL: {
                ostringstream oss;
                oss.setf(ios::fixed);
                oss << setprecision(3) << v->rval;
                out += oss.str();
                break;
            }
            case VType::STRING: out += "\"" + v->str + "\""; break;
            case VType::SYMBOL: out += v->str; break;
            case VType::PAIR: printPair(v, indent, out); break;
            case VType::PROC:
                out += "#<procedure " + (v->proc ? v->proc->name : string("lambda")) + ">";
                break;
            case VType::DEFINED: out += v->str + " defined"; break;
            case VType::CLEANED: out += "environment cleaned"; break;
            case VType::NOVALUE: out += "no return value"; break;
        }
    }
public:
    explicit Printer(bool eval = false) : evalMode(eval) {}
    string print(const Val& v) {
        string out;
        printRec(v, 0, out);
        return out;
    }
};

class Env {
public:
    shared_ptr<Env> parent;
    map<string, Val> bindings;
    explicit Env(shared_ptr<Env> p = nullptr) : parent(p) {}
    bool lookup(const string& name, Val& out) {
        auto it = bindings.find(name);
        if (it != bindings.end()) { out = it->second; return true; }
        if (parent) return parent->lookup(name, out);
        return false;
    }
    bool setExisting(const string& name, Val v) {
        auto it = bindings.find(name);
        if (it != bindings.end()) { it->second = v; return true; }
        if (parent) return parent->setExisting(name, v);
        return false;
    }
    void define(const string& name, Val v) { bindings[name] = v; }
};

struct ExitSignal {};
struct EvalError : public runtime_error {
    explicit EvalError(const string& s) : runtime_error(s) {}
};

class Reader {
public:
    enum class TokKind { LPAREN, RPAREN, DOT, ATOM, STRING, QUOTE, END };
    struct Token {
        TokKind kind = TokKind::END;
        string text;
        int line = 1, col = 1;
        Val value;
    };
    struct ParseFailure {
        string message;
        bool eof = false;
    };
private:
    string input;
    size_t pos = 0;
    int line = 1, col = 1;
    bool evalMode;

    bool atEnd() const { return pos >= input.size(); }
    char peek() const { return pos < input.size() ? input[pos] : '\0'; }
    char get() {
        char c = input[pos++];
        if (c == '\n') { line++; col = 1; }
        else col++;
        return c;
    }
    static bool isDelim(char c) {
        return c == '\0' || isspace((unsigned char)c) || c == '(' || c == ')' || c == '"' || c == ';' || c == '\'';
    }
    void skipSpaceAndComments() {
        while (!atEnd()) {
            char c = peek();
            if (isspace((unsigned char)c)) { get(); continue; }
            if (c == ';') {
                while (!atEnd() && peek() != '\n') get();
                continue;
            }
            break;
        }
    }
    int reportLine() const { return line < 1 ? 1 : line; }
    int reportLine(int l) const { return l < 1 ? 1 : l; }
    void skipToNextLine() {
        while (!atEnd() && peek() != '\n') get();
        if (!atEnd()) get();
    }
    static bool isNumberText(const string& s, bool& isReal) {
        if (s.empty()) return false;
        size_t i = 0;
        if (s[i] == '+' || s[i] == '-') i++;
        if (i >= s.size()) return false;
        bool digitsBefore = false, dot = false, digitsAfter = false;
        for (; i < s.size(); i++) {
            char c = s[i];
            if (isdigit((unsigned char)c)) {
                if (dot) digitsAfter = true; else digitsBefore = true;
            } else if (c == '.' && !dot) {
                dot = true;
            } else return false;
        }
        if (!digitsBefore && !digitsAfter) return false;
        isReal = dot;
        return true;
    }
    Token makeAtomToken(const string& s, int l, int c) {
        Token t; t.text = s; t.line = l; t.col = c;
        if (s == ".") { t.kind = TokKind::DOT; return t; }
        t.kind = TokKind::ATOM;
        if (s == "nil") { t.value = Vals::nil(); return t; }
        if (s == "#t" || s == "t") { t.value = Vals::truev(); return t; }
        if (s == "#f") { t.value = Vals::nil(); return t; }
        bool isReal = false;
        if (isNumberText(s, isReal)) {
            try {
                if (isReal) {
                    size_t used = 0;
                    double d = stod(s, &used);
                    if (used == s.size()) { t.value = Vals::makeReal(d); return t; }
                } else {
                    string txt = s;
                    if (!txt.empty() && txt[0] == '+') txt = txt.substr(1);
                    size_t used = 0;
                    long long x = stoll(txt, &used);
                    if (used == txt.size()) { t.value = Vals::makeInt(x); return t; }
                }
            } catch (...) {}
        }
        t.value = Vals::makeSymbol(s);
        return t;
    }
    Token readToken(ParseFailure& fail) {
        skipSpaceAndComments();
        Token t;
        if (atEnd()) { t.kind = TokKind::END; t.line = line; t.col = col; return t; }
        t.line = line; t.col = col;
        char c = peek();
        if (c == '(') { get(); t.kind = TokKind::LPAREN; t.text = "("; return t; }
        if (c == ')') { get(); t.kind = TokKind::RPAREN; t.text = ")"; return t; }
        if (c == '\'') { get(); t.kind = TokKind::QUOTE; t.text = "'"; return t; }
        if (c == '"') {
            get();
            string s;
            bool closed = false;
            while (!atEnd()) {
                char ch = peek();
                if (ch == '\n') break;
                get();
                if (ch == '\\') {
                    if (atEnd()) break;
                    char e = peek();
                    if (e == '\n') break;
                    get();
                    if (e == 'n') s += '\n';
                    else if (e == 't') s += '\t';
                    else if (e == '"') s += '"';
                    else if (e == '\\') s += '\\';
                    else { s += '\\'; s += e; }
                } else if (ch == '"') {
                    closed = true;
                    break;
                } else {
                    s += ch;
                }
            }
            if (!closed) {
                fail.message = "ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                               to_string(reportLine()) + " Column " + to_string(col);
                fail.eof = false;
                return t;
            }
            t.kind = TokKind::STRING;
            t.value = Vals::makeString(s);
            return t;
        }
        string atom;
        while (!atEnd() && !isDelim(peek())) {
            atom += get();
        }
        return makeAtomToken(atom, t.line, t.col);
    }

    int readExprRec(Val& out, ParseFailure& fail) {
        skipSpaceAndComments();
        if (atEnd()) {
            fail.message = "ERROR (no more input) : END-OF-FILE encountered";
            fail.eof = true;
            return 2;
        }
        int pl = line, pc = col;
        char c = peek();
        if (c == '\'') {
            get();
            Val inner;
            int r = readExprRec(inner, fail);
            if (r != 0) return r;
            out = Vals::makePair(Vals::makeSymbol("quote"), Vals::makePair(inner, Vals::nil()));
            return 0;
        }
        if (c == ')') {
            fail.message = "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                           to_string(reportLine(pl)) + " Column " + to_string(pc) + " is >>)<<";
            fail.eof = false;
            return 1;
        }
        if (c == '(') {
            get();
            skipSpaceAndComments();
            if (atEnd()) {
                fail.message = "ERROR (no more input) : END-OF-FILE encountered";
                fail.eof = true;
                return 2;
            }
            if (peek() == ')') {
                get();
                out = Vals::nil();
                return 0;
            }
            vector<Val> elems;
            Val tail = Vals::nil();
            while (true) {
                skipSpaceAndComments();
                if (atEnd()) {
                    fail.message = "ERROR (no more input) : END-OF-FILE encountered";
                    fail.eof = true;
                    return 2;
                }
                int sl = line, sc = col;
                char ch = peek();
                if (ch == ')') {
                    get();
                    break;
                }
                if (ch == '.') {
                    size_t savePos = pos; int saveLine = line, saveCol = col;
                    get();
                    bool isDotTok = atEnd() || isDelim(peek());
                    pos = savePos; line = saveLine; col = saveCol;
                    if (isDotTok) {
                        if (elems.empty()) {
                            fail.message = "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                                           to_string(reportLine(sl)) + " Column " + to_string(sc) + " is >>.<<";
                            fail.eof = false;
                            return 1;
                        }
                        get();
                        skipSpaceAndComments();
                        if (atEnd()) {
                            fail.message = "ERROR (no more input) : END-OF-FILE encountered";
                            fail.eof = true;
                            return 2;
                        }
                        Val tailVal;
                        int r = readExprRec(tailVal, fail);
                        if (r != 0) return r;
                        tail = tailVal;
                        skipSpaceAndComments();
                        if (atEnd()) {
                            fail.message = "ERROR (no more input) : END-OF-FILE encountered";
                            fail.eof = true;
                            return 2;
                        }
                        if (peek() == ')') {
                            get();
                            break;
                        } else {
                            int bl = line, bc = col;
                            string tokText;
                            if (peek() == '.' && (pos + 1 >= input.size() || isDelim(input[pos + 1]))) tokText = ".";
                            else if (peek() == '(') tokText = "(";
                            else if (peek() == '"') tokText = "\"";
                            else if (peek() == '\'') tokText = "'";
                            else {
                                size_t j = pos;
                                while (j < input.size() && !isDelim(input[j])) j++;
                                tokText = input.substr(pos, j - pos);
                            }
                            fail.message = "ERROR (unexpected token) : ')' expected when token at Line " +
                                           to_string(reportLine(bl)) + " Column " + to_string(bc) + " is >>" + tokText + "<<";
                            fail.eof = false;
                            return 1;
                        }
                    }
                }
                Val elem;
                int r = readExprRec(elem, fail);
                if (r != 0) return r;
                elems.push_back(elem);
            }
            out = tail;
            for (int i = (int)elems.size() - 1; i >= 0; i--) {
                out = Vals::makePair(elems[i], out);
            }
            return 0;
        }
        Token t = readToken(fail);
        if (!fail.message.empty()) return 1;
        if (t.kind == TokKind::END) {
            fail.message = "ERROR (no more input) : END-OF-FILE encountered";
            fail.eof = true;
            return 2;
        }
        if (t.kind == TokKind::RPAREN) {
            fail.message = "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                           to_string(reportLine(t.line)) + " Column " + to_string(t.col) + " is >>)<<";
            fail.eof = false;
            return 1;
        }
        if (t.kind == TokKind::DOT) {
            fail.message = "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                           to_string(reportLine(t.line)) + " Column " + to_string(t.col) + " is >>.<<";
            fail.eof = false;
            return 1;
        }
        out = t.value;
        return 0;
    }
public:
    Reader(const string& in, bool eval) : input(in), evalMode(eval) {}
    int readExpr(Val& out, ParseFailure& fail) {
        fail.message.clear(); fail.eof = false;
        line = (pos == 0 || input[pos-1] == '\n') ? 1 : 0;
        col = 1;
        skipSpaceAndComments();
        if (line == 0) line = 1;
        int r = readExprRec(out, fail);
        if (r == 1) skipToNextLine();
        return r;
    }
};

class Evaluator {
public:
    shared_ptr<Env> global;
    bool exitRequested = false;
    bool evalMode;
    Reader* sharedReader = nullptr;
    bool verboseMode = true;
    int evalDepth = 0;
    struct DepthGuard {
        Evaluator* e;
        explicit DepthGuard(Evaluator* ev) : e(ev) { e->evalDepth++; }
        ~DepthGuard() { e->evalDepth--; }
    };
    Evaluator(bool ev) : evalMode(ev) { global = make_shared<Env>(); installPrimitives(); }
    void setReader(Reader* r) { sharedReader = r; }
    shared_ptr<Env> makeChild(shared_ptr<Env> p) { return make_shared<Env>(p); }
    static string pretty(const Val& v) { Printer p(false); return p.print(v); }
    static bool isNil(const Val& v) { return !v || v->type == VType::NIL; }
    static bool isTrue(const Val& v) { return !isNil(v); }
    static bool isNumber(const Val& v) { return v && (v->type == VType::INT || v->type == VType::REAL); }
    static bool isSymbol(const Val& v, const string& s) { return v && v->type == VType::SYMBOL && v->str == s; }
    static double numD(const Val& v) { return v->type == VType::INT ? (double)v->ival : v->rval; }
    static long long numI(const Val& v) { if (v->type == VType::INT) return v->ival; return (long long)v->rval; }

    static const std::vector<std::string>& primitiveNames() {
        static const std::vector<std::string> names = {"cons","car","cdr","list","pair?","null?","integer?","real?","number?",
            "string?","boolean?","symbol?","procedure?","eqv?","equal?","+","-","*","/",
            ">",">=","<","<=","=","not","string-append","string>?","string<?","string=?",
            "list?","set-car!","set-cdr!","exit","atom?",
            "symbol->string","number->string","string->symbol","display-string","newline","write",
            "read","eval","create-error-object","error-object?","verbose?","verbose"};
        return names;
    }
    static const std::vector<std::string>& specialNames() {
        static const std::vector<std::string> names = {"quote","define","if","cond","begin","and","or",
            "lambda","let","let*","letrec","set!","exit","clean-environment"};
        return names;
    }
    bool isReservedName(const string& s) {
        for (auto& x : primitiveNames()) if (x == s) return true;
        for (auto& x : specialNames()) if (x == s) return true;
        return false;
    }
    Val makePrim(const string& name) {
        auto p = make_shared<ProcData>();
        p->kind = ProcData::Kind::PRIM;
        p->name = name;
        p->primName = name;
        auto v = make_shared<Value>(VType::PROC);
        v->proc = p;
        return v;
    }
    void installPrimitives() {
        for (auto& n : primitiveNames()) global->define(n, makePrim(n));
    }
    void checkPrimArity(const string& name, size_t n) {
        static const map<string, pair<int,int>> specs = {
            {"cons",{2,2}},{"car",{1,1}},{"cdr",{1,1}},{"set-car!",{2,2}},{"set-cdr!",{2,2}},
            {"list",{0,-1}},{"pair?",{1,1}},{"null?",{1,1}},{"integer?",{1,1}},{"real?",{1,1}},
            {"number?",{1,1}},{"string?",{1,1}},{"boolean?",{1,1}},{"symbol?",{1,1}},{"procedure?",{1,1}},
            {"eqv?",{2,2}},{"equal?",{2,2}},{"+",{2,-1}},{"-",{2,-1}},{"*",{2,-1}},{"/",{2,-1}},
            {">",{2,-1}},{">=",{2,-1}},{"<",{2,-1}},{"<=",{2,-1}},{"=",{2,-1}},{"not",{1,1}},
            {"string-append",{2,-1}},{"string>?",{2,-1}},{"string<?",{2,-1}},{"string=?",{2,-1}},
            {"list?",{1,1}},
            {"exit",{0,0}},{"atom?",{1,1}},
            {"symbol->string",{1,1}},{"number->string",{1,1}},{"string->symbol",{1,1}},
            {"display-string",{1,1}},{"newline",{0,0}},{"write",{1,1}},
            {"read",{0,0}},{"eval",{1,1}},{"create-error-object",{1,1}},{"error-object?",{1,1}},{"verbose?",{0,0}},{"verbose",{1,1}}
        };
        auto it = specs.find(name);
        if (it == specs.end()) return;
        int mn = it->second.first, mx = it->second.second;
        if ((int)n < mn || (mx >= 0 && (int)n > mx))
            throw EvalError("ERROR (incorrect number of arguments) : " + name);
    }
    Val listFromVector(const vector<Val>& v) {
        Val res = Vals::nil();
        for (int i = (int)v.size() - 1; i >= 0; i--) res = Vals::makePair(v[i], res);
        return res;
    }
    vector<Val> vectorFromList(const Val& v) {
        vector<Val> out;
        Val cur = v;
        while (cur && cur->type == VType::PAIR) { out.push_back(cur->car); cur = cur->cdr; }
        return out;
    }
    bool isProperList(const Val& v) {
        Val cur = v;
        while (cur && cur->type == VType::PAIR) cur = cur->cdr;
        return isNil(cur);
    }
    bool equalVals(const Val& a, const Val& b) {
        if (a == b) return true;
        if (!a || !b) return false;
        if (a->type != b->type) {
            if (isNumber(a) && isNumber(b)) return numD(a) == numD(b);
            return false;
        }
        switch (a->type) {
            case VType::NIL: return true;
            case VType::TRUEV: return true;
            case VType::FALSEV: return true;
            case VType::INT: return a->ival == b->ival;
            case VType::REAL: return a->rval == b->rval;
            case VType::STRING: return a->str == b->str;
            case VType::SYMBOL: return a->str == b->str;
            case VType::PAIR: return equalVals(a->car, b->car) && equalVals(a->cdr, b->cdr);
            default: return false;
        }
    }
    bool eqvVals(const Val& a, const Val& b) {
        if (a == b) return true;
        if (!a || !b) return false;
        if (isNumber(a) && isNumber(b)) {
            if (a->type != b->type) return false;
            return a->type == VType::INT ? a->ival == b->ival : a->rval == b->rval;
        }
        if (a->type == VType::SYMBOL && b->type == VType::SYMBOL) return a->str == b->str;
        if (a->type == VType::NIL && b->type == VType::NIL) return true;
        if (a->type == VType::TRUEV && b->type == VType::TRUEV) return true;
        if (a->type == VType::FALSEV && b->type == VType::FALSEV) return true;
        return false;
    }
    Val evalSeq(const vector<Val>& exprs, shared_ptr<Env> env) {
        Val res = Vals::nil();
        for (auto& e : exprs) res = eval(e, env);
        return res;
    }
    Val eval(const Val& expr, shared_ptr<Env> env) {
        DepthGuard dg(this);
        if (!expr) return Vals::nil();
        switch (expr->type) {
            case VType::NIL: case VType::TRUEV: case VType::FALSEV:
            case VType::INT: case VType::REAL: case VType::STRING:
            case VType::PROC: case VType::DEFINED: case VType::CLEANED:
                return expr;
            case VType::SYMBOL: {
                Val v;
                if (!env->lookup(expr->str, v))
                    throw EvalError("ERROR (unbound symbol) : " + expr->str);
                return v;
            }
            case VType::PAIR: {
                if (!isProperList(expr))
                    throw EvalError("ERROR (non-list) : " + pretty(expr));
                Val head = expr->car;
                vector<Val> args = vectorFromList(expr->cdr);
                if (head && head->type == VType::SYMBOL) {
                    const string& name = head->str;
                    if (name == "quote") {
                        if (args.size() != 1) throw EvalError("ERROR (incorrect number of arguments) : quote");
                        return args[0];
                    }
                    if (name == "define") return evalDefine(expr, args, env);
                    if (name == "if") return evalIf(expr, args, env);
                    if (name == "cond") return evalCond(expr, args, env);
                    if (name == "begin") {
                        if (args.empty()) throw EvalError("ERROR (incorrect number of arguments) : begin");
                        return evalSeq(args, env);
                    }
                    if (name == "and") return evalAnd(args, env);
                    if (name == "or") return evalOr(args, env);
                    if (name == "lambda") return evalLambda(expr, args, env, "lambda");
                    if (name == "let") return evalLet(expr, args, env);
                    if (name == "let*") return evalLetStar(expr, args, env);
                    if (name == "letrec") return evalLetRec(expr, args, env);
                    if (name == "set!") return evalSet(args, env);
                    if (name == "exit") {
                        if (evalDepth != 1) throw EvalError("ERROR (level of EXIT)");
                        if (!args.empty()) throw EvalError("ERROR (incorrect number of arguments) : exit");
                        exitRequested = true; throw ExitSignal();
                    }
                    if (name == "clean-environment") return evalClean(expr, args);
                    Val direct;
                    if (env->lookup(name, direct) && direct && direct->type == VType::PROC &&
                        direct->proc && direct->proc->kind == ProcData::Kind::PRIM) {
                        checkPrimArity(name, args.size());
                        vector<Val> evaled; evaled.reserve(args.size());
                        for (auto& a : args) {
                            Val av = eval(a, env);
#if PROJECT >= 3
                            if (av && av->type == VType::NOVALUE)
                                throw EvalError("ERROR (unbound parameter) : " + pretty(a));
#endif
                            evaled.push_back(av);
                        }
                        return apply(direct, evaled, env);
                    }
                }
                Val fn = eval(head, env);
#if PROJECT >= 3
                if (fn && fn->type == VType::NOVALUE)
                    throw EvalError("ERROR (no return value) : " + pretty(head));
#endif
                if (!fn || fn->type != VType::PROC)
                    throw EvalError("ERROR (attempt to apply non-function) : " + pretty(fn));
#if PROJECT >= 3
                if (fn->proc && fn->proc->kind == ProcData::Kind::USER) {
                    auto up = fn->proc;
                    if (up->restParam.empty()) {
                        if (args.size() != up->params.size())
                            throw EvalError("ERROR (incorrect number of arguments) : " + up->name);
                    } else if (args.size() < up->params.size()) {
                        throw EvalError("ERROR (incorrect number of arguments) : " + up->name);
                    }
                }
#endif
                vector<Val> evaled; evaled.reserve(args.size());
                for (auto& a : args) {
                    Val av = eval(a, env);
#if PROJECT >= 3
                    if (av && av->type == VType::NOVALUE)
                        throw EvalError("ERROR (unbound parameter) : " + pretty(a));
#endif
                    evaled.push_back(av);
                }
                return apply(fn, evaled, env);
            }
            default: return expr;
        }
    }
    Val evalDefine(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
        if (evalDepth != 1) throw EvalError("ERROR (level of DEFINE)");
        if (args.size() < 2) throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
        if (args[0] && args[0]->type == VType::SYMBOL) {
            if (args.size() != 2 || isReservedName(args[0]->str))
                throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
            Val val = eval(args[1], env);
#if PROJECT >= 3
            if (val && val->type == VType::NOVALUE)
                throw EvalError("ERROR (no return value) : " + pretty(args[1]));
#endif
            env->define(args[0]->str, val);
            return Vals::makeDefined(args[0]->str);
        }
        if (args[0] && args[0]->type == VType::PAIR) {
            Val sig = args[0];
            if (!sig->car || sig->car->type != VType::SYMBOL || isReservedName(sig->car->str))
                throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
            auto p = make_shared<ProcData>();
            p->kind = ProcData::Kind::USER;
            p->name = sig->car->str;
            p->closure = env;
            Val cur = sig->cdr;
#if PROJECT >= 3
            if (!cur || (cur->type != VType::NIL && cur->type != VType::PAIR) || !isProperList(cur))
                throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
#endif
            while (cur && cur->type == VType::PAIR) {
                if (!cur->car || cur->car->type != VType::SYMBOL)
                    throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
                p->params.push_back(cur->car->str);
                cur = cur->cdr;
            }
#if PROJECT < 3
            if (cur && cur->type == VType::SYMBOL) p->restParam = cur->str;
            else if (!cur || cur->type != VType::NIL)
                throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
#endif
            p->body.assign(args.begin() + 1, args.end());
            auto v = make_shared<Value>(VType::PROC);
            v->proc = p;
            env->define(p->name, v);
            return Vals::makeDefined(p->name);
        }
        throw EvalError("ERROR (DEFINE format) : " + pretty(expr));
    }
    Val evalClean(const Val& expr, const vector<Val>& args) {
        if (!args.empty()) throw EvalError("ERROR (incorrect number of arguments) : clean-environment");
        if (evalDepth != 1) throw EvalError("ERROR (level of CLEAN-ENVIRONMENT)");
        global = make_shared<Env>();
        installPrimitives();
        return Vals::makeCleaned();
    }
    Val evalLambda(const Val& expr, const vector<Val>& args, shared_ptr<Env> env, const string& name) {
#if PROJECT >= 3
        if (args.size() < 2) throw EvalError("ERROR (LAMBDA format) : " + pretty(expr));
        Val plist = args[0];
        if (!plist || (plist->type != VType::NIL && plist->type != VType::PAIR) || !isProperList(plist))
            throw EvalError("ERROR (LAMBDA format) : " + pretty(expr));
        auto p = make_shared<ProcData>();
        p->kind = ProcData::Kind::USER;
        p->name = name;
        p->closure = env;
        Val cur = plist;
        while (cur && cur->type == VType::PAIR) {
            if (!cur->car || cur->car->type != VType::SYMBOL)
                throw EvalError("ERROR (LAMBDA format) : " + pretty(expr));
            p->params.push_back(cur->car->str);
            cur = cur->cdr;
        }
        p->body.assign(args.begin() + 1, args.end());
        auto v = make_shared<Value>(VType::PROC);
        v->proc = p;
        return v;
#else
        if (args.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : lambda");
        auto p = make_shared<ProcData>();
        p->kind = ProcData::Kind::USER;
        p->name = name;
        p->closure = env;
        Val plist = args[0];
        if (plist->type == VType::SYMBOL) {
            p->restParam = plist->str;
        } else {
            Val cur = plist;
            while (cur && cur->type == VType::PAIR) {
                if (cur->car->type != VType::SYMBOL) throw EvalError("ERROR (incorrect number of arguments) : lambda");
                p->params.push_back(cur->car->str);
                cur = cur->cdr;
            }
            if (cur && cur->type == VType::SYMBOL) p->restParam = cur->str;
        }
        p->body.assign(args.begin() + 1, args.end());
        auto v = make_shared<Value>(VType::PROC);
        v->proc = p;
        return v;
#endif
    }
    Val evalIf(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
        if (args.size() < 2 || args.size() > 3)
            throw EvalError("ERROR (incorrect number of arguments) : if");
        Val cond = eval(args[0], env);
#if PROJECT >= 3
        if (cond && cond->type == VType::NOVALUE)
            throw EvalError("ERROR (unbound condition) : " + pretty(args[0]));
#endif
        if (isTrue(cond)) return eval(args[1], env);
        if (args.size() == 3) return eval(args[2], env);
#if PROJECT >= 3
        return Vals::noValue();
#else
        throw EvalError("ERROR (no return value) : " + pretty(expr));
#endif
    }
    Val evalCond(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
        if (args.empty()) throw EvalError("ERROR (COND format) : " + pretty(expr));
        vector<pair<Val, vector<Val>>> clauses;
        for (auto& clause : args) {
            if (!clause || clause->type != VType::PAIR || !isProperList(clause))
                throw EvalError("ERROR (COND format) : " + pretty(expr));
            vector<Val> body = vectorFromList(clause->cdr);
            if (body.empty()) throw EvalError("ERROR (COND format) : " + pretty(expr));
            clauses.push_back({clause->car, body});
        }
        for (size_t i = 0; i < clauses.size(); i++) {
            Val test = clauses[i].first;
            bool last = (i + 1 == clauses.size());
            if (last && isSymbol(test, "else")) return evalSeq(clauses[i].second, env);
            Val tv = eval(test, env);
#if PROJECT >= 3
            if (tv && tv->type == VType::NOVALUE)
                throw EvalError("ERROR (unbound condition) : " + pretty(test));
#endif
            if (isTrue(tv)) return evalSeq(clauses[i].second, env);
        }
#if PROJECT >= 3
        return Vals::noValue();
#else
        throw EvalError("ERROR (no return value) : " + pretty(expr));
#endif
    }
    Val evalAnd(const vector<Val>& args, shared_ptr<Env> env) {
        if (args.empty()) return Vals::truev();
        Val res = Vals::truev();
        for (auto& a : args) {
            res = eval(a, env);
#if PROJECT >= 3
            if (res && res->type == VType::NOVALUE)
                throw EvalError("ERROR (unbound condition) : " + pretty(a));
#endif
            if (isNil(res)) return Vals::nil();
        }
        return res;
    }
    Val evalOr(const vector<Val>& args, shared_ptr<Env> env) {
        if (args.empty()) return Vals::nil();
        Val res = Vals::nil();
        for (auto& a : args) {
            res = eval(a, env);
#if PROJECT >= 3
            if (res && res->type == VType::NOVALUE)
                throw EvalError("ERROR (unbound condition) : " + pretty(a));
#endif
            if (!isNil(res)) return res;
        }
        return res;
    }
    bool validateBindings(const Val& bindings, vector<pair<string, Val>>& out) {
        if (!bindings || bindings->type == VType::NIL) return true;
        if (bindings->type != VType::PAIR || !isProperList(bindings)) return false;
        vector<Val> binds = vectorFromList(bindings);
        for (auto& b : binds) {
            if (!b || b->type != VType::PAIR) return false;
            vector<Val> pair = vectorFromList(b);
            if (pair.size() != 2 || !pair[0] || pair[0]->type != VType::SYMBOL) return false;
            if (isReservedName(pair[0]->str)) return false;
            out.push_back({pair[0]->str, pair[1]});
        }
        return true;
    }
    [[noreturn]] void letFormatError(const Val& expr, const Val& bindings) {
#if PROJECT >= 3
        (void)bindings;
        throw EvalError("ERROR (LET format) : " + pretty(expr));
#else
        (void)expr;
        throw EvalError("ERROR (let format) : " + pretty(bindings));
#endif
    }
    [[noreturn]] void letStarFormatError(const Val& expr, const Val& bindings) {
#if PROJECT >= 3
        (void)bindings;
        throw EvalError("ERROR (LET* format) : " + pretty(expr));
#else
        (void)expr;
        throw EvalError("ERROR (let* format) : " + pretty(bindings));
#endif
    }
    [[noreturn]] void letRecFormatError(const Val& expr, const Val& bindings) {
#if PROJECT >= 3
        (void)bindings;
        throw EvalError("ERROR (LETREC format) : " + pretty(expr));
#else
        (void)expr;
        throw EvalError("ERROR (letrec format) : " + pretty(bindings));
#endif
    }
    Val evalLet(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
#if PROJECT >= 3
        if (args.size() < 2) letFormatError(expr, Vals::nil());
#else
        if (args.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : let");
#endif
        vector<pair<string, Val>> binds;
        if (!validateBindings(args[0], binds)) letFormatError(expr, args[0]);
        vector<pair<string, Val>> evals;
        for (auto& kv : binds) {
            Val iv = eval(kv.second, env);
#if PROJECT >= 3
            if (iv && iv->type == VType::NOVALUE)
                throw EvalError("ERROR (no return value) : " + pretty(kv.second));
#endif
            evals.push_back({kv.first, iv});
        }
        auto child = makeChild(env);
        for (auto& kv : evals) child->define(kv.first, kv.second);
        return evalSeq(vector<Val>(args.begin() + 1, args.end()), child);
    }
    Val evalLetStar(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
#if PROJECT >= 3
        if (args.size() < 2) letStarFormatError(expr, Vals::nil());
#else
        if (args.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : let*");
#endif
        vector<pair<string, Val>> binds;
        if (!validateBindings(args[0], binds)) letStarFormatError(expr, args[0]);
        auto cur = env;
        for (auto& kv : binds) {
            Val val = eval(kv.second, cur);
#if PROJECT >= 3
            if (val && val->type == VType::NOVALUE)
                throw EvalError("ERROR (no return value) : " + pretty(kv.second));
#endif
            auto next = makeChild(cur);
            next->define(kv.first, val);
            cur = next;
        }
        return evalSeq(vector<Val>(args.begin() + 1, args.end()), cur);
    }
    Val evalLetRec(const Val& expr, const vector<Val>& args, shared_ptr<Env> env) {
#if PROJECT >= 3
        if (args.size() < 2) letRecFormatError(expr, Vals::nil());
#else
        if (args.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : letrec");
#endif
        vector<pair<string, Val>> binds;
        if (!validateBindings(args[0], binds)) letRecFormatError(expr, args[0]);
        auto child = makeChild(env);
        for (auto& kv : binds) child->define(kv.first, Vals::nil());
        vector<Val> vals;
        for (auto& kv : binds) {
            Val iv = eval(kv.second, child);
#if PROJECT >= 3
            if (iv && iv->type == VType::NOVALUE)
                throw EvalError("ERROR (no return value) : " + pretty(kv.second));
#endif
            vals.push_back(iv);
        }
        for (size_t i = 0; i < binds.size(); i++) child->define(binds[i].first, vals[i]);
        return evalSeq(vector<Val>(args.begin() + 1, args.end()), child);
    }
    Val evalSet(const vector<Val>& args, shared_ptr<Env> env) {
        if (args.size() != 2 || args[0]->type != VType::SYMBOL) throw EvalError("ERROR (incorrect number of arguments) : set!");
        Val val = eval(args[1], env);
#if PROJECT >= 4
        if (!env->setExisting(args[0]->str, val)) global->define(args[0]->str, val);
        return val;
#else
        if (!env->setExisting(args[0]->str, val)) throw EvalError("ERROR (unbound symbol) : " + args[0]->str);
        return Vals::nil();
#endif
    }
    Val apply(const Val& fn, const vector<Val>& args, shared_ptr<Env> callerEnv) {
        auto p = fn->proc;
        if (!p) throw EvalError("ERROR (attempt to apply non-function) : " + pretty(fn));
        if (p->kind == ProcData::Kind::PRIM) return applyPrim(p->primName, args, callerEnv);
#if PROJECT >= 3
        auto child = makeChild(global);
#else
        auto child = makeChild(p->closure);
#endif
        if (p->restParam.empty()) {
            if (args.size() != p->params.size())
                throw EvalError("ERROR (incorrect number of arguments) : " + p->name);
            for (size_t i = 0; i < p->params.size(); i++) child->define(p->params[i], args[i]);
        } else {
            if (args.size() < p->params.size())
                throw EvalError("ERROR (incorrect number of arguments) : " + p->name);
            for (size_t i = 0; i < p->params.size(); i++) child->define(p->params[i], args[i]);
            vector<Val> rest(args.begin() + p->params.size(), args.end());
            child->define(p->restParam, listFromVector(rest));
        }
        return evalSeq(p->body, child);
    }
    static bool allInts(const vector<Val>& a) {
        for (auto& x : a) if (!x || x->type != VType::INT) return false;
        return true;
    }
    static bool allNumbers(const vector<Val>& a) {
        for (auto& x : a) if (!x || (x->type != VType::INT && x->type != VType::REAL)) return false;
        return true;
    }
    void typeError(const string& name, const Val& v) {
        throw EvalError("ERROR (" + name + " with incorrect argument type) : " + pretty(v));
    }
    Val applyPrim(const string& name, const vector<Val>& a, shared_ptr<Env> env) {
        auto require = [&](size_t n) {
            if (a.size() != n) throw EvalError("ERROR (incorrect number of arguments) : " + name);
        };
        if (name == "cons") { require(2); return Vals::makePair(a[0], a[1]); }
        if (name == "car") {
            require(1);
            if (!a[0] || a[0]->type != VType::PAIR) typeError("car", a[0]);
            return a[0]->car;
        }
        if (name == "cdr") {
            require(1);
            if (!a[0] || a[0]->type != VType::PAIR) typeError("cdr", a[0]);
            return a[0]->cdr;
        }
        if (name == "set-car!") {
            require(2);
            if (!a[0] || a[0]->type != VType::PAIR) typeError("set-car!", a[0]);
            a[0]->car = a[1]; return Vals::nil();
        }
        if (name == "set-cdr!") {
            require(2);
            if (!a[0] || a[0]->type != VType::PAIR) typeError("set-cdr!", a[0]);
            a[0]->cdr = a[1]; return Vals::nil();
        }
        if (name == "list") return listFromVector(a);
        if (name == "pair?") { require(1); return (a[0] && a[0]->type == VType::PAIR) ? Vals::truev() : Vals::nil(); }
        if (name == "atom?") { require(1); return (a[0] && a[0]->type == VType::PAIR) ? Vals::nil() : Vals::truev(); }
        if (name == "list?") { require(1); return isProperList(a[0]) ? Vals::truev() : Vals::nil(); }
        if (name == "null?") { require(1); return isNil(a[0]) ? Vals::truev() : Vals::nil(); }
        if (name == "integer?") { require(1); return (a[0] && a[0]->type == VType::INT) ? Vals::truev() : Vals::nil(); }
        if (name == "real?" || name == "number?") { require(1); return isNumber(a[0]) ? Vals::truev() : Vals::nil(); }
        if (name == "string?") { require(1); return (a[0] && a[0]->type == VType::STRING) ? Vals::truev() : Vals::nil(); }
        if (name == "boolean?") { require(1); return (a[0] && (a[0]->type == VType::TRUEV || a[0]->type == VType::NIL)) ? Vals::truev() : Vals::nil(); }
        if (name == "symbol?") { require(1); return (a[0] && a[0]->type == VType::SYMBOL) ? Vals::truev() : Vals::nil(); }
        if (name == "procedure?") { require(1); return (a[0] && a[0]->type == VType::PROC) ? Vals::truev() : Vals::nil(); }
        if (name == "eqv?") { require(2); return eqvVals(a[0], a[1]) ? Vals::truev() : Vals::nil(); }
        if (name == "equal?") { require(2); return equalVals(a[0], a[1]) ? Vals::truev() : Vals::nil(); }
        if (name == "not") { require(1); return isNil(a[0]) ? Vals::truev() : Vals::nil(); }
        if (name == "+") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            if (allInts(a)) { long long s = 0; for (auto& x : a) s += x->ival; return Vals::makeInt(s); }
            double s = 0; for (auto& x : a) s += numD(x); return Vals::makeReal(s);
        }
        if (name == "-") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            if (allInts(a)) { long long s = a[0]->ival; for (size_t i=1;i<a.size();i++) s -= a[i]->ival; return Vals::makeInt(s); }
            double s = numD(a[0]); for (size_t i=1;i<a.size();i++) s -= numD(a[i]); return Vals::makeReal(s);
        }
        if (name == "*") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            if (allInts(a)) { long long s = 1; for (auto& x : a) s *= x->ival; return Vals::makeInt(s); }
            double s = 1; for (auto& x : a) s *= numD(x); return Vals::makeReal(s);
        }
        if (name == "/") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            if (allInts(a)) {
                long long s = a[0]->ival;
                for (size_t i=1;i<a.size();i++) { if (a[i]->ival == 0) throw EvalError("ERROR (division by zero) : /"); s /= a[i]->ival; }
                return Vals::makeInt(s);
            }
            double s = numD(a[0]);
            for (size_t i=1;i<a.size();i++) { double d = numD(a[i]); if (d == 0) throw EvalError("ERROR (division by zero) : /"); s /= d; }
            return Vals::makeReal(s);
        }
        if (name == "%" || name == "quotient" || name == "remainder" || name == "modulo") {
            require(2);
            for (auto& x : a) if (!x || x->type != VType::INT) typeError(name, x);
            if (a[1]->ival == 0) throw EvalError("ERROR (division by zero) : " + name);
            if (name == "remainder") return Vals::makeInt(a[0]->ival % a[1]->ival);
            if (name == "modulo") { long long r = a[0]->ival % a[1]->ival; if (r != 0 && ((r < 0) != (a[1]->ival < 0))) r += a[1]->ival; return Vals::makeInt(r); }
            return Vals::makeInt(a[0]->ival / a[1]->ival);
        }
        if (name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            for (size_t i = 0; i + 1 < a.size(); i++) {
                double x = numD(a[i]), y = numD(a[i+1]);
                bool ok = false;
                if (name == ">") ok = x > y;
                else if (name == ">=") ok = x >= y;
                else if (name == "<") ok = x < y;
                else if (name == "<=") ok = x <= y;
                else ok = x == y;
                if (!ok) return Vals::nil();
            }
            return Vals::truev();
        }
        if (name == "string-append") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : string-append");
            string s;
            for (auto& x : a) { if (!x || x->type != VType::STRING) typeError("string-append", x); s += x->str; }
            return Vals::makeString(s);
        }
        if (name == "string>?" || name == "string<?" || name == "string=?") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!x || x->type != VType::STRING) typeError(name, x);
            for (size_t i = 0; i + 1 < a.size(); i++) {
                bool ok;
                if (name == "string>?") ok = a[i]->str > a[i+1]->str;
                else if (name == "string<?") ok = a[i]->str < a[i+1]->str;
                else ok = a[i]->str == a[i+1]->str;
                if (!ok) return Vals::nil();
            }
            return Vals::truev();
        }
        if (name == "string-length") { require(1); if (a[0]->type != VType::STRING) typeError(name, a[0]); return Vals::makeInt((long long)a[0]->str.size()); }
        if (name == "string-ref") {
            require(2);
            if (a[0]->type != VType::STRING) typeError(name, a[0]);
            if (a[1]->type != VType::INT) typeError(name, a[1]);
            long long i = a[1]->ival;
            if (i < 0 || (size_t)i >= a[0]->str.size()) throw EvalError("ERROR (string-ref)");
            return Vals::makeString(string(1, a[0]->str[i]));
        }
        if (name == "substring") {
            if (a.size() < 2 || a.size() > 3) throw EvalError("ERROR (incorrect number of arguments) : substring");
            if (a[0]->type != VType::STRING) typeError(name, a[0]);
            if (a[1]->type != VType::INT) typeError(name, a[1]);
            long long start = a[1]->ival;
            long long end = a.size() == 3 ? (a[2]->type == VType::INT ? a[2]->ival : 0) : (long long)a[0]->str.size();
            if (start < 0 || end > (long long)a[0]->str.size() || start > end) throw EvalError("ERROR (substring)");
            return Vals::makeString(a[0]->str.substr(start, end - start));
        }
        if (name == "zero?") { require(1); if (!isNumber(a[0])) typeError(name, a[0]); return numD(a[0]) == 0 ? Vals::truev() : Vals::nil(); }
        if (name == "even?") { require(1); if (a[0]->type != VType::INT) typeError(name, a[0]); return (a[0]->ival % 2 == 0) ? Vals::truev() : Vals::nil(); }
        if (name == "odd?") { require(1); if (a[0]->type != VType::INT) typeError(name, a[0]); return (a[0]->ival % 2 != 0) ? Vals::truev() : Vals::nil(); }
        if (name == "abs") { require(1); if (a[0]->type == VType::INT) return Vals::makeInt(llabs(a[0]->ival)); if (a[0]->type == VType::REAL) return Vals::makeReal(fabs(a[0]->rval)); typeError(name, a[0]); }
        if (name == "length") { require(1); if (!isProperList(a[0])) typeError(name, a[0]); auto v = vectorFromList(a[0]); return Vals::makeInt((long long)v.size()); }
        if (name == "append") {
            if (a.empty()) return Vals::nil();
            Val res = a.back();
            for (int i = (int)a.size() - 2; i >= 0; i--) {
                auto elems = vectorFromList(a[i]);
                for (int j = (int)elems.size() - 1; j >= 0; j--) res = Vals::makePair(elems[j], res);
            }
            return res;
        }
        if (name == "reverse") { require(1); auto v = vectorFromList(a[0]); Val res = Vals::nil(); for (auto& x : v) res = Vals::makePair(x, res); return res; }
        if (name == "list-tail") { require(2); Val cur = a[0]; long long n = numI(a[1]); while (n-- > 0 && cur && cur->type == VType::PAIR) cur = cur->cdr; return cur; }
        if (name == "list-ref") { require(2); Val cur = a[0]; long long n = numI(a[1]); while (n-- > 0 && cur && cur->type == VType::PAIR) cur = cur->cdr; if (!cur || cur->type != VType::PAIR) throw EvalError("ERROR (list-ref)"); return cur->car; }
        if (name == "assq" || name == "assv" || name == "assoc") {
            require(2);
            Val cur = a[1];
            while (cur && cur->type == VType::PAIR) {
                if (cur->car && cur->car->type == VType::PAIR) {
                    bool match = (name == "assoc") ? equalVals(a[0], cur->car->car) : eqvVals(a[0], cur->car->car);
                    if (match) return cur->car;
                }
                cur = cur->cdr;
            }
            return Vals::nil();
        }
        if (name == "memq" || name == "memv" || name == "member") {
            require(2);
            Val cur = a[1];
            while (cur && cur->type == VType::PAIR) {
                bool match = (name == "member") ? equalVals(a[0], cur->car) : eqvVals(a[0], cur->car);
                if (match) return cur;
                cur = cur->cdr;
            }
            return Vals::nil();
        }
        if (name == "apply") {
            if (a.size() < 2) throw EvalError("ERROR (incorrect number of arguments) : apply");
            Val fn = a[0];
            vector<Val> callArgs;
            for (size_t i = 1; i + 1 < a.size(); i++) callArgs.push_back(a[i]);
            auto last = vectorFromList(a.back());
            callArgs.insert(callArgs.end(), last.begin(), last.end());
            return apply(fn, callArgs, env);
        }
        if (name == "map") {
            if (a.empty()) throw EvalError("ERROR (incorrect number of arguments) : map");
            Val fn = a[0];
            vector<vector<Val>> lists;
            size_t minLen = (size_t)-1;
            for (size_t i = 1; i < a.size(); i++) { auto v = vectorFromList(a[i]); minLen = min(minLen, v.size()); lists.push_back(v); }
            vector<Val> res;
            for (size_t i = 0; i < minLen; i++) {
                vector<Val> callArgs;
                for (auto& l : lists) callArgs.push_back(l[i]);
                res.push_back(apply(fn, callArgs, env));
            }
            return listFromVector(res);
        }
        if (name == "for-each") {
            if (a.empty()) throw EvalError("ERROR (incorrect number of arguments) : for-each");
            Val fn = a[0];
            vector<vector<Val>> lists;
            size_t minLen = (size_t)-1;
            for (size_t i = 1; i < a.size(); i++) { auto v = vectorFromList(a[i]); minLen = min(minLen, v.size()); lists.push_back(v); }
            for (size_t i = 0; i < minLen; i++) {
                vector<Val> callArgs;
                for (auto& l : lists) callArgs.push_back(l[i]);
                apply(fn, callArgs, env);
            }
            return Vals::nil();
        }
        if (name == "symbol->string") {
            require(1);
            if (!a[0] || a[0]->type != VType::SYMBOL) typeError(name, a[0]);
            return Vals::makeString(a[0]->str);
        }
        if (name == "number->string") {
            require(1);
            if (!isNumber(a[0])) typeError(name, a[0]);
            if (a[0]->type == VType::INT) return Vals::makeString(to_string(a[0]->ival));
            ostringstream oss; oss.setf(ios::fixed); oss << setprecision(3) << a[0]->rval;
            return Vals::makeString(oss.str());
        }
        if (name == "string->symbol") {
            require(1);
            if (!a[0] || a[0]->type != VType::STRING) typeError(name, a[0]);
            return Vals::makeSymbol(a[0]->str);
        }
        if (name == "display-string") {
            require(1);
            if (!a[0] || a[0]->type != VType::STRING) typeError(name, a[0]);
            cout << a[0]->str;
            return Vals::nil();
        }
        if (name == "newline") { require(0); cout << "\n"; return Vals::nil(); }
        if (name == "write") {
            require(1);
            cout << pretty(a[0]);
            return Vals::nil();
        }
        if (name == "read") {
            require(0);
            if (!sharedReader) throw EvalError("ERROR (no more input) : END-OF-FILE encountered");
            Val out;
            Reader::ParseFailure fail;
            int r = sharedReader->readExpr(out, fail);
            if (r == 2) throw EvalError("ERROR (no more input) : END-OF-FILE encountered");
            if (r == 1) throw EvalError(fail.message);
            return out;
        }
        if (name == "eval") {
            require(1);
            int saveDepth = evalDepth;
            evalDepth = 0;
            try {
                Val r = eval(a[0], global);
                evalDepth = saveDepth;
                if (r && r->type == VType::DEFINED) {
                    if (verboseMode) cout << pretty(r) << "\n";
                    return Vals::nil();
                }
                return r;
            } catch (...) {
                evalDepth = saveDepth;
                throw;
            }
        }
        if (name == "create-error-object") {
            require(1);
            return a[0];
        }
        if (name == "error-object?") {
            require(1);
            return (a[0] && a[0]->type == VType::STRING) ? Vals::truev() : Vals::nil();
        }
        if (name == "verbose?") {
            require(0);
            return verboseMode ? Vals::truev() : Vals::nil();
        }
        if (name == "verbose") {
            require(1);
            verboseMode = isTrue(a[0]);
            return Vals::truev();
        }
        if (name == "display") {
            require(1);
            if (a[0]->type == VType::STRING) cout << a[0]->str;
            else cout << pretty(a[0]);
            return Vals::nil();
        }
        if (name == "newline") { require(0); cout << "\n"; return Vals::nil(); }
        if (name == "number->string") { require(1); if (a[0]->type == VType::INT) return Vals::makeString(to_string(a[0]->ival)); ostringstream oss; oss << a[0]->rval; return Vals::makeString(oss.str()); }
        if (name == "symbol->string") { require(1); if (a[0]->type != VType::SYMBOL) typeError(name, a[0]); return Vals::makeString(a[0]->str); }
        if (name == "string->symbol") { require(1); if (a[0]->type != VType::STRING) typeError(name, a[0]); return Vals::makeSymbol(a[0]->str); }
        if (name == "max" || name == "min") {
            if (a.empty()) throw EvalError("ERROR (incorrect number of arguments) : " + name);
            for (auto& x : a) if (!isNumber(x)) typeError(name, x);
            bool asInt = allInts(a);
            double best = numD(a[0]);
            for (size_t i = 1; i < a.size(); i++) { double v = numD(a[i]); if (name == "max" ? v > best : v < best) best = v; }
            if (asInt) return Vals::makeInt((long long)best);
            return Vals::makeReal(best);
        }
        if (name == "expt") { require(2); if (allInts(a) && a[1]->ival >= 0) { long long r = 1; for (long long i=0;i<a[1]->ival;i++) r *= a[0]->ival; return Vals::makeInt(r); } return Vals::makeReal(pow(numD(a[0]), numD(a[1]))); }
        if (name == "sqrt") { require(1); return Vals::makeReal(sqrt(numD(a[0]))); }
        if (name == "floor") { require(1); if (a[0]->type == VType::INT) return a[0]; return Vals::makeReal(floor(a[0]->rval)); }
        if (name == "ceiling") { require(1); if (a[0]->type == VType::INT) return a[0]; return Vals::makeReal(ceil(a[0]->rval)); }
        if (name == "round") { require(1); if (a[0]->type == VType::INT) return a[0]; return Vals::makeReal(round(a[0]->rval)); }
        if (name == "truncate") { require(1); if (a[0]->type == VType::INT) return a[0]; return Vals::makeReal(trunc(a[0]->rval)); }
        if (name == "char?" || name == "vector?" || name == "eof-object?") { require(1); return Vals::nil(); }
        throw EvalError("ERROR (unknown primitive) : " + name);
    }
};

class SchemeInterpreter {
    bool evalMode;
public:
    explicit SchemeInterpreter(bool eval) : evalMode(eval) {}
    void run() {
        string all, line;
        bool firstLine = true;
        while (getline(cin, line)) {
            if (firstLine) { firstLine = false; continue; }
            all += line; all += "\n";
        }
        Reader reader(all, evalMode);
        Evaluator eval(evalMode);
        eval.setReader(&reader);
        Printer printer(evalMode);
        cout << "Welcome to OurScheme!\n\n";
        while (true) {
            cout << "> ";
            Val expr;
            Reader::ParseFailure fail;
            int r = reader.readExpr(expr, fail);
            if (r == 2) {
                cout << fail.message << "\n";
                cout << "Thanks for using OurScheme!\n";
                return;
            }
            if (r == 1) {
                cout << fail.message << "\n\n";
                continue;
            }
            if (evalMode) {
                if (expr && expr->type == VType::PAIR && expr->car && expr->car->type == VType::SYMBOL &&
                    expr->car->str == "exit" && eval.isNil(expr->cdr)) {
                    cout << "\nThanks for using OurScheme!\n";
                    return;
                }
                try {
                    Val result = eval.eval(expr, eval.global);
#if PROJECT >= 3
                    if (result && result->type == VType::NOVALUE)
                        throw EvalError("ERROR (no return value) : " + Evaluator::pretty(expr));
#endif
                    cout << printer.print(result) << "\n\n";
                } catch (ExitSignal&) {
                    cout << "\nThanks for using OurScheme!\n";
                    return;
                } catch (EvalError& e) {
                    cout << e.what() << "\n\n";
                }
            } else {
                if (expr && expr->type == VType::PAIR && expr->car && expr->car->type == VType::SYMBOL &&
                    expr->car->str == "exit" && expr->cdr && expr->cdr->type == VType::NIL) {
                    cout << "\nThanks for using OurScheme!\n";
                    return;
                }
                cout << printer.print(expr) << "\n\n";
            }
        }
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    bool evalMode = (PROJECT >= 2);
    SchemeInterpreter interp(evalMode);
    interp.run();
    return 0;
}









