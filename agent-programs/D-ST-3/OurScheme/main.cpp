#define PROJECT 2

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

class SchemeValue;
class SchemeProcedure;
using SVal = shared_ptr<SchemeValue>;

enum class SType {
    NIL, TRUE, INT, FLOAT, STRING, ERROR_OBJ, SYMBOL, CONS, PROC, VOID
};

class SchemeValue {
public:
    SType type;
    long long intVal = 0;
    long double floatVal = 0;
    string text;
    SVal car;
    SVal cdr;
    shared_ptr<SchemeProcedure> proc;

    explicit SchemeValue(SType t) : type(t) {}

    static SVal makeNil() { static SVal v = make_shared<SchemeValue>(SType::NIL); return v; }
    static SVal makeTrue() { static SVal v = make_shared<SchemeValue>(SType::TRUE); return v; }
    static SVal makeVoid() { static SVal v = make_shared<SchemeValue>(SType::VOID); return v; }
    static SVal makeInt(long long x) { auto v = make_shared<SchemeValue>(SType::INT); v->intVal = x; return v; }
    static SVal makeFloat(long double x) { auto v = make_shared<SchemeValue>(SType::FLOAT); v->floatVal = x; return v; }
    static SVal makeString(const string& s) { auto v = make_shared<SchemeValue>(SType::STRING); v->text = s; return v; }
    static SVal makeError(const string& s) { auto v = make_shared<SchemeValue>(SType::ERROR_OBJ); v->text = s; return v; }
    static SVal makeSymbol(const string& s) { auto v = make_shared<SchemeValue>(SType::SYMBOL); v->text = s; return v; }
    static SVal makeCons(const SVal& a, const SVal& b) {
        auto v = make_shared<SchemeValue>(SType::CONS); v->car = a; v->cdr = b; return v;
    }
    static SVal makeProc(const shared_ptr<SchemeProcedure>& p) {
        auto v = make_shared<SchemeValue>(SType::PROC); v->proc = p; return v;
    }

    bool isNil() const { return type == SType::NIL; }
    bool isCons() const { return type == SType::CONS; }
    bool isSymbol() const { return type == SType::SYMBOL; }
    bool isNumber() const { return type == SType::INT || type == SType::FLOAT; }
    bool isStringLike() const { return type == SType::STRING || type == SType::ERROR_OBJ; }
};

enum class ProcKind { BUILTIN, USER };

class SchemeProcedure {
public:
    ProcKind kind;
    string name;
    string builtinName;
    vector<string> params;
    vector<SVal> body;
    shared_ptr<class Environment> closure;

    SchemeProcedure(ProcKind k, const string& n) : kind(k), name(n), builtinName(n) {}
};

class Environment {
public:
    using VarMap = unordered_map<string, SVal>;
    shared_ptr<VarMap> vars;
    shared_ptr<Environment> parent;
    bool paramFrame = false;
    explicit Environment(shared_ptr<Environment> p = nullptr)
        : vars(make_shared<VarMap>()), parent(std::move(p)) {}

    SVal* findLocal(const string& name) {
        auto it = vars->find(name);
        if (it != vars->end()) return &it->second;
        return nullptr;
    }
    SVal lookupChain(const string& name) {
        auto it = vars->find(name);
        if (it != vars->end()) return it->second;
        if (parent) return parent->lookupChain(name);
        return nullptr;
    }
    void setChain(const string& name, const SVal& v) {
        auto it = vars->find(name);
        if (it != vars->end()) { it->second = v; return; }
        if (parent) {
            SVal* p = parent->findLocalChain(name);
            if (p) { *p = v; return; }
        }
        (*vars)[name] = v;
    }
    SVal* findLocalChain(const string& name) {
        auto it = vars->find(name);
        if (it != vars->end()) return &it->second;
        if (parent) return parent->findLocalChain(name);
        return nullptr;
    }
    bool hasInChain(const string& name) {
        return findLocalChain(name) != nullptr;
    }
    shared_ptr<Environment> captureLexical() {
        if (paramFrame) return parent ? parent->captureLexical() : nullptr;
        auto copy = make_shared<Environment>(nullptr);
        copy->vars = vars;
        copy->parent = parent ? parent->captureLexical() : nullptr;
        return copy;
    }
};

struct SyntaxException : public exception {
    string message;
    bool eof;
    SyntaxException(const string& m, bool isEof = false) : message(m), eof(isEof) {}
    const char* what() const noexcept override { return message.c_str(); }
};

struct EvalException : public exception {
    string message;
    explicit EvalException(const string& m) : message(m) {}
    const char* what() const noexcept override { return message.c_str(); }
};

struct ExitException {};

class InputPort {
public:
    string data;
    size_t pos = 0;
    int initialLine = 1;

    InputPort() {
        data.assign((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
        size_t nl = data.find('\n');
        string first = (nl == string::npos ? data : data.substr(0, nl));
        string t = first;
        while (!t.empty() && isspace((unsigned char)t.front())) t.erase(t.begin());
        while (!t.empty() && isspace((unsigned char)t.back())) t.pop_back();
        bool isNum = !t.empty();
        size_t k = 0;
        if (isNum && (t[0] == '+' || t[0] == '-')) k = 1;
        if (k >= t.size()) isNum = false;
        for (size_t i = k; i < t.size() && isNum; ++i)
            if (!isdigit((unsigned char)t[i])) isNum = false;
        if (isNum) {
            if (nl == string::npos) { pos = data.size(); }
            else { pos = nl + 1; initialLine = 2; }
        }
    }

    bool eof() const { return pos >= data.size(); }
    int peekChar() const { return eof() ? -1 : (unsigned char)data[pos]; }
    int getChar() {
        if (eof()) return -1;
        return (unsigned char)data[pos++];
    }
};

enum class TokType {
    LPAREN, RPAREN, INT, FLOAT, STRING, SYMBOL, NIL, T, DOT, QUOTE, END
};

struct Token {
    TokType type = TokType::END;
    string text;
    string raw;
    int line = 1;
    int col = 1;
};

class SchemeScanner {
public:
    InputPort& in;
    bool hasPeek = false;
    Token peeked;
    int curLine;
    int curCol = 1;

    explicit SchemeScanner(InputPort& input) : in(input), curLine(input.initialLine) {}

    int consumeChar() {
        int c = in.getChar();
        if (c < 0) return c;
        if (c == '\n') {
            if (curLine == 0) { curLine = 1; curCol = 1; }
            else { ++curLine; curCol = 1; }
        } else {
            ++curCol;
        }
        return c;
    }

    void resetForNewSExp() {
        hasPeek = false;
    }

    void markSuccess() {
        hasPeek = false;
        curLine = 0;
        curCol = 1;
    }

    void skipLineAfterError() {
        hasPeek = false;
        while (!in.eof()) {
            int c = consumeChar();
            if (c == '\n') break;
        }
        curLine = 1;
        curCol = 1;
    }

    void skipSeparatorsBeforeToken() {
        while (!in.eof()) {
            int c = in.peekChar();
            if (isspace(c)) { consumeChar(); continue; }
            if (c == ';') {
                while (!in.eof()) {
                    int cc = consumeChar();
                    if (cc == '\n') break;
                }
                continue;
            }
            break;
        }
    }

    Token makeToken(TokType t, const string& text, const string& raw, int line, int col) {
        Token tk; tk.type = t; tk.text = text; tk.raw = raw; tk.line = line; tk.col = col;
        return tk;
    }

    Token lexToken() {
        skipSeparatorsBeforeToken();
        if (in.eof()) {
            Token tk; tk.type = TokType::END;
            tk.line = (curLine == 0 ? 1 : curLine); tk.col = curCol;
            return tk;
        }
        if (curLine == 0) curLine = 1;
        int tokLine = curLine;
        int tokCol = curCol;
        int c = in.peekChar();
        if (c == '(') {
            consumeChar();
            return makeToken(TokType::LPAREN, "(", "(", tokLine, tokCol);
        }
        if (c == ')') {
            consumeChar();
            return makeToken(TokType::RPAREN, ")", ")", tokLine, tokCol);
        }
        if (c == '\'') {
            consumeChar();
            return makeToken(TokType::QUOTE, "'", "'", tokLine, tokCol);
        }
        if (c == '"') {
            string raw; raw.push_back('"');
            consumeChar();
            string val;
            while (true) {
                if (in.eof()) {
                    throw SyntaxException("ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                                          to_string(tokLine) + " Column " + to_string(curCol));
                }
                int cc = in.peekChar();
                if (cc == '\n') {
                    throw SyntaxException("ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                                          to_string(tokLine) + " Column " + to_string(curCol));
                }
                consumeChar();
                raw.push_back((char)cc);
                if (cc == '"') break;
                if (cc == '\\') {
                    if (in.eof()) {
                        val.push_back('\\');
                        continue;
                    }
                    int nx = in.peekChar();
                    if (nx == 'n' || nx == '"' || nx == 't' || nx == '\\') {
                        consumeChar();
                        raw.push_back((char)nx);
                        if (nx == 'n') val.push_back('\n');
                        else if (nx == '"') val.push_back('"');
                        else if (nx == 't') val.push_back('\t');
                        else val.push_back('\\');
                    } else {
                        val.push_back('\\');
                    }
                } else {
                    val.push_back((char)cc);
                }
            }
            return makeToken(TokType::STRING, val, raw, tokLine, tokCol);
        }
        string lex, raw;
        while (!in.eof()) {
            int cc = in.peekChar();
            if (isspace(cc) || cc == '(' || cc == ')' || cc == '\'' || cc == '"' || cc == ';') break;
            consumeChar();
            lex.push_back((char)cc);
            raw.push_back((char)cc);
        }
        if (lex == ".") return makeToken(TokType::DOT, lex, raw, tokLine, tokCol);
        if (lex == "nil" || lex == "#f") return makeToken(TokType::NIL, lex, raw, tokLine, tokCol);
        if (lex == "t" || lex == "#t") return makeToken(TokType::T, lex, raw, tokLine, tokCol);
        if (lex.find('.') != string::npos) {
            bool ok = false;
            if (lex.size() >= 2) {
                size_t i = 0;
                if (lex[0] == '+' || lex[0] == '-') i = 1;
                bool digitsBefore = false, digitsAfter = false, dot = false;
                bool good = true;
                for (; i < lex.size(); ++i) {
                    if (isdigit((unsigned char)lex[i])) { if (dot) digitsAfter = true; else digitsBefore = true; }
                    else if (lex[i] == '.' && !dot) dot = true;
                    else { good = false; break; }
                }
                if (good && dot && (digitsBefore || digitsAfter)) ok = true;
            }
            if (ok) return makeToken(TokType::FLOAT, lex, raw, tokLine, tokCol);
        }
        {
            size_t i = 0;
            if (!lex.empty() && (lex[0] == '+' || lex[0] == '-')) i = 1;
            bool ok = i < lex.size();
            for (size_t j = i; j < lex.size() && ok; ++j)
                if (!isdigit((unsigned char)lex[j])) ok = false;
            if (ok && lex.find('.') == string::npos)
                return makeToken(TokType::INT, lex, raw, tokLine, tokCol);
        }
        return makeToken(TokType::SYMBOL, lex, raw, tokLine, tokCol);
    }

    Token peekToken() {
        if (!hasPeek) { peeked = lexToken(); hasPeek = true; }
        return peeked;
    }
    Token nextToken() {
        if (hasPeek) { hasPeek = false; return peeked; }
        return lexToken();
    }
};

class PrettyPrinter {
public:
    string format(const SVal& v) const {
        string out;
        formatInto(v, 0, out);
        return out;
    }

    string atomString(const SVal& v) const {
        if (!v) return "nil";
        switch (v->type) {
            case SType::NIL: return "nil";
            case SType::TRUE: return "#t";
            case SType::INT: return to_string(v->intVal);
            case SType::FLOAT: {
                char buf[128];
                snprintf(buf, sizeof(buf), "%.3f", (double)v->floatVal);
                return string(buf);
            }
            case SType::STRING:
            case SType::ERROR_OBJ:
                return "\"" + v->text + "\"";
            case SType::SYMBOL: return v->text;
            case SType::PROC: return "#<procedure " + v->proc->name + ">";
            case SType::VOID: return "";
            default: return "";
        }
    }

    void formatInto(const SVal& v, int depth, string& out) const {
        if (!v) return;
        if (v->type != SType::CONS) {
            out += atomString(v);
            return;
        }
        out += "( ";
        vector<SVal> elems;
        SVal cur = v;
        SVal tail = SchemeValue::makeNil();
        while (cur && cur->type == SType::CONS) {
            elems.push_back(cur->car);
            cur = cur->cdr;
        }
        tail = cur ? cur : SchemeValue::makeNil();
        for (size_t i = 0; i < elems.size(); ++i) {
            if (i > 0) {
                out += "\n";
                out.append((depth + 1) * 2, ' ');
            }
            formatInto(elems[i], depth + 1, out);
        }
        if (!tail->isNil()) {
            out += "\n";
            out.append((depth + 1) * 2, ' ');
            out += ".\n";
            out.append((depth + 1) * 2, ' ');
            formatInto(tail, depth + 1, out);
        }
        out += "\n";
        out.append(depth * 2, ' ');
        out += ")";
    }
};

class SchemeParser {
public:
    SchemeScanner& sc;
    PrettyPrinter& pp;

    SchemeParser(SchemeScanner& scanner, PrettyPrinter& printer) : sc(scanner), pp(printer) {}

    static bool isAtomToken(TokType t) {
        return t == TokType::INT || t == TokType::FLOAT || t == TokType::STRING ||
               t == TokType::SYMBOL || t == TokType::NIL || t == TokType::T;
    }

    SVal makeProperList(const vector<SVal>& elems) {
        SVal res = SchemeValue::makeNil();
        for (int i = (int)elems.size() - 1; i >= 0; --i) res = SchemeValue::makeCons(elems[i], res);
        return res;
    }

    string unexpectedAtom(const Token& t) const {
        return "ERROR (unexpected token) : atom or '(' expected when token at Line " +
               to_string(t.line) + " Column " + to_string(t.col) + " is >>" + t.raw + "<<";
    }
    string unexpectedRight(const Token& t) const {
        return "ERROR (unexpected token) : ')' expected when token at Line " +
               to_string(t.line) + " Column " + to_string(t.col) + " is >>" + t.raw + "<<";
    }

    SVal atomValue(const Token& t) {
        if (t.type == TokType::INT) return SchemeValue::makeInt(stoll(t.text));
        if (t.type == TokType::FLOAT) return SchemeValue::makeFloat(strtold(t.text.c_str(), nullptr));
        if (t.type == TokType::STRING) return SchemeValue::makeString(t.text);
        if (t.type == TokType::NIL) return SchemeValue::makeNil();
        if (t.type == TokType::T) return SchemeValue::makeTrue();
        return SchemeValue::makeSymbol(t.text);
    }

    SVal parseSExp() {
        Token t = sc.nextToken();
        if (t.type == TokType::END)
            throw SyntaxException("ERROR (no more input) : END-OF-FILE encountered", true);
        if (isAtomToken(t.type)) return atomValue(t);
        if (t.type == TokType::QUOTE) {
            SVal inner = parseSExp();
            vector<SVal> e;
            e.push_back(SchemeValue::makeSymbol("quote"));
            e.push_back(inner);
            return makeProperList(e);
        }
        if (t.type == TokType::LPAREN) {
            vector<SVal> elems;
            while (true) {
                Token p = sc.peekToken();
                if (p.type == TokType::END)
                    throw SyntaxException("ERROR (no more input) : END-OF-FILE encountered", true);
                if (p.type == TokType::RPAREN) {
                    sc.nextToken();
                    return makeProperList(elems);
                }
                if (p.type == TokType::DOT) {
                    if (elems.empty()) {
                        Token d = sc.nextToken();
                        throw SyntaxException(unexpectedAtom(d));
                    }
                    sc.nextToken();
                    SVal tail = parseSExp();
                    Token q = sc.peekToken();
                    if (q.type == TokType::RPAREN) {
                        sc.nextToken();
                        SVal res = tail;
                        for (int i = (int)elems.size() - 1; i >= 0; --i)
                            res = SchemeValue::makeCons(elems[i], res);
                        return res;
                    }
                    if (q.type == TokType::END)
                        throw SyntaxException("ERROR (no more input) : END-OF-FILE encountered", true);
                    sc.nextToken();
                    throw SyntaxException(unexpectedRight(q));
                }
                if (p.type == TokType::RPAREN) continue;
                if (p.type == TokType::QUOTE) {
                    sc.nextToken();
                    SVal inner = parseSExp();
                    vector<SVal> e{SchemeValue::makeSymbol("quote"), inner};
                    elems.push_back(makeProperList(e));
                    continue;
                }
                if (!isAtomToken(p.type) && p.type != TokType::LPAREN) {
                    Token bad = sc.nextToken();
                    throw SyntaxException(unexpectedAtom(bad));
                }
                elems.push_back(parseSExp());
            }
        }
        // RPAREN or DOT in a position expecting an atom/list
        throw SyntaxException(unexpectedAtom(t));
    }
};

class Interpreter {
public:
    InputPort input;
    SchemeScanner scanner;
    SchemeParser parser;
    PrettyPrinter printer;
    unordered_map<string, SVal> globals;
    map<string, SVal> primitives;
    bool verbose = true;
    bool eofReached = false;
    bool exited = false;

    Interpreter() : scanner(input), parser(scanner, printer) {
        initPrimitives();
    }

    bool isReservedName(const string& s) const {
        static const set<string> names = {
            "quote", "and", "or", "begin", "if", "cond", "define", "lambda", "set!",
            "let", "clean-environment", "exit", "verbose", "verbose?", "eval", "read",
            "write", "display-string", "newline", "symbol->string", "number->string",
            "create-error-object", "error-object?", "cons", "list", "car", "cdr",
            "atom?", "pair?", "list?", "null?", "integer?", "real?", "number?",
            "string?", "boolean?", "symbol?", "+", "-", "*", "/", "not", ">", ">=",
            "<", "<=", "=", "string-append", "string>?", "string<?", "string=?",
            "eqv?", "equal?", "set-car!", "set-cdr!", "load", "make-directory"
        };
        return names.count(s) > 0;
    }

    bool isBindableSymbol(const SVal& v) const {
        return v && v->type == SType::SYMBOL && !isReservedName(v->text);
    }

    void addPrimitive(const string& name) {
        auto p = make_shared<SchemeProcedure>(ProcKind::BUILTIN, name);
        p->builtinName = name;
        primitives[name] = SchemeValue::makeProc(p);
    }

    void initPrimitives() {
        vector<string> names = {
            "quote", "and", "or", "begin", "if", "cond", "define", "lambda", "set!",
            "let", "clean-environment", "exit", "verbose", "verbose?", "eval", "read",
            "write", "display-string", "newline", "symbol->string", "number->string",
            "create-error-object", "error-object?", "cons", "list", "car", "cdr",
            "atom?", "pair?", "list?", "null?", "integer?", "real?", "number?",
            "string?", "boolean?", "symbol?", "+", "-", "*", "/", "not", ">", ">=",
            "<", "<=", "=", "string-append", "string>?", "string<?", "string=?",
            "eqv?", "equal?", "set-car!", "set-cdr!", "load", "make-directory"
        };
        for (auto& n : names) addPrimitive(n);
    }

    string fmt(const SVal& v) const { return printer.format(v); }

    bool isProperList(const SVal& v, vector<SVal>* out = nullptr) const {
        vector<SVal> tmp;
        SVal cur = v;
        while (cur && cur->type == SType::CONS) {
            tmp.push_back(cur->car);
            cur = cur->cdr;
        }
        if (!cur || !cur->isNil()) return false;
        if (out) *out = tmp;
        return true;
    }

    bool isListValue(const SVal& v) const {
        return isProperList(v, nullptr);
    }

    bool truthy(const SVal& v) const {
        return v && !v->isNil();
    }

    SVal lookupSymbol(const string& name, const shared_ptr<Environment>& env) {
        if (env) {
            auto it = env->vars->find(name);
            if (it != env->vars->end()) return it->second;
            if (env->parent) {
                SVal v = lookupSymbol(name, env->parent);
                if (v) return v;
            }
        }
        auto g = globals.find(name);
        if (g != globals.end()) return g->second;
        auto p = primitives.find(name);
        if (p != primitives.end()) return p->second;
        return nullptr;
    }

    SVal* findLocalBinding(const string& name, const shared_ptr<Environment>& env) {
        shared_ptr<Environment> cur = env;
        while (cur) {
            auto it = cur->vars->find(name);
            if (it != cur->vars->end()) return &it->second;
            cur = cur->parent;
        }
        return nullptr;
    }

    string prettyArgError(const string& op, const SVal& v) const {
        return "ERROR (" + op + " with incorrect argument type) : " + fmt(v);
    }

    bool isArityOk(const string& name, size_t n) const {
        if (name == "cons" || name == "eqv?" || name == "equal?" || name == "set!" || name == "define") return n == 2;
        if (name == "list") return true;
        if (name == "+" || name == "-" || name == "*" || name == "/" ||
            name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=" ||
            name == "string-append" || name == "string>?" || name == "string<?" || name == "string=?" ||
            name == "and" || name == "or") return n >= 2;
        if (name == "if") return n == 2 || n == 3;
        if (name == "cond") return n >= 1;
        if (name == "begin") return n >= 1;
        if (name == "let" || name == "lambda") return n >= 2;
        if (name == "quote" || name == "car" || name == "cdr" || name == "atom?" ||
            name == "pair?" || name == "list?" || name == "null?" || name == "integer?" ||
            name == "real?" || name == "number?" || name == "string?" || name == "boolean?" ||
            name == "symbol?" || name == "not" || name == "verbose" || name == "eval" ||
            name == "write" || name == "display-string" || name == "symbol->string" ||
            name == "number->string" || name == "create-error-object" || name == "error-object?") return n == 1;
        if (name == "clean-environment" || name == "exit" || name == "verbose?" ||
            name == "read" || name == "newline") return n == 0;
        if (name == "set-car!" || name == "set-cdr!" || name == "load" || name == "make-directory") return n == 2 || (name == "load" && n == 1) || (name == "make-directory" && n == 1);
        return true;
    }

    string arityErrorName(const string& name, bool directLambda = false) const {
        if (directLambda) return "lambda expression";
        return name;
    }

    void checkArity(const string& name, size_t n, bool directExpr) {
        if (!isArityOk(name, n)) {
            string nm = name;
            if (directExpr && name == "lambda") nm = "lambda expression";
            throw EvalException("ERROR (incorrect number of arguments) : " + nm);
        }
    }

    // Forward declaration via member definition ordering
    SVal eval(const SVal& expr, shared_ptr<Environment> env, bool topLevel);

    SVal evalRegularBuiltin(const string& name, const vector<SVal>& rawArgs,
                            const shared_ptr<Environment>& env, bool topLevel);

    bool isSpecialBuiltin(const string& name) const {
        static const set<string> s = {
            "quote", "and", "or", "begin", "if", "cond", "define", "lambda",
            "set!", "let", "clean-environment", "exit"
        };
        return s.count(name) > 0;
    }

    SVal evalSpecial(const string& name, const vector<SVal>& elems, const SVal& whole,
                     shared_ptr<Environment> env, bool topLevel);

    SVal evalListForm(const SVal& expr, shared_ptr<Environment> env, bool topLevel);
    SVal doRead();

    SVal applyUserProc(const shared_ptr<SchemeProcedure>& proc, const vector<SVal>& args) {
        auto callEnv = make_shared<Environment>(proc->closure);
        callEnv->paramFrame = true;
        for (size_t i = 0; i < proc->params.size(); ++i) (*callEnv->vars)[proc->params[i]] = args[i];
        SVal result = nullptr;
        for (size_t i = 0; i < proc->body.size(); ++i) {
            SVal r = eval(proc->body[i], callEnv, false);
            if (i + 1 == proc->body.size()) result = r;
        }
        return result;
    }

    SVal evalArg(const SVal& raw, const shared_ptr<Environment>& env) {
        SVal v = eval(raw, env, false);
        if (!v || v->type == SType::VOID) {
#if PROJECT == 2
            throw EvalException("ERROR (no return value) : " + fmt(raw));
#else
            throw EvalException("ERROR (unbound parameter) : " + fmt(raw));
#endif
        }
        return v;
    }

    void typeCheckNumber(const string& op, const SVal& v) {
        if (!v->isNumber()) throw EvalException(prettyArgError(op, v));
    }
    void typeCheckString(const string& op, const SVal& v) {
        if (!v->isStringLike()) throw EvalException(prettyArgError(op, v));
    }

    long double numAsFloat(const SVal& v) const {
        return v->type == SType::INT ? (long double)v->intVal : v->floatVal;
    }
    long long numAsInt(const SVal& v) const { return v->intVal; }

    bool numericEqual(const SVal& a, const SVal& b) const {
        if (a->type == SType::INT && b->type == SType::INT) return a->intVal == b->intVal;
        return numAsFloat(a) == numAsFloat(b);
    }

    bool eqvValues(const SVal& a, const SVal& b) const {
        if (!a || !b) return a == b;
        if (a->type != b->type) return false;
        switch (a->type) {
            case SType::NIL:
            case SType::TRUE: return true;
            case SType::INT: return a->intVal == b->intVal;
            case SType::FLOAT: return a->floatVal == b->floatVal;
            case SType::SYMBOL: return a->text == b->text;
            case SType::STRING:
            case SType::ERROR_OBJ:
            case SType::CONS:
            case SType::PROC:
                return a.get() == b.get();
            default: return a.get() == b.get();
        }
    }

    bool equalValues(const SVal& a, const SVal& b) const {
        if (!a || !b) return a == b;
        if (a->type != b->type) {
            if (a->isNumber() && b->isNumber()) return numericEqual(a, b);
            if (a->isStringLike() && b->isStringLike()) return a->text == b->text;
            return false;
        }
        switch (a->type) {
            case SType::NIL:
            case SType::TRUE: return true;
            case SType::INT: return a->intVal == b->intVal;
            case SType::FLOAT: return a->floatVal == b->floatVal;
            case SType::SYMBOL: return a->text == b->text;
            case SType::STRING:
            case SType::ERROR_OBJ: return a->text == b->text;
            case SType::CONS: return equalValues(a->car, b->car) && equalValues(a->cdr, b->cdr);
            case SType::PROC: return a.get() == b.get();
            default: return a.get() == b.get();
        }
    }

    static long long intDivide(long long a, long long b) { return a / b; }
};

SVal Interpreter::eval(const SVal& expr, shared_ptr<Environment> env, bool topLevel) {
    if (!expr || expr->type == SType::VOID) return expr;
    if (expr->type != SType::CONS) {
        if (expr->type == SType::SYMBOL) {
            SVal v = lookupSymbol(expr->text, env);
            if (!v) throw EvalException("ERROR (unbound symbol) : " + expr->text);
            return v;
        }
        return expr;
    }
    return evalListForm(expr, env, topLevel);
}

SVal Interpreter::evalListForm(const SVal& expr, shared_ptr<Environment> env, bool topLevel) {
    vector<SVal> elems;
    if (!isProperList(expr, &elems))
        throw EvalException("ERROR (non-list) : " + fmt(expr));
    // expr is a non-empty cons list
    SVal first = elems[0];
    vector<SVal> args(elems.begin() + 1, elems.end());
    if (first->type == SType::SYMBOL) {
        SVal binding = lookupSymbol(first->text, env);
        if (!binding) throw EvalException("ERROR (unbound symbol) : " + first->text);
        if (binding->type != SType::PROC) {
            throw EvalException("ERROR (attempt to apply non-function) : " + fmt(binding));
        }
        auto proc = binding->proc;
        if (proc->kind == ProcKind::BUILTIN && isSpecialBuiltin(proc->builtinName)) {
            return evalSpecial(proc->builtinName, elems, expr, env, topLevel);
        }
        if (proc->kind == ProcKind::BUILTIN) {
            checkArity(proc->builtinName, args.size(), false);
            return evalRegularBuiltin(proc->builtinName, args, env, topLevel);
        }
        // user procedure
        if (args.size() != proc->params.size()) {
            throw EvalException("ERROR (incorrect number of arguments) : " + proc->name);
        }
        vector<SVal> evaled;
        evaled.reserve(args.size());
        for (auto& a : args) evaled.push_back(evalArg(a, env));
        return applyUserProc(proc, evaled);
    }
    if (first->type == SType::CONS) {
        SVal fv = eval(first, env, false);
        if (!fv || fv->type == SType::VOID)
            throw EvalException("ERROR (no return value) : " + fmt(first));
        if (fv->type != SType::PROC)
            throw EvalException("ERROR (attempt to apply non-function) : " + fmt(fv));
        auto proc = fv->proc;
        bool directLambda = false;
        if (proc->kind == ProcKind::BUILTIN && isSpecialBuiltin(proc->builtinName)) {
            if (proc->builtinName == "define" && !topLevel)
                throw EvalException("ERROR (level of DEFINE)");
            if (proc->builtinName == "clean-environment" && !topLevel)
                throw EvalException("ERROR (level of CLEAN-ENVIRONMENT)");
            if (proc->builtinName == "exit" && !topLevel)
                throw EvalException("ERROR (level of EXIT)");
            // Applying a form obtained indirectly: use evaluated args as raw arguments.
            vector<SVal> indirect;
            indirect.push_back(first);
            indirect.insert(indirect.end(), args.begin(), args.end());
            return evalSpecial(proc->builtinName, indirect, expr, env, topLevel);
        }
        if (proc->kind == ProcKind::BUILTIN) {
            if (!isArityOk(proc->builtinName, args.size()))
                throw EvalException("ERROR (incorrect number of arguments) : " +
                                    (directLambda ? string("lambda expression") : proc->builtinName));
            return evalRegularBuiltin(proc->builtinName, args, env, topLevel);
        }
        if (args.size() != proc->params.size()) {
            throw EvalException("ERROR (incorrect number of arguments) : " +
                                (directLambda ? string("lambda expression") : proc->name));
        }
        vector<SVal> evaled;
        for (auto& a : args) evaled.push_back(evalArg(a, env));
        return applyUserProc(proc, evaled);
    }
    // first is an atom which is not a symbol
    throw EvalException("ERROR (attempt to apply non-function) : " + fmt(first));
}

SVal Interpreter::evalRegularBuiltin(const string& name, const vector<SVal>& rawArgs,
                                     const shared_ptr<Environment>& env, bool topLevel) {
    auto needNoValueAsParam = [&](const SVal& v, const SVal& raw) {
        if (!v || v->type == SType::VOID) {
#if PROJECT == 2
            throw EvalException("ERROR (no return value) : " + fmt(raw));
#else
            throw EvalException("ERROR (unbound parameter) : " + fmt(raw));
#endif
        }
    };

    if (name == "cons") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        SVal b = eval(rawArgs[1], env, false); needNoValueAsParam(b, rawArgs[1]);
        return SchemeValue::makeCons(a, b);
    }
    if (name == "list") {
        vector<SVal> vals;
        for (auto& r : rawArgs) { SVal v = eval(r, env, false); needNoValueAsParam(v, r); vals.push_back(v); }
        SVal res = SchemeValue::makeNil();
        for (int i = (int)vals.size() - 1; i >= 0; --i) res = SchemeValue::makeCons(vals[i], res);
        return res;
    }
    if (name == "car" || name == "cdr") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (a->type != SType::CONS) throw EvalException(prettyArgError(name, a));
        return name == "car" ? a->car : a->cdr;
    }
    if (name == "set-car!" || name == "set-cdr!") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (a->type != SType::CONS) throw EvalException(prettyArgError(name, a));
        SVal b = eval(rawArgs[1], env, false); needNoValueAsParam(b, rawArgs[1]);
        if (name == "set-car!") a->car = b; else a->cdr = b;
        return nullptr; // no return value
    }
    if (name == "atom?" || name == "pair?" || name == "list?" || name == "null?" ||
        name == "integer?" || name == "real?" || name == "number?" || name == "string?" ||
        name == "boolean?" || name == "symbol?" || name == "error-object?" || name == "not") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        bool r = false;
        if (name == "atom?") r = a->type != SType::CONS;
        else if (name == "pair?") r = a->type == SType::CONS;
        else if (name == "list?") r = isListValue(a);
        else if (name == "null?") r = a->isNil();
        else if (name == "integer?") r = a->type == SType::INT;
        else if (name == "real?" || name == "number?") r = a->isNumber();
        else if (name == "string?") r = a->isStringLike();
        else if (name == "boolean?") r = a->type == SType::TRUE || a->type == SType::NIL;
        else if (name == "symbol?") r = a->type == SType::SYMBOL;
        else if (name == "error-object?") r = a->type == SType::ERROR_OBJ;
        else if (name == "not") r = a->isNil();
        return r ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "+" || name == "-" || name == "*" || name == "/") {
        vector<SVal> vals;
        for (auto& r : rawArgs) {
            SVal v = eval(r, env, false); needNoValueAsParam(v, r);
            if (!v->isNumber()) throw EvalException(prettyArgError(name, v));
            vals.push_back(v);
        }
        bool anyFloat = false;
        for (auto& v : vals) if (v->type == SType::FLOAT) anyFloat = true;
        if (name == "/") {
            for (size_t i = 1; i < vals.size(); ++i) {
                long double d = numAsFloat(vals[i]);
                if (d == 0) throw EvalException("ERROR (division by zero) : /");
            }
        }
        if (anyFloat) {
            long double r = numAsFloat(vals[0]);
            for (size_t i = 1; i < vals.size(); ++i) {
                long double x = numAsFloat(vals[i]);
                if (name == "+") r += x;
                else if (name == "-") r -= x;
                else if (name == "*") r *= x;
                else r /= x;
            }
            return SchemeValue::makeFloat(r);
        } else {
            long long r = vals[0]->intVal;
            for (size_t i = 1; i < vals.size(); ++i) {
                long long x = vals[i]->intVal;
                if (name == "+") r += x;
                else if (name == "-") r -= x;
                else if (name == "*") r *= x;
                else r /= x;
            }
            return SchemeValue::makeInt(r);
        }
    }
    if (name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") {
        vector<SVal> vals;
        for (auto& r : rawArgs) {
            SVal v = eval(r, env, false); needNoValueAsParam(v, r);
            if (!v->isNumber()) throw EvalException(prettyArgError(name, v));
            vals.push_back(v);
        }
        bool ok = true;
        for (size_t i = 1; i < vals.size() && ok; ++i) {
            long double a = numAsFloat(vals[i - 1]), b = numAsFloat(vals[i]);
            if (name == ">") ok = a > b;
            else if (name == ">=") ok = a >= b;
            else if (name == "<") ok = a < b;
            else if (name == "<=") ok = a <= b;
            else ok = (a == b);
        }
        return ok ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "string-append") {
        string res;
        for (auto& r : rawArgs) {
            SVal v = eval(r, env, false); needNoValueAsParam(v, r);
            if (!v->isStringLike()) throw EvalException(prettyArgError(name, v));
            res += v->text;
        }
        return SchemeValue::makeString(res);
    }
    if (name == "string>?" || name == "string<?" || name == "string=?") {
        vector<string> vals;
        for (auto& r : rawArgs) {
            SVal v = eval(r, env, false); needNoValueAsParam(v, r);
            if (!v->isStringLike()) throw EvalException(prettyArgError(name, v));
            vals.push_back(v->text);
        }
        bool ok = true;
        for (size_t i = 1; i < vals.size() && ok; ++i) {
            if (name == "string>?") ok = vals[i - 1] > vals[i];
            else if (name == "string<?") ok = vals[i - 1] < vals[i];
            else ok = vals[i - 1] == vals[i];
        }
        return ok ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "eqv?" || name == "equal?") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        SVal b = eval(rawArgs[1], env, false); needNoValueAsParam(b, rawArgs[1]);
        bool r = (name == "eqv?") ? eqvValues(a, b) : equalValues(a, b);
        return r ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "verbose") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        verbose = truthy(a);
        return verbose ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "verbose?") {
        return verbose ? SchemeValue::makeTrue() : SchemeValue::makeNil();
    }
    if (name == "eval") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        return eval(a, env, true);
    }
    if (name == "read") {
        return doRead();
    }
    if (name == "write") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        cout << fmt(a);
        return a;
    }
    if (name == "display-string") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (!a->isStringLike()) throw EvalException(prettyArgError(name, a));
        cout << a->text;
        return a;
    }
    if (name == "newline") {
        cout << "\n";
        return SchemeValue::makeNil();
    }
    if (name == "symbol->string") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (a->type != SType::SYMBOL) throw EvalException(prettyArgError(name, a));
        return SchemeValue::makeString(a->text);
    }
    if (name == "number->string") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (!a->isNumber()) throw EvalException(prettyArgError(name, a));
        return SchemeValue::makeString(printer.atomString(a));
    }
    if (name == "create-error-object") {
        SVal a = eval(rawArgs[0], env, false); needNoValueAsParam(a, rawArgs[0]);
        if (!a->isStringLike()) throw EvalException(prettyArgError(name, a));
        return SchemeValue::makeError(a->text);
    }
    if (name == "load" || name == "make-directory") {
        for (auto& r : rawArgs) { SVal v = eval(r, env, false); needNoValueAsParam(v, r); }
        return nullptr;
    }
    throw EvalException("ERROR : " + name);
}

SVal Interpreter::doRead() {
    scanner.resetForNewSExp();
    try {
        SVal v = parser.parseSExp();
        scanner.markSuccess();
        return v;
    } catch (const SyntaxException& e) {
        if (e.eof) {
            return SchemeValue::makeError("ERROR : END-OF-FILE encountered when there should be more input");
        }
        scanner.skipLineAfterError();
        return SchemeValue::makeError(e.message);
    }
}

SVal Interpreter::evalSpecial(const string& name, const vector<SVal>& elems, const SVal& whole,
                              shared_ptr<Environment> env, bool topLevel) {
    vector<SVal> args(elems.begin() + 1, elems.end());

    if (name == "define" || name == "clean-environment" || name == "exit") {
        if (!topLevel) {
            if (name == "define") throw EvalException("ERROR (level of DEFINE)");
            if (name == "clean-environment") throw EvalException("ERROR (level of CLEAN-ENVIRONMENT)");
            throw EvalException("ERROR (level of EXIT)");
        }
    }

    if (name == "quote") {
        if (args.size() != 1) throw EvalException("ERROR (incorrect number of arguments) : quote");
        return args[0];
    }
    if (name == "if") {
        if (!(args.size() == 2 || args.size() == 3))
            throw EvalException("ERROR (incorrect number of arguments) : if");
        SVal test = eval(args[0], env, false);
        if (!test || test->type == SType::VOID)
            throw EvalException("ERROR (unbound test-condition) : " + fmt(args[0]));
        if (truthy(test)) return eval(args[1], env, false);
        if (args.size() == 3) return eval(args[2], env, false);
        return nullptr;
    }
    if (name == "cond") {
        if (args.empty()) throw EvalException("ERROR (COND format) : " + fmt(whole));
        vector<vector<SVal>> clauses;
        for (auto& clause : args) {
            vector<SVal> ce;
            if (!isProperList(clause, &ce) || ce.size() < 2)
                throw EvalException("ERROR (COND format) : " + fmt(whole));
            clauses.push_back(ce);
        }
        for (size_t ci = 0; ci < clauses.size(); ++ci) {
            auto& ce = clauses[ci];
            bool isLast = (ci + 1 == clauses.size());
            bool isElse = isLast && ce[0] && ce[0]->type == SType::SYMBOL && ce[0]->text == "else";
            bool take = false;
            if (isElse) take = true;
            else {
                SVal test = eval(ce[0], env, false);
                if (!test || test->type == SType::VOID)
                    throw EvalException("ERROR (unbound test-condition) : " + fmt(ce[0]));
                take = truthy(test);
            }
            if (take) {
                SVal res = nullptr;
                for (size_t i = 1; i < ce.size(); ++i) {
                    SVal r = eval(ce[i], env, false);
                    if (i + 1 == ce.size()) res = r;
                }
                return res;
            }
        }
        return nullptr;
    }
    if (name == "and") {
        if (args.size() < 2) throw EvalException("ERROR (incorrect number of arguments) : and");
        SVal last = SchemeValue::makeTrue();
        for (auto& a : args) {
            SVal v = eval(a, env, false);
            if (!v || v->type == SType::VOID)
                throw EvalException("ERROR (unbound condition) : " + fmt(a));
            if (v->isNil()) return SchemeValue::makeNil();
            last = v;
        }
        return last;
    }
    if (name == "or") {
        if (args.size() < 2) throw EvalException("ERROR (incorrect number of arguments) : or");
        SVal last = SchemeValue::makeNil();
        for (auto& a : args) {
            SVal v = eval(a, env, false);
            if (!v || v->type == SType::VOID)
                throw EvalException("ERROR (unbound condition) : " + fmt(a));
            if (!v->isNil()) return v;
            last = v;
        }
        return last;
    }
    if (name == "begin") {
        if (args.empty()) throw EvalException("ERROR (incorrect number of arguments) : begin");
        SVal res = nullptr;
        for (size_t i = 0; i < args.size(); ++i) {
            SVal r = eval(args[i], env, false);
            if (i + 1 == args.size()) res = r;
        }
        return res;
    }
    if (name == "lambda") {
        if (args.size() < 2)
            throw EvalException("ERROR (LAMBDA format) : " + fmt(whole));
        vector<SVal> paramsV;
        if (!isProperList(args[0], &paramsV))
            throw EvalException("ERROR (LAMBDA format) : " + fmt(whole));
        vector<string> params;
        for (auto& p : paramsV) {
            if (!isBindableSymbol(p))
                throw EvalException("ERROR (LAMBDA format) : " + fmt(whole));
            params.push_back(p->text);
        }
        auto proc = make_shared<SchemeProcedure>(ProcKind::USER, "lambda");
        proc->params = params;
        for (size_t i = 1; i < args.size(); ++i) proc->body.push_back(args[i]);
        proc->closure = env ? env->captureLexical() : nullptr;
        return SchemeValue::makeProc(proc);
    }
    if (name == "let") {
        if (args.size() < 2)
            throw EvalException("ERROR (LET format) : " + fmt(whole));
        vector<SVal> bindings;
        if (!isProperList(args[0], &bindings))
            throw EvalException("ERROR (LET format) : " + fmt(whole));
        vector<pair<string, SVal>> bps;
        for (auto& b : bindings) {
            vector<SVal> pairV;
            if (!isProperList(b, &pairV) || pairV.size() != 2 || !isBindableSymbol(pairV[0]))
                throw EvalException("ERROR (LET format) : " + fmt(whole));
            bps.push_back({pairV[0]->text, pairV[1]});
        }
        auto newEnv = make_shared<Environment>(env);
        vector<SVal> bindingVals;
        bindingVals.reserve(bps.size());
        for (auto& bp : bps) {
            SVal v = eval(bp.second, newEnv, false);
            if (!v || v->type == SType::VOID)
                throw EvalException("ERROR (no return value) : " + fmt(bp.second));
            bindingVals.push_back(v);
        }
        for (size_t i = 0; i < bps.size(); ++i) (*newEnv->vars)[bps[i].first] = bindingVals[i];
        SVal res = nullptr;
        for (size_t i = 1; i < args.size(); ++i) {
            SVal r = eval(args[i], newEnv, false);
            if (i + 1 == args.size()) res = r;
        }
        return res;
    }
    if (name == "define") {
        if (args.size() == 2 && args[0] && args[0]->type == SType::SYMBOL) {
            if (!isBindableSymbol(args[0]))
                throw EvalException("ERROR (DEFINE format) : " + fmt(whole));
            SVal v = eval(args[1], env, false);
            if (!v || v->type == SType::VOID)
                throw EvalException("ERROR (no return value) : " + fmt(args[1]));
            globals[args[0]->text] = v;
            if (verbose) cout << args[0]->text << " defined\n";
            return SchemeValue::makeVoid();
        }
        if (args.size() >= 2 && args[0] && args[0]->type == SType::CONS) {
            vector<SVal> sig;
            if (!isProperList(args[0], &sig) || sig.empty() || !isBindableSymbol(sig[0]))
                throw EvalException("ERROR (DEFINE format) : " + fmt(whole));
            vector<string> params;
            for (size_t i = 1; i < sig.size(); ++i) {
                if (!isBindableSymbol(sig[i]))
                    throw EvalException("ERROR (DEFINE format) : " + fmt(whole));
                params.push_back(sig[i]->text);
            }
            if (args.size() < 2)
                throw EvalException("ERROR (DEFINE format) : " + fmt(whole));
            auto proc = make_shared<SchemeProcedure>(ProcKind::USER, sig[0]->text);
            proc->params = params;
            for (size_t i = 1; i < args.size(); ++i) proc->body.push_back(args[i]);
            proc->closure = nullptr;
            globals[sig[0]->text] = SchemeValue::makeProc(proc);
            if (verbose) cout << sig[0]->text << " defined\n";
            return SchemeValue::makeVoid();
        }
        throw EvalException("ERROR (DEFINE format) : " + fmt(whole));
    }
    if (name == "set!") {
        if (args.size() != 2 || !isBindableSymbol(args[0]))
            throw EvalException("ERROR (SET! format) : " + fmt(whole));
        SVal v = eval(args[1], env, false);
        if (!v || v->type == SType::VOID)
            throw EvalException("ERROR (no return value) : " + fmt(args[1]));
        SVal* local = findLocalBinding(args[0]->text, env);
        if (local) *local = v;
        else globals[args[0]->text] = v;
        return v;
    }
    if (name == "clean-environment") {
        if (!args.empty()) throw EvalException("ERROR (incorrect number of arguments) : clean-environment");
        globals.clear();
        if (verbose) cout << "environment cleaned\n";
        return SchemeValue::makeVoid();
    }
    if (name == "exit") {
        if (!args.empty()) throw EvalException("ERROR (incorrect number of arguments) : exit");
        throw ExitException();
    }
    throw EvalException("ERROR : " + name);
}

class SchemeApp {
public:
    Interpreter interp;

    bool isExactExit(const SVal& v) const {
        if (!v || v->type != SType::CONS) return false;
        if (!v->car || v->car->type != SType::SYMBOL || v->car->text != "exit") return false;
        return v->cdr && v->cdr->isNil();
    }

    void runProject1() {
        cout << "Welcome to OurScheme!\n\n> ";
        bool eof = false;
        while (true) {
            interp.scanner.resetForNewSExp();
            try {
                SVal v = interp.parser.parseSExp();
                interp.scanner.markSuccess();
                if (isExactExit(v)) break;
                cout << interp.printer.format(v) << "\n";
                cout << "\n> ";
            } catch (const SyntaxException& e) {
                if (e.eof) {
                    cout << e.message << "\n";
                    eof = true;
                    break;
                }
                interp.scanner.skipLineAfterError();
                cout << e.message << "\n";
                cout << "\n> ";
            }
        }
        if (eof) cout << "Thanks for using OurScheme!\n";
        else cout << "\nThanks for using OurScheme!\n";
    }

    void runProject234() {
        cout << "Welcome to OurScheme!\n\n> ";
        bool eof = false;
        while (true) {
            interp.scanner.resetForNewSExp();
            SVal expr = nullptr;
            try {
                expr = interp.parser.parseSExp();
                interp.scanner.markSuccess();
            } catch (const SyntaxException& e) {
                if (e.eof) {
                    cout << e.message << "\n";
                    eof = true;
                    break;
                }
                interp.scanner.skipLineAfterError();
                cout << e.message << "\n";
                cout << "\n> ";
                continue;
            }
            if (isExactExit(expr)) break;
            try {
                SVal res = interp.eval(expr, nullptr, true);
                if (!res) {
                    cout << "ERROR (no return value) : " << interp.printer.format(expr) << "\n";
                } else if (res->type == SType::VOID) {
                    // define / clean-environment print their own message
                } else {
                    cout << interp.printer.format(res) << "\n";
                }
            } catch (const ExitException&) {
                break;
            } catch (const EvalException& e) {
                cout << e.message << "\n";
            }
            cout << "\n> ";
        }
        if (eof) cout << "Thanks for using OurScheme!\n";
        else cout << "\nThanks for using OurScheme!\n";
    }

    void run() {
#if PROJECT == 1
        runProject1();
#else
        runProject234();
#endif
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    SchemeApp app;
    app.run();
    return 0;
}
