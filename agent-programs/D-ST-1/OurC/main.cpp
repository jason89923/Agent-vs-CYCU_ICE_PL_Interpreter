// OurC Interpreter
// PROJECT : 1 = Project 1, 2 = Project 2, 3 = Project 3/4
#define PROJECT 2

#include <bits/stdc++.h>
using namespace std;

#if PROJECT == 1

/* ======================= OurC Project 1 ======================= */

enum class P1TokType { ID, NUM, STR, CHAR, OP, LEXERR, EOF_TOK };

class P1Token {
public:
    P1TokType type;
    string text;
    bool isFloat = false;
    long long ival = 0;
    double dval = 0.0;
    int line = 1;
    P1Token(P1TokType t, string s, int l) : type(t), text(std::move(s)), line(l) {}
};

class P1Error : public exception {
public:
    enum Kind { LEX, SYNTAX, UNDEF, RUNTIME } kind;
    string msg;
    int line;
    P1Error(Kind k, string m, int l) : kind(k), msg(std::move(m)), line(l) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

class P1Lexer {
    string src;
    size_t pos = 0;
    int line = 1;
    bool isLetter(char c) const { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    bool isDigit(char c) const { return c >= '0' && c <= '9'; }
public:
    P1Lexer(string s) : src(std::move(s)) {}
    vector<P1Token> tokenize() {
        vector<P1Token> out;
        while (pos < src.size()) {
            char c = src[pos];
            if (c == '\n') { line++; pos++; continue; }
            if (c == '\r' || c == ' ' || c == '\t') { pos++; continue; }
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                while (pos < src.size() && src[pos] != '\n') pos++;
                continue;
            }
            int tokLine = line;
            if (isLetter(c)) {
                string s;
                while (pos < src.size() && (isLetter(src[pos]) || isDigit(src[pos]) || src[pos] == '_')) s += src[pos++];
                out.emplace_back(P1TokType::ID, s, tokLine);
                continue;
            }
            if (isDigit(c) || (c == '.' && pos + 1 < src.size() && isDigit(src[pos + 1]))) {
                string s;
                bool fl = false;
                while (pos < src.size() && isDigit(src[pos])) s += src[pos++];
                if (pos < src.size() && src[pos] == '.') {
                    fl = true; s += src[pos++];
                    while (pos < src.size() && isDigit(src[pos])) s += src[pos++];
                }
                P1Token t(P1TokType::NUM, s, tokLine);
                t.isFloat = fl;
                if (fl) t.dval = stod(s);
                else t.ival = stoll(s);
                out.push_back(t);
                continue;
            }
            if (c == '"') {
                pos++;
                string s;
                bool closed = false;
                while (pos < src.size() && src[pos] != '\n') {
                    if (src[pos] == '"') { pos++; closed = true; break; }
                    if (src[pos] == '\\' && pos + 1 < src.size()) {
                        char e = src[pos + 1];
                        pos += 2;
                        if (e == 'n') s += '\n';
                        else if (e == 't') s += '\t';
                        else if (e == '"') s += '"';
                        else if (e == '\\') s += '\\';
                        else { s += '\\'; s += e; }
                    } else s += src[pos++];
                }
                if (closed) out.emplace_back(P1TokType::STR, s, tokLine);
                else {
                    P1Token t(P1TokType::LEXERR, string(1, '"'), tokLine);
                    out.push_back(t);
                    while (pos < src.size() && src[pos] != '\n') pos++;
                }
                continue;
            }
            if (c == '\'') {
                pos++;
                string s;
                if (pos < src.size() && src[pos] == '\\' && pos + 1 < src.size()) {
                    char e = src[pos + 1];
                    pos += 2;
                    if (e == 'n') s += '\n';
                    else if (e == 't') s += '\t';
                    else if (e == '\'') s += '\'';
                    else if (e == '\\') s += '\\';
                    else s += e;
                } else if (pos < src.size()) s += src[pos++];
                if (pos < src.size() && src[pos] == '\'') { pos++; out.emplace_back(P1TokType::CHAR, s, tokLine); }
                else {
                    P1Token t(P1TokType::LEXERR, string(1, '\''), tokLine);
                    out.push_back(t);
                    while (pos < src.size() && src[pos] != '\n') pos++;
                }
                continue;
            }
            // operators
            string two;
            if (pos + 1 < src.size()) two = src.substr(pos, 2);
            if (two == ":=" || two == "<>" || two == ">=" || two == "<=") {
                pos += 2;
                out.emplace_back(P1TokType::OP, two, tokLine);
                continue;
            }
            if (string("=<>+-*/() ;").find(c) != string::npos) {
                if (c != ' ') {
                    pos++;
                    out.emplace_back(P1TokType::OP, string(1, c), tokLine);
                    continue;
                }
            }
            if (c == ';') { pos++; out.emplace_back(P1TokType::OP, ";", tokLine); continue; }
            // unrecognized: skip rest of line
            P1Token t(P1TokType::LEXERR, string(1, c), tokLine);
            out.push_back(t);
            while (pos < src.size() && src[pos] != '\n') pos++;
        }
        out.emplace_back(P1TokType::EOF_TOK, "", line);
        return out;
    }
};

class P1Value {
public:
    enum Kind { INT, FLOAT, BOOL } kind = INT;
    long long i = 0;
    double d = 0.0;
    bool b = false;
    static P1Value mkInt(long long v) { P1Value x; x.kind = INT; x.i = v; return x; }
    static P1Value mkFloat(double v) { P1Value x; x.kind = FLOAT; x.d = v; return x; }
    static P1Value mkBool(bool v) { P1Value x; x.kind = BOOL; x.b = v; return x; }
    bool isNum() const { return kind == INT || kind == FLOAT; }
    double num() const { return kind == INT ? (double)i : d; }
    bool truth() const {
        if (kind == BOOL) return b;
        if (kind == INT) return i != 0;
        return d != 0.0;
    }
    string show() const {
        if (kind == INT) return to_string(i);
        if (kind == BOOL) return b ? "true" : "false";
        char buf[128];
        snprintf(buf, sizeof(buf), "%.3f", d);
        return string(buf);
    }
};

class P1Env {
    unordered_map<string, P1Value> vars;
public:
    void set(const string& n, const P1Value& v) { vars[n] = v; }
    bool has(const string& n) const { return vars.count(n) != 0; }
    P1Value get(const string& n, int line) const {
        auto it = vars.find(n);
        if (it == vars.end()) throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + n + "'", line);
        return it->second;
    }
};

class P1Expr {
public:
    virtual ~P1Expr() {}
    virtual P1Value eval(P1Env& env) = 0;
    virtual void collectIds(vector<pair<string,int>>& ids) {}
};

class P1LitExpr : public P1Expr {
    P1Value v;
public:
    explicit P1LitExpr(P1Value x) : v(x) {}
    P1Value eval(P1Env&) override { return v; }
};

class P1IdExpr : public P1Expr {
    string name; int line;
public:
    P1IdExpr(string n, int l) : name(std::move(n)), line(l) {}
    P1Value eval(P1Env& env) override { return env.get(name, line); }
    void collectIds(vector<pair<string,int>>& ids) override { ids.push_back({name, line}); }
};

class P1UnaryExpr : public P1Expr {
    string op; shared_ptr<P1Expr> e;
public:
    P1UnaryExpr(string o, shared_ptr<P1Expr> x) : op(std::move(o)), e(std::move(x)) {}
    void collectIds(vector<pair<string,int>>& ids) override { e->collectIds(ids); }
    P1Value eval(P1Env& env) override {
        P1Value v = e->eval(env);
        if (!v.isNum()) throw P1Error(P1Error::RUNTIME, "Error", 0);
        if (op == "-") {
            if (v.kind == P1Value::INT) return P1Value::mkInt(-v.i);
            return P1Value::mkFloat(-v.d);
        }
        return v;
    }
};

class P1BinExpr : public P1Expr {
    string op; shared_ptr<P1Expr> l, r;
public:
    P1BinExpr(string o, shared_ptr<P1Expr> a, shared_ptr<P1Expr> b) : op(std::move(o)), l(std::move(a)), r(std::move(b)) {}
    void collectIds(vector<pair<string,int>>& ids) override { l->collectIds(ids); r->collectIds(ids); }
    P1Value eval(P1Env& env) override {
        P1Value a = l->eval(env), b = r->eval(env);
        if (op == "=" || op == "<>" || op == ">" || op == "<" || op == ">=" || op == "<=") {
            double x = a.num(), y = b.num();
            int cmp;
            if (fabs(x - y) <= 0.0001) cmp = 0;
            else cmp = x < y ? -1 : 1;
            if (op == "=") return P1Value::mkBool(cmp == 0);
            if (op == "<>") return P1Value::mkBool(cmp != 0);
            if (op == ">") return P1Value::mkBool(cmp > 0);
            if (op == "<") return P1Value::mkBool(cmp < 0);
            if (op == ">=") return P1Value::mkBool(cmp >= 0);
            return P1Value::mkBool(cmp <= 0);
        }
        if (!a.isNum() || !b.isNum()) throw P1Error(P1Error::RUNTIME, "Error", 0);
        if (op == "/") {
            double y = b.num();
            if (y == 0.0) throw P1Error(P1Error::RUNTIME, "Error", 0);
            if (a.kind == P1Value::INT && b.kind == P1Value::INT && b.i != 0 && a.i % b.i == 0)
                return P1Value::mkInt(a.i / b.i);
            return P1Value::mkFloat(a.num() / y);
        }
        bool fl = (a.kind == P1Value::FLOAT || b.kind == P1Value::FLOAT);
        if (fl) {
            double x = a.num(), y = b.num();
            if (op == "+") return P1Value::mkFloat(x + y);
            if (op == "-") return P1Value::mkFloat(x - y);
            if (op == "*") return P1Value::mkFloat(x * y);
        } else {
            long long x = a.i, y = b.i;
            if (op == "+") return P1Value::mkInt(x + y);
            if (op == "-") return P1Value::mkInt(x - y);
            if (op == "*") return P1Value::mkInt(x * y);
        }
        throw P1Error(P1Error::RUNTIME, "Error", 0);
    }
};

class P1Parser {
    vector<P1Token> toks;
    size_t pos = 0;
    P1Env& env;
    bool sameLine(int l) const { return pos < toks.size() && toks[pos].line == l; }
    P1Token& cur() { return toks[pos]; }
    bool isOp(const string& s) { return cur().type == P1TokType::OP && cur().text == s; }
    P1Token consume() { return toks[pos++]; }
    void expectOp(const string& s) {
        if (cur().type == P1TokType::LEXERR) throw P1Error(P1Error::LEX, "Unrecognized token with first char : '" + cur().text + "'", cur().line);
        if (!isOp(s)) throw P1Error(P1Error::SYNTAX, "Unexpected token : '" + cur().text + "'", cur().line);
        pos++;
    }
    void checkLex() {
        if (cur().type == P1TokType::LEXERR)
            throw P1Error(P1Error::LEX, "Unrecognized token with first char : '" + cur().text + "'", cur().line);
    }
    bool isOperatorContinuation() {
        if (cur().type != P1TokType::OP) return false;
        const string& s = cur().text;
        return s == "+" || s == "-" || s == "*" || s == "/" || s == "=" || s == "<>" ||
               s == ">" || s == "<" || s == ">=" || s == "<=" || s == ")" || s == ";";
    }
    void maybeCheckId(shared_ptr<P1Expr> e) {
        vector<pair<string,int>> ids;
        e->collectIds(ids);
        for (auto& p : ids) {
            if (!env.has(p.first))
                throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + p.first + "'", p.second);
        }
    }
public:
    P1Parser(vector<P1Token> t, P1Env& e) : toks(std::move(t)), env(e) {}

    struct Result { enum Type { NONE, VALUE, QUIT, ERROR } type; P1Value v; P1Error err; int errLine; };

    void skipErrorLine(int l) {
        while (pos < toks.size() && toks[pos].line == l) pos++;
    }

    bool atEof() { return cur().type == P1TokType::EOF_TOK; }
    int curLine() { return cur().line; }

    shared_ptr<P1Expr> parseFactor() {
        checkLex();
        string sign;
        bool hasSign = false;
        if (isOp("+") || isOp("-")) { sign = cur().text; hasSign = true; pos++; checkLex(); }
        if (hasSign) {
            if (cur().type == P1TokType::NUM) {
                P1Token t = consume();
                P1Value v = t.isFloat ? P1Value::mkFloat(t.dval) : P1Value::mkInt(t.ival);
                if (sign == "-") {
                    if (v.kind == P1Value::INT) v.i = -v.i; else v.d = -v.d;
                }
                return make_shared<P1LitExpr>(v);
            }
            if (cur().type == P1TokType::LEXERR)
                throw P1Error(P1Error::LEX, "Unrecognized token with first char : '" + cur().text + "'", cur().line);
            throw P1Error(P1Error::SYNTAX, "Unexpected token : '" + cur().text + "'", cur().line);
        }
        if (cur().type == P1TokType::NUM) {
            P1Token t = consume();
            if (t.isFloat) return make_shared<P1LitExpr>(P1Value::mkFloat(t.dval));
            return make_shared<P1LitExpr>(P1Value::mkInt(t.ival));
        }
        if (cur().type == P1TokType::ID) {
            P1Token t = consume();
            return make_shared<P1IdExpr>(t.text, t.line);
        }
        if (isOp("(")) {
            pos++;
            auto e = parseArith();
            checkLex();
            if (!isOp(")")) throw P1Error(P1Error::SYNTAX, "Unexpected token : '" + cur().text + "'", cur().line);
            pos++;
            return e;
        }
        throw P1Error(P1Error::SYNTAX, "Unexpected token : '" + cur().text + "'", cur().line);
    }

    shared_ptr<P1Expr> parseTerm() {
        auto left = parseFactor();
        while (true) {
            checkLex();
            if (isOp("*") || isOp("/")) {
                char lineTok = 0;
                // semantic check of left when operator is encountered
                vector<pair<string,int>> ids; left->collectIds(ids);
                for (auto& p : ids) if (!env.has(p.first)) throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + p.first + "'", p.second);
                string op = consume().text;
                auto right = parseFactor();
                left = make_shared<P1BinExpr>(op, left, right);
            } else break;
        }
        return left;
    }

    shared_ptr<P1Expr> parseArith() {
        auto left = parseTerm();
        while (true) {
            checkLex();
            if (isOp("+") || isOp("-")) {
                vector<pair<string,int>> ids; left->collectIds(ids);
                for (auto& p : ids) if (!env.has(p.first)) throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + p.first + "'", p.second);
                string op = consume().text;
                auto right = parseTerm();
                left = make_shared<P1BinExpr>(op, left, right);
            } else break;
        }
        return left;
    }

    shared_ptr<P1Expr> parseBooleanTail(shared_ptr<P1Expr> left) {
        checkLex();
        if (cur().type == P1TokType::OP) {
            string s = cur().text;
            if (s == "=" || s == "<>" || s == ">" || s == "<" || s == ">=" || s == "<=") {
                vector<pair<string,int>> ids; left->collectIds(ids);
                for (auto& p : ids) if (!env.has(p.first)) throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + p.first + "'", p.second);
                string op = consume().text;
                auto right = parseArith();
                return make_shared<P1BinExpr>(op, left, right);
            }
        }
        return left;
    }

    Result parseCommand() {
        if (cur().type == P1TokType::LEXERR)
            throw P1Error(P1Error::LEX, "Unrecognized token with first char : '" + cur().text + "'", cur().line);
        if (cur().type == P1TokType::ID && cur().text == "quit") {
            return Result{Result::QUIT, P1Value(), P1Error(P1Error::SYNTAX, "", 0), 0};
        }
        if (cur().type == P1TokType::ID && pos + 1 < toks.size() &&
            toks[pos + 1].type == P1TokType::OP && toks[pos + 1].text == ":=") {
            P1Token id = consume();
            consume(); // :=
            auto e = parseArith();
            e = parseBooleanTail(e);
            checkLex();
            expectOp(";");
            P1Value v = e->eval(env);
            env.set(id.text, v);
            return Result{Result::VALUE, v, P1Error(P1Error::SYNTAX, "", 0), 0};
        }
        auto e = parseArith();
        e = parseBooleanTail(e);
        checkLex();
        if (!isOp(";")) throw P1Error(P1Error::SYNTAX, "Unexpected token : '" + cur().text + "'", cur().line);
        vector<pair<string,int>> ids; e->collectIds(ids);
        for (auto& p : ids) if (!env.has(p.first)) throw P1Error(P1Error::UNDEF, "Undefined identifier : '" + p.first + "'", p.second);
        pos++;
        P1Value v = e->eval(env);
        return Result{Result::VALUE, v, P1Error(P1Error::SYNTAX, "", 0), 0};
    }
};

// collectIds implementations
void P1IdExpr_collect_helper() {}

class P1Interpreter {
    P1Env env;
    unique_ptr<P1Parser> parser;
    bool exits = false;
public:
    void run() {
        int testNum;
        if (!(cin >> testNum)) return;
        string rest((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
        P1Lexer lex(rest);
        auto toks = lex.tokenize();
        parser = make_unique<P1Parser>(toks, env);
        cout << "Program starts...\n";
        while (!exits) {
            if (parser->atEof()) break;
            cout << "> ";
            int startLine = parser->curLine();
            try {
                auto res = parser->parseCommand();
                if (res.type == P1Parser::Result::QUIT) {
                    cout << "Program exits...\n";
                    exits = true;
                    break;
                }
                cout << res.v.show() << "\n";
            } catch (P1Error& e) {
                if (e.kind == P1Error::UNDEF)
                    cout << e.msg << "\n";
                else if (e.kind == P1Error::RUNTIME)
                    cout << "Error\n";
                else
                    cout << e.msg << "\n";
                parser->skipErrorLine(e.line);
                (void)startLine;
            }
            // successful command may leave tokens on same line; that's fine
        }
    }
};

#else

/* ======================= OurC Project 2/3/4 ======================= */

enum class PrimType { INT_T, FLOAT_T, CHAR_T, BOOL_T, STRING_T, VOID_T, ARR };

enum class TokType { ID, NUM, STR, CHAR, BOOL_CONST, KW, OP, LEXERR, DIRECTIVE, EOF_T };

class Token {
public:
    TokType type = TokType::EOF_T;
    string text;
    bool isFloat = false;
    long long ival = 0;
    double dval = 0.0;
    string sval;
    int line = 1;
    Token() {}
    Token(TokType t, string s, int l) : type(t), text(std::move(s)), line(l) {}
};

class CompileError : public exception {
public:
    enum Kind { LEX, SYNTAX, UNDEF } kind;
    string msg;
    int line;
    CompileError(Kind k, string m, int l) : kind(k), msg(std::move(m)), line(l) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

class EvalError : public exception {
public:
    enum Kind { UNDEF, RUNTIME } kind;
    string msg;
    int line = 0;
    EvalError(Kind k, string m, int l = 0) : kind(k), msg(std::move(m)), line(l) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

class Lexer {
    string src;
    size_t pos = 0;
    int line = 1;
    bool isLetter(char c) const { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    bool isDigit(char c) const { return c >= '0' && c <= '9'; }
    bool isIdChar(char c) const { return isLetter(c) || isDigit(c) || c == '_'; }
    static bool isKw(const string& s) {
        static const set<string> kws = {"int","float","char","bool","string","void","if","else","while","do","return"};
        return kws.count(s) != 0;
    }
public:
    Lexer(string s) : src(std::move(s)) {}
    vector<Token> tokenize() {
        vector<Token> out;
        while (pos < src.size()) {
            char c = src[pos];
            if (c == '\n') { line++; pos++; continue; }
            if (c == '\r' || c == ' ' || c == '\t' || c == '\f' || c == '\v') { pos++; continue; }
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                while (pos < src.size() && src[pos] != '\n') pos++;
                continue;
            }
            int tokLine = line;
            if (isLetter(c)) {
                string s;
                while (pos < src.size() && isIdChar(src[pos])) s += src[pos++];
                if (s == "InputBufferAppend") {
                    if (pos < src.size()) {
                        if (src[pos] == '\r' && pos + 1 < src.size() && src[pos + 1] == '\n') {
                            line++; pos += 2;
                        } else if (src[pos] == '\n') {
                            line++; pos++;
                        } else if (src[pos] == '\r' || src[pos] == ' ' || src[pos] == '\t' ||
                                   src[pos] == '\f' || src[pos] == '\v') {
                            pos++;
                        }
                    }
                    const string endMark = "EndInputBufferAppend";
                    size_t endPos = src.find(endMark, pos);
                    string content;
                    if (endPos == string::npos) {
                        content = src.substr(pos);
                        for (char ch : content) if (ch == '\n') line++;
                        pos = src.size();
                    } else {
                        content = src.substr(pos, endPos - pos);
                        for (char ch : content) if (ch == '\n') line++;
                        pos = endPos + endMark.size();
                    }
                    Token t(TokType::DIRECTIVE, content, line);
                    out.push_back(t);
                    continue;
                }
                if (s == "true" || s == "false") {
                    Token t(TokType::BOOL_CONST, s, tokLine);
                    t.sval = s;
                    out.push_back(t);
                } else if (isKw(s)) {
                    out.emplace_back(TokType::KW, s, tokLine);
                } else {
                    out.emplace_back(TokType::ID, s, tokLine);
                }
                continue;
            }
            if (isDigit(c) || (c == '.' && pos + 1 < src.size() && isDigit(src[pos + 1]))) {
                string s;
                bool fl = false;
                while (pos < src.size() && isDigit(src[pos])) s += src[pos++];
                if (pos < src.size() && src[pos] == '.') {
                    fl = true; s += src[pos++];
                    while (pos < src.size() && isDigit(src[pos])) s += src[pos++];
                }
                Token t(TokType::NUM, s, tokLine);
                t.isFloat = fl;
                if (fl) t.dval = stod(s);
                else t.ival = stoll(s);
                out.push_back(t);
                continue;
            }
            if (c == '"') {
                size_t startPos = pos;
                pos++;
                string s;
                bool closed = false;
                while (pos < src.size() && src[pos] != '\n') {
                    if (src[pos] == '"') { pos++; closed = true; break; }
                    if (src[pos] == '\\' && pos + 1 < src.size()) {
                        char e = src[pos + 1];
                        pos += 2;
                        if (e == 'n') s += '\n';
                        else if (e == 't') s += '\t';
                        else if (e == '"') s += '"';
                        else if (e == '\\') s += '\\';
                        else if (e == 'r') s += '\r';
                        else { s += '\\'; s += e; }
                    } else s += src[pos++];
                }
                if (closed) {
                    Token t(TokType::STR, src.substr(startPos, pos - startPos), tokLine);
                    t.sval = s;
                    out.push_back(t);
                } else {
                    Token t(TokType::LEXERR, "\"", tokLine);
                    out.push_back(t);
                    while (pos < src.size() && src[pos] != '\n') pos++;
                }
                continue;
            }
            if (c == '\'') {
                size_t startPos = pos;
                pos++;
                string s;
                if (pos < src.size() && src[pos] == '\\' && pos + 1 < src.size()) {
                    char e = src[pos + 1];
                    pos += 2;
                    if (e == 'n') s += '\n';
                    else if (e == 't') s += '\t';
                    else if (e == '\'') s += '\'';
                    else if (e == '\\') s += '\\';
                    else s += e;
                } else if (pos < src.size()) s += src[pos++];
                if (pos < src.size() && src[pos] == '\'') {
                    pos++;
                    Token t(TokType::CHAR, src.substr(startPos, pos - startPos), tokLine);
                    t.sval = s;
                    out.push_back(t);
                } else {
                    Token t(TokType::LEXERR, "'", tokLine);
                    out.push_back(t);
                    while (pos < src.size() && src[pos] != '\n') pos++;
                }
                continue;
            }
            string two, three;
            if (pos + 1 < src.size()) two = src.substr(pos, 2);
            if (two == ">=" || two == "<=" || two == "==" || two == "!=" || two == "&&" ||
                two == "||" || two == "+=" || two == "-=" || two == "*=" || two == "/=" ||
                two == "%=" || two == "++" || two == "--" || two == ">>" || two == "<<") {
                pos += 2;
                out.emplace_back(TokType::OP, two, tokLine);
                continue;
            }
            if (string("()[]{};,.?+-*/%^><=&|!:+-").find(c) != string::npos && c != '.') {
                pos++;
                out.emplace_back(TokType::OP, string(1, c), tokLine);
                continue;
            }
            Token t(TokType::LEXERR, string(1, c), tokLine);
            out.push_back(t);
            while (pos < src.size() && src[pos] != '\n') pos++;
        }
        out.emplace_back(TokType::EOF_T, "", line);
        return out;
    }
};

/* ---------- Values, Cells, Variables, Scopes ---------- */

enum class ValKind { INT_V, FLOAT_V, CHAR_V, BOOL_V, STR_V, ARRAY_V, COUT_V, CIN_V, CHAIN_V, VOID_V };

class Value;
class Cell;
class Var;

class Value {
public:
    ValKind kind = ValKind::VOID_V;
    long long i = 0;
    double d = 0.0;
    char c = 0;
    bool b = false;
    string s;
    shared_ptr<Var> arr;
    shared_ptr<Value> last;

    static Value mkInt(long long v) { Value x; x.kind = ValKind::INT_V; x.i = v; return x; }
    static Value mkFloat(double v) { Value x; x.kind = ValKind::FLOAT_V; x.d = v; return x; }
    static Value mkChar(char v) { Value x; x.kind = ValKind::CHAR_V; x.c = v; return x; }
    static Value mkBool(bool v) { Value x; x.kind = ValKind::BOOL_V; x.b = v; return x; }
    static Value mkStr(string v) { Value x; x.kind = ValKind::STR_V; x.s = std::move(v); return x; }
    static Value mkArray(shared_ptr<Var> a) { Value x; x.kind = ValKind::ARRAY_V; x.arr = std::move(a); return x; }
    static Value mkCout() { Value x; x.kind = ValKind::COUT_V; return x; }
    static Value mkCin() { Value x; x.kind = ValKind::CIN_V; return x; }
    static Value mkChain(Value v) { Value x; x.kind = ValKind::CHAIN_V; x.last = make_shared<Value>(std::move(v)); return x; }
    static Value mkVoid() { Value x; x.kind = ValKind::VOID_V; return x; }

    bool isCoutLike() const { return kind == ValKind::COUT_V || kind == ValKind::CHAIN_V; }
    bool isCinLike() const { return kind == ValKind::CIN_V || (kind == ValKind::CHAIN_V && last && last->kind == ValKind::CIN_V); }
    Value unwrap() const {
        const Value* p = this;
        while (p->kind == ValKind::CHAIN_V && p->last) p = p->last.get();
        return *p;
    }
    bool isNum() const { return kind == ValKind::INT_V || kind == ValKind::FLOAT_V; }
    double asDouble() const {
        if (kind == ValKind::INT_V) return (double)i;
        if (kind == ValKind::FLOAT_V) return d;
        if (kind == ValKind::CHAR_V) return (double)(unsigned char)c;
        if (kind == ValKind::BOOL_V) return b ? 1.0 : 0.0;
        return 0.0;
    }
    long long asInt() const { return (long long)asDouble(); }
    bool truthy() const {
        switch (kind) {
            case ValKind::BOOL_V: return b;
            case ValKind::INT_V: return i != 0;
            case ValKind::FLOAT_V: return d != 0.0;
            case ValKind::CHAR_V: return c != 0;
            case ValKind::STR_V: return !s.empty();
            default: return false;
        }
    }
    string show() const;
    string toStrForConcat() const {
        Value u = unwrap();
        return u.show();
    }
};

class Cell {
public:
    Value v;
    Cell() : v(Value::mkVoid()) {}
    explicit Cell(Value x) : v(std::move(x)) {}
};

class Var {
public:
    PrimType type = PrimType::INT_T;
    bool isArray = false;
    int arraySize = 0;
    shared_ptr<Cell> cell;
    vector<shared_ptr<Cell>> elems;
    Var(PrimType t): type(t) {}
};

class Scope {
public:
    shared_ptr<Scope> parent;
    unordered_map<string, shared_ptr<Var>> vars;
    explicit Scope(shared_ptr<Scope> p = nullptr) : parent(std::move(p)) {}
    shared_ptr<Var> lookup(const string& n) {
        for (Scope* s = this; s; s = s->parent.get()) {
            auto it = s->vars.find(n);
            if (it != s->vars.end()) return it->second;
        }
        return nullptr;
    }
    void define(const string& n, shared_ptr<Var> v) { vars[n] = std::move(v); }
};

inline string Value::show() const {
    char buf[256];
    switch (kind) {
        case ValKind::INT_V: return to_string(i);
        case ValKind::FLOAT_V: snprintf(buf, sizeof(buf), "%.3f", d); return string(buf);
        case ValKind::CHAR_V: return string(1, c);
        case ValKind::BOOL_V: return b ? "true" : "false";
        case ValKind::STR_V: return s;
        case ValKind::CHAIN_V: return last ? last->show() : "";
        case ValKind::ARRAY_V: {
            if (!arr || !arr->isArray) return "";
            if (arr->type == PrimType::CHAR_T) {
                string r;
                for (auto& cell : arr->elems) {
                    char ch = (char)cell->v.asInt();
                    if (ch == '\0') continue;
                    r.push_back(ch);
                }
                return r;
            }
            return "";
        }
        case ValKind::VOID_V: return "";
        default: return "";
    }
}

/* ---------- AST ---------- */

class Expr;
class Stmt;
using ExprPtr = shared_ptr<Expr>;
using StmtPtr = shared_ptr<Stmt>;

class Runtime;
class FunctionDef;

class LValue {
public:
    virtual ~LValue() {}
    virtual shared_ptr<Cell> resolve(Runtime& rt, shared_ptr<Scope> sc) = 0;
    virtual void getTokens(vector<string>& out) = 0;
};

class Expr {
public:
    int tokLine = 1;
    virtual ~Expr() {}
    virtual Value eval(Runtime& rt, shared_ptr<Scope> sc) = 0;
    virtual void getTokens(vector<string>& out) = 0;
};

class LiteralExpr : public Expr {
public:
    Value val;
    string raw;
    LiteralExpr(Value v, string r) : val(std::move(v)), raw(std::move(r)) {}
    Value eval(Runtime&, shared_ptr<Scope>) override { return val; }
    void getTokens(vector<string>& out) override { out.push_back(raw); }
};

class VarLValue : public LValue {
public:
    string name;
    int line;
    VarLValue(string n, int l) : name(std::move(n)), line(l) {}
    shared_ptr<Cell> resolve(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override { out.push_back(name); }
};

class IndexExpr;
class IndexLValue : public LValue {
public:
    string name;
    ExprPtr index;
    int line;
    IndexLValue(string n, ExprPtr idx, int l) : name(std::move(n)), index(std::move(idx)), line(l) {}
    shared_ptr<Cell> resolve(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override;
};

class IdentExpr : public Expr {
public:
    string name;
    int line;
    IdentExpr(string n, int l) : name(std::move(n)), line(l) { tokLine = l; }
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override { out.push_back(name); }
};

class IndexExpr : public Expr {
public:
    string name;
    ExprPtr index;
    int line;
    IndexExpr(string n, ExprPtr idx, int l) : name(std::move(n)), index(std::move(idx)), line(l) { tokLine = l; }
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        out.push_back(name);
        out.push_back("[");
        index->getTokens(out);
        out.push_back("]");
    }
};

class ParenExpr : public Expr {
public:
    ExprPtr inner;
    explicit ParenExpr(ExprPtr e) : inner(std::move(e)) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override { return inner->eval(rt, sc); }
    void getTokens(vector<string>& out) override {
        out.push_back("(");
        inner->getTokens(out);
        out.push_back(")");
    }
};

class UnaryExpr : public Expr {
public:
    string op;
    ExprPtr operand;
    UnaryExpr(string o, ExprPtr e) : op(std::move(o)), operand(std::move(e)) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        out.push_back(op);
        operand->getTokens(out);
    }
};

class IncDecExpr : public Expr {
public:
    string op;
    ExprPtr target; // IdentExpr or IndexExpr
    bool prefix;
    IncDecExpr(string o, ExprPtr t, bool pre) : op(std::move(o)), target(std::move(t)), prefix(pre) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        if (prefix) { out.push_back(op); target->getTokens(out); }
        else { target->getTokens(out); out.push_back(op); }
    }
};

class BinaryExpr : public Expr {
public:
    string op;
    ExprPtr left, right;
    BinaryExpr(string o, ExprPtr l, ExprPtr r) : op(std::move(o)), left(std::move(l)), right(std::move(r)) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        left->getTokens(out);
        out.push_back(op);
        right->getTokens(out);
    }
};

class AssignExpr : public Expr {
public:
    string op;
    shared_ptr<LValue> lhs;
    ExprPtr rhs;
    AssignExpr(string o, shared_ptr<LValue> l, ExprPtr r) : op(std::move(o)), lhs(std::move(l)), rhs(std::move(r)) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        lhs->getTokens(out);
        out.push_back(op);
        rhs->getTokens(out);
    }
};

class TernaryExpr : public Expr {
public:
    ExprPtr cond, a, b;
    TernaryExpr(ExprPtr c, ExprPtr x, ExprPtr y) : cond(std::move(c)), a(std::move(x)), b(std::move(y)) {}
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override {
        Value cv = cond->eval(rt, sc).unwrap();
        return cv.truthy() ? a->eval(rt, sc) : b->eval(rt, sc);
    }
    void getTokens(vector<string>& out) override {
        cond->getTokens(out);
        out.push_back("?");
        a->getTokens(out);
        out.push_back(":");
        b->getTokens(out);
    }
};

class CommaExpr : public Expr {
public:
    vector<ExprPtr> parts;
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override {
        Value last = Value::mkVoid();
        for (auto& p : parts) last = p->eval(rt, sc);
        return last;
    }
    void getTokens(vector<string>& out) override {
        for (size_t i = 0; i < parts.size(); i++) {
            if (i) out.push_back(",");
            parts[i]->getTokens(out);
        }
    }
};

class CallExpr : public Expr {
public:
    string name;
    vector<ExprPtr> args;
    int line;
    CallExpr(string n, vector<ExprPtr> a, int l) : name(std::move(n)), args(std::move(a)), line(l) { tokLine = l; }
    Value eval(Runtime& rt, shared_ptr<Scope> sc) override;
    void getTokens(vector<string>& out) override {
        out.push_back(name);
        out.push_back("(");
        for (size_t i = 0; i < args.size(); i++) {
            if (i) out.push_back(",");
            args[i]->getTokens(out);
        }
        out.push_back(")");
    }
};

/* Pretty helpers */
class Pretty {
public:
    static bool isWordLike(const string& s) {
        if (s.empty()) return false;
        char c = s[0];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') return true;
        if (c >= '0' && c <= '9') return true;
        if (s == "\"" || s == "'") return true;
        return false;
    }
    static string joinTokens(const vector<string>& ts) {
        string res;
        for (size_t i = 0; i < ts.size(); i++) {
            const string& cur = ts[i];
            if (i == 0) { res += cur; continue; }
            const string& prev = ts[i - 1];
            bool noSpace = false;
            if ((cur == "(" || cur == "[") && isWordLike(prev)) noSpace = true;
            if ((cur == "++" || cur == "--") && (isWordLike(prev) || prev == "]")) noSpace = true;
            if (cur == "," && PROJECT == 2) noSpace = true;
            if (noSpace) res += cur;
            else { res += " "; res += cur; }
        }
        return res;
    }
    static string exprStr(const ExprPtr& e) {
        vector<string> ts;
        e->getTokens(ts);
        return joinTokens(ts);
    }
};

class Param {
public:
    PrimType type = PrimType::INT_T;
    bool byRef = false;
    string name;
    bool isArray = false;
    int arraySize = 0;
};

struct VarDeclInfo {
    PrimType type = PrimType::INT_T;
    string name;
    bool isArray = false;
    int arraySize = 0;
};

class FunctionDef {
public:
    PrimType retType = PrimType::VOID_T;
    string name;
    vector<Param> params;
    bool explicitVoidParam = false;
    StmtPtr body; // CompoundStmt
    string retTypeName() const {
        switch (retType) {
            case PrimType::INT_T: return "int";
            case PrimType::FLOAT_T: return "float";
            case PrimType::CHAR_T: return "char";
            case PrimType::BOOL_T: return "bool";
            case PrimType::STRING_T: return "string";
            default: return "void";
        }
    }
    static string typeName(PrimType t) {
        switch (t) {
            case PrimType::INT_T: return "int";
            case PrimType::FLOAT_T: return "float";
            case PrimType::CHAR_T: return "char";
            case PrimType::BOOL_T: return "bool";
            case PrimType::STRING_T: return "string";
            default: return "void";
        }
    }
    string paramsTokensStr() const {
        vector<string> all;
        for (size_t i = 0; i < params.size(); i++) {
            if (i) all.push_back(",");
            all.push_back(typeName(params[i].type));
            if (params[i].byRef) all.push_back("&");
            all.push_back(params[i].name);
            if (params[i].isArray) {
                all.push_back("[");
                all.push_back(to_string(params[i].arraySize));
                all.push_back("]");
            }
        }
        return Pretty::joinTokens(all);
    }
    vector<string> signatureTokens() const {
        vector<string> all;
        all.push_back(retTypeName());
        all.push_back(name);
        all.push_back("(");
        for (size_t i = 0; i < params.size(); i++) {
            if (i) all.push_back(",");
            all.push_back(typeName(params[i].type));
            if (params[i].byRef) all.push_back("&");
            all.push_back(params[i].name);
            if (params[i].isArray) {
                all.push_back("[");
                all.push_back(to_string(params[i].arraySize));
                all.push_back("]");
            }
        }
        all.push_back(")");
        return all;
    }
    string prettyFunction(bool proj2Style);
};

class Stmt {
public:
    int tokLine = 1;
    virtual ~Stmt() {}
    virtual void exec(Runtime& rt, shared_ptr<Scope> sc) = 0;
    virtual void pretty(vector<string>& lines, int indent) = 0;
};

class NullStmt : public Stmt {
public:
    void exec(Runtime&, shared_ptr<Scope>) override {}
    void pretty(vector<string>& lines, int indent) override {
        lines.push_back(string(indent * 2, ' ') + ";");
    }
};

class ExprStmt : public Stmt {
public:
    ExprPtr expr;
    explicit ExprStmt(ExprPtr e) : expr(std::move(e)) {}
    void exec(Runtime& rt, shared_ptr<Scope> sc) override { expr->eval(rt, sc); }
    void pretty(vector<string>& lines, int indent) override {
        vector<string> ts;
        expr->getTokens(ts);
        ts.push_back(";");
        lines.push_back(string(indent * 2, ' ') + Pretty::joinTokens(ts));
    }
};

class ReturnStmt : public Stmt {
public:
    ExprPtr expr;
    explicit ReturnStmt(ExprPtr e) : expr(std::move(e)) {}
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override {
        vector<string> ts;
        ts.push_back("return");
        if (expr) expr->getTokens(ts);
        ts.push_back(";");
        lines.push_back(string(indent * 2, ' ') + Pretty::joinTokens(ts));
    }
};

class DeclStmt : public Stmt {
public:
    PrimType type = PrimType::INT_T;
    vector<VarDeclInfo> decls;
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override {
        vector<string> ts;
        ts.push_back(FunctionDef::typeName(type));
        for (size_t i = 0; i < decls.size(); i++) {
            if (i) ts.push_back(",");
            ts.push_back(decls[i].name);
            if (decls[i].isArray) {
                ts.push_back("[");
                ts.push_back(to_string(decls[i].arraySize));
                ts.push_back("]");
            }
        }
        ts.push_back(";");
        lines.push_back(string(indent * 2, ' ') + Pretty::joinTokens(ts));
    }
};

class CompoundStmt : public Stmt {
public:
    vector<StmtPtr> stmts;
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override;
};

class IfStmt : public Stmt {
public:
    ExprPtr cond;
    StmtPtr thenStmt, elseStmt;
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override;
};

class WhileStmt : public Stmt {
public:
    ExprPtr cond;
    StmtPtr body;
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override;
};

class DoWhileStmt : public Stmt {
public:
    StmtPtr body;
    ExprPtr cond;
    void exec(Runtime& rt, shared_ptr<Scope> sc) override;
    void pretty(vector<string>& lines, int indent) override;
};

/* ---------- Program state and runtime ---------- */

struct GlobalVarInfo {
    PrimType type = PrimType::INT_T;
    string name;
    bool isArray = false;
    int arraySize = 0;
    string prettyStr() const {
        vector<string> ts;
        ts.push_back(FunctionDef::typeName(type));
        ts.push_back(name);
        if (isArray) { ts.push_back("["); ts.push_back(to_string(arraySize)); ts.push_back("]"); }
        ts.push_back(";");
        return Pretty::joinTokens(ts);
    }
};

class Program {
public:
    unordered_map<string, shared_ptr<Var>> globals;
    unordered_map<string, GlobalVarInfo> globalInfos;
    unordered_map<string, shared_ptr<FunctionDef>> functions;
    vector<string> globalVarOrder;
};

class ReturnSignal {
public:
    Value v;
    explicit ReturnSignal(Value x) : v(std::move(x)) {}
};

class Runtime {
public:
    Program& prog;
    shared_ptr<Scope> globalScope;
    bool exited = false;
    bool verbose = false;
    bool evalMode = false; // true for project 3/4
    string inputBuf;
    size_t inputPos = 0;
    explicit Runtime(Program& p) : prog(p), globalScope(make_shared<Scope>(nullptr)) {}

    void printOut(const string& s) { cout << s; }
    void appendInput(const string& s) { inputBuf += s; }
    void skipInputWhite() {
        while (inputPos < inputBuf.size() && isspace((unsigned char)inputBuf[inputPos])) inputPos++;
    }
    EvalError noInputError(const string& disp) {
        return EvalError(EvalError::RUNTIME, "Runtime error : No input when cin '" + disp + "'!");
    }
    EvalError inputError(char bad, const string& disp) {
        return EvalError(EvalError::RUNTIME, "Runtime error : Input error : " + string(1, bad) +
                                 " when cin '" + disp + "'!");
    }
    string readInputWord(const string& disp) {
        skipInputWhite();
        if (inputPos >= inputBuf.size()) throw noInputError(disp);
        size_t s = inputPos;
        while (inputPos < inputBuf.size() && !isspace((unsigned char)inputBuf[inputPos])) inputPos++;
        return inputBuf.substr(s, inputPos - s);
    }
    Value readInputForType(PrimType t, const string& disp) {
        skipInputWhite();
        if (inputPos >= inputBuf.size()) throw noInputError(disp);
        if (t == PrimType::CHAR_T) {
            char c = inputBuf[inputPos++];
            return Value::mkChar(c);
        }
        if (t == PrimType::STRING_T) {
            return Value::mkStr(readInputWord(disp));
        }
        if (t == PrimType::BOOL_T) {
            size_t s = inputPos;
            string tok = readInputWord(disp);
            if (tok == "true") return Value::mkBool(true);
            if (tok == "false") return Value::mkBool(false);
            inputPos = s;
            char bad = tok.empty() ? ' ' : tok[0];
            throw inputError(bad, disp);
        }
        if (t == PrimType::INT_T) {
            size_t s = inputPos;
            size_t p = s;
            if (p < inputBuf.size() && (inputBuf[p] == '+' || inputBuf[p] == '-')) p++;
            size_t d = p;
            while (p < inputBuf.size() && isdigit((unsigned char)inputBuf[p])) p++;
            if (p == d) {
                char bad = (p < inputBuf.size()) ? inputBuf[p] : (s < inputBuf.size() ? inputBuf[s] : ' ');
                inputPos = p;
                throw inputError(bad, disp);
            }
            long long val = stoll(inputBuf.substr(s, p - s));
            inputPos = p;
            return Value::mkInt(val);
        }
        if (t == PrimType::FLOAT_T) {
            size_t s = inputPos;
            size_t p = s;
            if (p < inputBuf.size() && (inputBuf[p] == '+' || inputBuf[p] == '-')) p++;
            size_t d = p;
            while (p < inputBuf.size() && isdigit((unsigned char)inputBuf[p])) p++;
            if (p < inputBuf.size() && inputBuf[p] == '.') {
                p++;
                while (p < inputBuf.size() && isdigit((unsigned char)inputBuf[p])) p++;
            }
            if (p == d || (p == d + 1 && inputBuf[d] == '.')) {
                char bad = (p < inputBuf.size()) ? inputBuf[p] : (s < inputBuf.size() ? inputBuf[s] : ' ');
                inputPos = p;
                throw inputError(bad, disp);
            }
            double val = stod(inputBuf.substr(s, p - s));
            inputPos = p;
            return Value::mkFloat(val);
        }
        return Value::mkVoid();
    }
    static Value defaultForType(PrimType t) {
        switch (t) {
            case PrimType::INT_T: return Value::mkInt(0);
            case PrimType::FLOAT_T: return Value::mkFloat(0.0);
            case PrimType::CHAR_T: return Value::mkChar(0);
            case PrimType::BOOL_T: return Value::mkBool(false);
            case PrimType::STRING_T: return Value::mkStr("");
            default: return Value::mkVoid();
        }
    }
    shared_ptr<Var> createVar(PrimType t, bool isArray, int size) {
        auto v = make_shared<Var>(t);
        v->isArray = isArray;
        v->arraySize = size;
        if (isArray) {
            for (int i = 0; i < size; i++) v->elems.push_back(make_shared<Cell>(defaultForType(t)));
        } else {
            v->cell = make_shared<Cell>(defaultForType(t));
        }
        return v;
    }
    Value coerceTo(Value v, PrimType t) {
        v = v.unwrap();
        switch (t) {
            case PrimType::INT_T:
                if (v.kind == ValKind::FLOAT_V) return Value::mkInt((long long)v.d);
                if (v.kind == ValKind::CHAR_V) return Value::mkInt((long long)(unsigned char)v.c);
                if (v.kind == ValKind::BOOL_V) return Value::mkInt(v.b ? 1 : 0);
                return v;
            case PrimType::FLOAT_T:
                if (v.kind == ValKind::INT_V) return Value::mkFloat((double)v.i);
                if (v.kind == ValKind::CHAR_V) return Value::mkFloat((double)(unsigned char)v.c);
                if (v.kind == ValKind::BOOL_V) return Value::mkFloat(v.b ? 1.0 : 0.0);
                return v;
            case PrimType::CHAR_T:
                if (v.kind == ValKind::INT_V) return Value::mkChar((char)v.i);
                return v;
            case PrimType::BOOL_T:
                if (v.kind != ValKind::BOOL_V) return Value::mkBool(v.truthy());
                return v;
            case PrimType::STRING_T:
                if (v.kind != ValKind::STR_V) return Value::mkStr(v.show());
                return v;
            default: return v;
        }
    }
    Value callFunction(const string& name, vector<Value>& argVals, shared_ptr<Scope> callerScope, int line);
    void printValue(const Value& v);
};

/* LValue / Expr implementations */

shared_ptr<Cell> VarLValue::resolve(Runtime& rt, shared_ptr<Scope> sc) {
    auto v = sc->lookup(name);
    if (!v) {
        if (rt.prog.globals.count(name)) v = rt.prog.globals[name];
    }
    if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
    if (!v->cell) throw EvalError(EvalError::RUNTIME, "identifier '" + name + "' is an array!");
    return v->cell;
}

shared_ptr<Cell> IndexLValue::resolve(Runtime& rt, shared_ptr<Scope> sc) {
    auto v = sc->lookup(name);
    if (!v && rt.prog.globals.count(name)) v = rt.prog.globals[name];
    if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
    if (!v->isArray) throw EvalError(EvalError::RUNTIME, "identifier '" + name + "' is not an array!");
    Value iv = index->eval(rt, sc).unwrap();
    long long idx = (long long)iv.asDouble();
    if (idx < 0 || idx >= (long long)v->elems.size()) {
        string msg = "Runtime error : array '" + name + "' index '" + Pretty::exprStr(index) +
                     "' = " + to_string(idx) + " out of range!";
        throw EvalError(EvalError::RUNTIME, msg);
    }
    return v->elems[(size_t)idx];
}

void IndexLValue::getTokens(vector<string>& out) {
    out.push_back(name);
    out.push_back("[");
    index->getTokens(out);
    out.push_back("]");
}

Value IdentExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    if (name == "cout") return Value::mkCout();
    if (name == "cin") return Value::mkCin();
    auto v = sc->lookup(name);
    if (!v && rt.prog.globals.count(name)) v = rt.prog.globals[name];
    if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
    if (v->isArray) return Value::mkArray(v);
    return v->cell->v;
}

Value IndexExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    auto v = sc->lookup(name);
    if (!v && rt.prog.globals.count(name)) v = rt.prog.globals[name];
    if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
    if (!v->isArray) throw EvalError(EvalError::RUNTIME, "identifier '" + name + "' is not an array!");
    Value iv = index->eval(rt, sc).unwrap();
    long long idx = (long long)iv.asDouble();
    if (idx < 0 || idx >= (long long)v->elems.size()) {
        string msg = "Runtime error : array '" + name + "' index '" + Pretty::exprStr(index) +
                     "' = " + to_string(idx) + " out of range!";
        throw EvalError(EvalError::RUNTIME, msg);
    }
    return v->elems[(size_t)idx]->v;
}

Value UnaryExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    Value v = operand->eval(rt, sc).unwrap();
    if (op == "!") return Value::mkBool(!v.truthy());
    if (op == "-") {
        if (v.kind == ValKind::INT_V) return Value::mkInt(-v.i);
        if (v.kind == ValKind::FLOAT_V) return Value::mkFloat(-v.d);
        if (v.kind == ValKind::CHAR_V) return Value::mkInt(-(long long)(unsigned char)v.c);
        return Value::mkFloat(-v.asDouble());
    }
    if (op == "+") {
        if (v.kind == ValKind::INT_V || v.kind == ValKind::FLOAT_V) return v;
        return Value::mkInt((long long)v.asDouble());
    }
    return v;
}

Value IncDecExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    shared_ptr<Cell> cell;
    if (auto id = dynamic_pointer_cast<IdentExpr>(target)) {
        cell = VarLValue(id->name, id->line).resolve(rt, sc);
    } else if (auto ix = dynamic_pointer_cast<IndexExpr>(target)) {
        cell = IndexLValue(ix->name, ix->index, ix->line).resolve(rt, sc);
    }
    Value old = cell->v;
    Value nw;
    if (old.kind == ValKind::FLOAT_V) nw = Value::mkFloat(old.d + (op == "++" ? 1 : -1));
    else if (old.kind == ValKind::CHAR_V) nw = Value::mkChar((char)(old.c + (op == "++" ? 1 : -1)));
    else nw = Value::mkInt(old.asInt() + (op == "++" ? 1 : -1));
    cell->v = nw;
    return prefix ? nw : old;
}

Value BinaryExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    if (op == "&&") {
        Value l = left->eval(rt, sc).unwrap();
        if (!l.truthy()) return Value::mkBool(false);
        Value r = right->eval(rt, sc).unwrap();
        return Value::mkBool(r.truthy());
    }
    if (op == "||") {
        Value l = left->eval(rt, sc).unwrap();
        if (l.truthy()) return Value::mkBool(true);
        Value r = right->eval(rt, sc).unwrap();
        return Value::mkBool(r.truthy());
    }
    Value lorig = left->eval(rt, sc);
    if (op == "<<" && (lorig.isCoutLike() || lorig.kind == ValKind::COUT_V)) {
        Value r = right->eval(rt, sc);
        Value ur = r.unwrap();
        rt.printValue(ur);
        return Value::mkChain(ur);
    }
    if (op == ">>" && (lorig.isCinLike() || lorig.kind == ValKind::CIN_V)) {
        if (auto id = dynamic_pointer_cast<IdentExpr>(right)) {
            auto v = sc->lookup(id->name);
            if (!v && rt.prog.globals.count(id->name)) v = rt.prog.globals[id->name];
            if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + id->name + "'", id->line);
            string disp = id->name;
            if (v->isArray) {
                if (v->type == PrimType::CHAR_T) {
                    string word = rt.readInputWord(disp);
                    for (size_t k = 0; k < v->elems.size(); k++)
                        v->elems[k]->v = Value::mkChar(k < word.size() ? word[k] : '\0');
                } else {
                    throw EvalError(EvalError::RUNTIME, "Runtime error : cannot cin into array '" + disp + "'!");
                }
            } else {
                v->cell->v = rt.readInputForType(v->type, disp);
            }
            return Value::mkChain(Value::mkCin());
        }
        if (auto ix = dynamic_pointer_cast<IndexExpr>(right)) {
            auto v = sc->lookup(ix->name);
            if (!v && rt.prog.globals.count(ix->name)) v = rt.prog.globals[ix->name];
            if (!v) throw EvalError(EvalError::UNDEF, "undefined identifier : '" + ix->name + "'", ix->line);
            if (!v->isArray) throw EvalError(EvalError::RUNTIME, "identifier '" + ix->name + "' is not an array!");
            Value iv = ix->index->eval(rt, sc).unwrap();
            long long idx = (long long)iv.asDouble();
            string disp = ix->name + "[ " + to_string(idx) + " ]";
            if (idx < 0 || idx >= (long long)v->elems.size()) {
                string msg = "Runtime error : array '" + ix->name + "' index '" + Pretty::exprStr(ix->index) +
                             "' = " + to_string(idx) + " out of range!";
                throw EvalError(EvalError::RUNTIME, msg);
            }
            v->elems[(size_t)idx]->v = rt.readInputForType(v->type, disp);
            return Value::mkChain(Value::mkCin());
        }
        // Fallback: evaluate target if possible to trigger its errors, then no input
        if (right) right->eval(rt, sc);
        throw rt.noInputError("");
    }
    Value l = lorig.unwrap();
    Value r = right->eval(rt, sc).unwrap();
    if (op == "+") {
        if (l.kind == ValKind::STR_V || r.kind == ValKind::STR_V) {
            return Value::mkStr(l.toStrForConcat() + r.toStrForConcat());
        }
        if (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V)
            return Value::mkFloat(l.asDouble() + r.asDouble());
        return Value::mkInt(l.asInt() + r.asInt());
    }
    if (op == "-") {
        if (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V)
            return Value::mkFloat(l.asDouble() - r.asDouble());
        return Value::mkInt(l.asInt() - r.asInt());
    }
    if (op == "*") {
        if (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V)
            return Value::mkFloat(l.asDouble() * r.asDouble());
        return Value::mkInt(l.asInt() * r.asInt());
    }
    if (op == "/") {
        if (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V) {
            if (r.asDouble() == 0.0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
            return Value::mkFloat(l.asDouble() / r.asDouble());
        }
        long long li = l.asInt(), ri = r.asInt();
        if (ri == 0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
        return Value::mkInt(li / ri);
    }
    if (op == "%") {
        if (r.asInt() == 0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
        return Value::mkInt(l.asInt() % r.asInt());
    }
    if (op == "&") return Value::mkInt(l.asInt() & r.asInt());
    if (op == "|") return Value::mkInt(l.asInt() | r.asInt());
    if (op == "^") return Value::mkInt(l.asInt() ^ r.asInt());
    if (op == "<<") return Value::mkInt(l.asInt() << r.asInt());
    if (op == ">>") return Value::mkInt(l.asInt() >> r.asInt());
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
        int cmp = 0;
        if (l.kind == ValKind::STR_V || r.kind == ValKind::STR_V) {
            string a = l.kind == ValKind::STR_V ? l.s : l.show();
            string b = r.kind == ValKind::STR_V ? r.s : r.show();
            cmp = a < b ? -1 : (a > b ? 1 : 0);
        } else if (l.kind == ValKind::BOOL_V && r.kind == ValKind::BOOL_V && (op == "==" || op == "!=")) {
            cmp = l.b == r.b ? 0 : (l.b ? 1 : -1);
        } else {
            double a = l.asDouble(), b = r.asDouble();
            if (fabs(a - b) <= 0.0001) cmp = 0;
            else cmp = a < b ? -1 : 1;
        }
        if (op == "==") return Value::mkBool(cmp == 0);
        if (op == "!=") return Value::mkBool(cmp != 0);
        if (op == "<") return Value::mkBool(cmp < 0);
        if (op == ">") return Value::mkBool(cmp > 0);
        if (op == "<=") return Value::mkBool(cmp <= 0);
        return Value::mkBool(cmp >= 0);
    }
    return Value::mkVoid();
}

Value AssignExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    shared_ptr<Cell> cell = lhs->resolve(rt, sc);
    Value rv = rhs->eval(rt, sc);
    // Determine target declared type if possible
    PrimType targetType = PrimType::INT_T;
    bool gotType = false;
    if (auto vl = dynamic_pointer_cast<VarLValue>(lhs)) {
        auto var = sc->lookup(vl->name);
        if (!var && rt.prog.globals.count(vl->name)) var = rt.prog.globals[vl->name];
        if (var) { targetType = var->type; gotType = true; }
    } else if (auto il = dynamic_pointer_cast<IndexLValue>(lhs)) {
        auto var = sc->lookup(il->name);
        if (!var && rt.prog.globals.count(il->name)) var = rt.prog.globals[il->name];
        if (var) { targetType = var->type; gotType = true; }
    }
    if (op != "=") {
        string bop = op.substr(0, 1);
        BinaryExpr b(bop, make_shared<LiteralExpr>(cell->v, ""), make_shared<LiteralExpr>(rv, ""));
        // evaluate manually
        Value l = cell->v.unwrap();
        Value r = rv.unwrap();
        if (bop == "+" && (l.kind == ValKind::STR_V || r.kind == ValKind::STR_V)) rv = Value::mkStr(l.toStrForConcat() + r.toStrForConcat());
        else if (bop == "+") rv = (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V) ? Value::mkFloat(l.asDouble() + r.asDouble()) : Value::mkInt(l.asInt() + r.asInt());
        else if (bop == "-") rv = (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V) ? Value::mkFloat(l.asDouble() - r.asDouble()) : Value::mkInt(l.asInt() - r.asInt());
        else if (bop == "*") rv = (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V) ? Value::mkFloat(l.asDouble() * r.asDouble()) : Value::mkInt(l.asInt() * r.asInt());
        else if (bop == "/") {
            if (l.kind == ValKind::FLOAT_V || r.kind == ValKind::FLOAT_V) {
                if (r.asDouble() == 0.0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
                rv = Value::mkFloat(l.asDouble() / r.asDouble());
            } else {
                long long li = l.asInt(), ri = r.asInt();
                if (ri == 0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
                rv = Value::mkInt(li / ri);
            }
        }
        else if (bop == "%") {
            if (r.asInt() == 0) throw EvalError(EvalError::RUNTIME, "Runtime error : division by zero!");
            rv = Value::mkInt(l.asInt() % r.asInt());
        }
    }
    Value nv = rv.unwrap();
    if (gotType) nv = rt.coerceTo(nv, targetType);
    cell->v = nv;
    return nv;
}

/* ---------- Parser ---------- */

class Parser {
public:
    vector<Token> toks;
    size_t pos = 0;
    Program& prog;
    bool proj2; // true if syntactic only mode (affects ListAllFunctions maybe, but same parser)
    vector<unordered_set<string>> localScopes;
    string currentFunction;
    int lenientUndef = 0;
    bool inFunction = false;

    Parser(vector<Token> t, Program& p, bool isProj2) : toks(std::move(t)), prog(p), proj2(isProj2) {}

    Token& cur() { return toks[pos]; }
    Token& peekTok(int k = 1) { return toks[min(pos + (size_t)k, toks.size() - 1)]; }
    bool isOp(const string& s) { return cur().type == TokType::OP && cur().text == s; }
    bool isKw(const string& s) { return cur().type == TokType::KW && cur().text == s; }
    bool checkLex() {
        if (cur().type == TokType::LEXERR)
            throw CompileError(CompileError::LEX, "unrecognized token with first char : '" + cur().text + "'", cur().line);
        return true;
    }
    Token advance() {
        checkLex();
        Token t = toks[pos];
        if (pos < toks.size() - 1) pos++;
        return t;
    }
    bool matchOp(const string& s) {
        if (isOp(s)) { pos++; return true; }
        return false;
    }
    void expectOp(const string& s) {
        checkLex();
        if (!isOp(s)) throw unexpected(cur());
        pos++;
    }
    void expectKw(const string& s) {
        checkLex();
        if (!isKw(s)) throw unexpected(cur());
        pos++;
    }
    CompileError unexpected(const Token& t) {
        return CompileError(CompileError::SYNTAX, "unexpected token : '" + t.text + "'", t.line);
    }

    bool isVarDefined(const string& n) {
        if (n == "cin" || n == "cout") return true;
        for (int i = (int)localScopes.size() - 1; i >= 0; i--)
            if (localScopes[i].count(n)) return true;
        return prog.globalInfos.count(n) != 0;
    }
    bool isSystemFunc(const string& n) {
        return n == "Done" || n == "ListAllVariables" || n == "ListAllFunctions" ||
               n == "ListVariable" || n == "ListFunction";
    }
    bool isFuncDefined(const string& n) {
        if (isSystemFunc(n)) return true;
        if (inFunction && n == currentFunction) return true;
        return prog.functions.count(n) != 0;
    }

    PrimType parseTypeSpec() {
        checkLex();
        if (cur().type != TokType::KW) throw unexpected(cur());
        string s = cur().text;
        if (s == "int") { pos++; return PrimType::INT_T; }
        if (s == "float") { pos++; return PrimType::FLOAT_T; }
        if (s == "char") { pos++; return PrimType::CHAR_T; }
        if (s == "bool") { pos++; return PrimType::BOOL_T; }
        if (s == "string") { pos++; return PrimType::STRING_T; }
        throw unexpected(cur());
    }
    int parseConstInt() {
        checkLex();
        if (cur().type != TokType::NUM || cur().isFloat) throw unexpected(cur());
        long long v = cur().ival;
        pos++;
        return (int)v;
    }

    /* ---------- Expressions ---------- */

    ExprPtr parseExpression() {
        vector<ExprPtr> parts;
        parts.push_back(parseBasicExpression());
        while (isOp(",")) {
            pos++;
            parts.push_back(parseBasicExpression());
        }
        if (parts.size() == 1) return parts[0];
        auto c = make_shared<CommaExpr>();
        c->parts = parts;
        return c;
    }

    bool isAssignOp(const Token& t) {
        if (t.type != TokType::OP) return false;
        const string& s = t.text;
        return s == "=" || s == "+=" || s == "-=" || s == "*=" || s == "/=" || s == "%=";
    }

    ExprPtr parseBasicExpression() {
        return parseAssignment();
    }

    ExprPtr parseAssignment() {
        ExprPtr left = parseConditional();
        if (isAssignOp(cur())) {
            shared_ptr<LValue> lv;
            int line = left->tokLine;
            if (auto id = dynamic_pointer_cast<IdentExpr>(left)) {
                lv = make_shared<VarLValue>(id->name, id->line);
            } else if (auto ix = dynamic_pointer_cast<IndexExpr>(left)) {
                lv = make_shared<IndexLValue>(ix->name, ix->index, ix->line);
            }
            if (lv) {
                string op = cur().text;
                pos++;
                ExprPtr rhs = parseAssignment();
                auto ae = make_shared<AssignExpr>(op, lv, rhs);
                ae->tokLine = line;
                return ae;
            }
        }
        return left;
    }

    ExprPtr parseConditional() {
        ExprPtr cond = parseLogicalOr();
        if (isOp("?")) {
            checkLex();
            pos++;
            ExprPtr a = parseAssignment();
            expectOp(":");
            ExprPtr b = parseAssignment();
            auto t = make_shared<TernaryExpr>(cond, a, b);
            t->tokLine = cond->tokLine;
            return t;
        }
        return cond;
    }

    ExprPtr parseLogicalOr() {
        ExprPtr left = parseLogicalAnd();
        while (true) {
            checkLex();
            if (isOp("||")) {
                pos++;
                ExprPtr right = parseLogicalAnd();
                left = make_shared<BinaryExpr>("||", left, right);
            } else break;
        }
        return left;
    }

    ExprPtr parseLogicalAnd() {
        ExprPtr left = parseBitOr();
        while (true) {
            checkLex();
            if (isOp("&&")) {
                pos++;
                ExprPtr right = parseBitOr();
                left = make_shared<BinaryExpr>("&&", left, right);
            } else break;
        }
        return left;
    }

    ExprPtr parseBitOr() {
        ExprPtr left = parseBitXor();
        while (true) {
            checkLex();
            if (isOp("|")) {
                pos++;
                left = make_shared<BinaryExpr>("|", left, parseBitXor());
            } else break;
        }
        return left;
    }

    ExprPtr parseBitXor() {
        ExprPtr left = parseBitAnd();
        while (true) {
            checkLex();
            if (isOp("^")) {
                pos++;
                left = make_shared<BinaryExpr>("^", left, parseBitAnd());
            } else break;
        }
        return left;
    }

    ExprPtr parseBitAnd() {
        ExprPtr left = parseEquality();
        while (true) {
            checkLex();
            if (isOp("&")) {
                pos++;
                left = make_shared<BinaryExpr>("&", left, parseEquality());
            } else break;
        }
        return left;
    }

    ExprPtr parseEquality() {
        ExprPtr left = parseRelational();
        while (true) {
            checkLex();
            if (isOp("==") || isOp("!=")) {
                string op = cur().text;
                pos++;
                left = make_shared<BinaryExpr>(op, left, parseRelational());
            } else break;
        }
        return left;
    }

    ExprPtr parseRelational() {
        ExprPtr left = parseShift();
        while (true) {
            checkLex();
            if (isOp("<") || isOp(">") || isOp("<=") || isOp(">=")) {
                string op = cur().text;
                pos++;
                left = make_shared<BinaryExpr>(op, left, parseShift());
            } else break;
        }
        return left;
    }

    ExprPtr parseShift() {
        ExprPtr left = parseAdditive();
        while (true) {
            checkLex();
            if (isOp("<<") || isOp(">>")) {
                string op = cur().text;
                pos++;
                left = make_shared<BinaryExpr>(op, left, parseAdditive());
            } else break;
        }
        return left;
    }

    ExprPtr parseAdditive() {
        ExprPtr left = parseMultiplicative();
        while (true) {
            checkLex();
            if (isOp("+") || isOp("-")) {
                string op = cur().text;
                pos++;
                left = make_shared<BinaryExpr>(op, left, parseMultiplicative());
            } else break;
        }
        return left;
    }

    ExprPtr parseMultiplicative() {
        ExprPtr left = parseUnary();
        while (true) {
            checkLex();
            if (isOp("*") || isOp("/") || isOp("%")) {
                string op = cur().text;
                pos++;
                left = make_shared<BinaryExpr>(op, left, parseUnary());
            } else break;
        }
        return left;
    }

    ExprPtr parseUnary() {
        checkLex();
        if (isOp("+") || isOp("-") || isOp("!")) {
            vector<string> signs;
            while (isOp("+") || isOp("-") || isOp("!")) {
                signs.push_back(cur().text);
                pos++;
                checkLex();
            }
            ExprPtr e = parsePrimary(false);
            for (int i = (int)signs.size() - 1; i >= 0; i--) {
                auto u = make_shared<UnaryExpr>(signs[i], e);
                u->tokLine = e->tokLine;
                e = u;
            }
            return e;
        }
        if (isOp("++") || isOp("--")) {
            string op = cur().text;
            pos++;
            checkLex();
            if (cur().type != TokType::ID) throw unexpected(cur());
            Token id = advance();
            if (!isVarDefined(id.text))
                throw CompileError(CompileError::UNDEF, "undefined identifier : '" + id.text + "'", id.line);
            ExprPtr idx;
            bool hasIndex = false;
            if (matchOp("[")) { idx = parseExpression(); expectOp("]"); hasIndex = true; }
            ExprPtr tgt;
            if (hasIndex) tgt = make_shared<IndexExpr>(id.text, idx, id.line);
            else tgt = make_shared<IdentExpr>(id.text, id.line);
            auto e = make_shared<IncDecExpr>(op, tgt, true);
            e->tokLine = id.line;
            return e;
        }
        return parsePrimary(true);
    }

    ExprPtr parsePrimary(bool allowPostfix = true) {
        checkLex();
        if (cur().type == TokType::ID) {
            Token id = advance();
            if (isOp("(")) {
                if (!isFuncDefined(id.text))
                    throw CompileError(CompileError::UNDEF, "undefined identifier : '" + id.text + "'", id.line);
                pos++;
                vector<ExprPtr> args;
                if (!isOp(")")) {
                    args.push_back(parseBasicExpression());
                    while (matchOp(",")) args.push_back(parseBasicExpression());
                }
                expectOp(")");
                auto call = make_shared<CallExpr>(id.text, args, id.line);
                if (isOp("++") || isOp("--")) {
                    // postfix on call not legal in OurC grammar; leave as unexpected
                }
                return call;
            }
            if (!isVarDefined(id.text))
                throw CompileError(CompileError::UNDEF, "undefined identifier : '" + id.text + "'", id.line);
            bool hasIndex = false;
            ExprPtr idxExpr;
            if (matchOp("[")) {
                idxExpr = parseExpression();
                expectOp("]");
                hasIndex = true;
            }
            ExprPtr e;
            if (hasIndex) e = make_shared<IndexExpr>(id.text, idxExpr, id.line);
            else e = make_shared<IdentExpr>(id.text, id.line);
            if (allowPostfix && (isOp("++") || isOp("--"))) {
                string op = cur().text;
                pos++;
                auto inc = make_shared<IncDecExpr>(op, e, false);
                inc->tokLine = id.line;
                return inc;
            }
            return e;
        }
        if (cur().type == TokType::NUM || cur().type == TokType::BOOL_CONST ||
            cur().type == TokType::STR || cur().type == TokType::CHAR) {
            return parseConstant();
        }
        if (isOp("(")) {
            pos++;
            auto e = parseExpression();
            expectOp(")");
            return make_shared<ParenExpr>(e);
        }
        throw unexpected(cur());
    }

    ExprPtr parseConstant() {
        checkLex();
        Token t = cur();
        if (t.type == TokType::NUM) {
            pos++;
            if (t.isFloat) return make_shared<LiteralExpr>(Value::mkFloat(t.dval), t.text);
            return make_shared<LiteralExpr>(Value::mkInt(t.ival), t.text);
        }
        if (t.type == TokType::BOOL_CONST) {
            pos++;
            return make_shared<LiteralExpr>(Value::mkBool(t.text == "true"), t.text);
        }
        if (t.type == TokType::STR) {
            pos++;
            return make_shared<LiteralExpr>(Value::mkStr(t.sval), t.text);
        }
        if (t.type == TokType::CHAR) {
            pos++;
            return make_shared<LiteralExpr>(Value::mkChar(t.sval.empty() ? 0 : t.sval[0]), t.text);
        }
        throw unexpected(t);
    }
    /* ---------- Statements ---------- */

    bool startsDeclaration() {
        return cur().type == TokType::KW &&
               (cur().text == "int" || cur().text == "float" || cur().text == "char" ||
                cur().text == "bool" || cur().text == "string");
    }

    DeclStmt* parseLocalDeclaration() {
        auto d = new DeclStmt();
        d->type = parseTypeSpec();
        checkLex();
        if (cur().type != TokType::ID) throw unexpected(cur());
        while (true) {
            checkLex();
            if (cur().type != TokType::ID) throw unexpected(cur());
            VarDeclInfo vi;
            vi.type = d->type;
            vi.name = cur().text;
            pos++;
            if (matchOp("[")) {
                vi.isArray = true;
                vi.arraySize = parseConstInt();
                expectOp("]");
            }
            d->decls.push_back(vi);
            if (matchOp(",")) continue;
            break;
        }
        expectOp(";");
        if (!localScopes.empty()) {
            for (auto& vi : d->decls) localScopes.back().insert(vi.name);
        }
        return d;
    }

    StmtPtr parseCompound() {
        expectOp("{");
        localScopes.push_back(unordered_set<string>());
        auto c = make_shared<CompoundStmt>();
        try {
            while (true) {
                checkLex();
                if (isOp("}")) { pos++; break; }
                if (cur().type == TokType::EOF_T) throw unexpected(cur());
                if (startsDeclaration()) {
                    c->stmts.push_back(shared_ptr<Stmt>(parseLocalDeclaration()));
                } else {
                    c->stmts.push_back(parseStatement());
                }
            }
        } catch (...) {
            localScopes.pop_back();
            throw;
        }
        localScopes.pop_back();
        return c;
    }

    StmtPtr parseStatement() {
        checkLex();
        if (isOp(";")) {
            pos++;
            return make_shared<NullStmt>();
        }
        if (isOp("{")) return parseCompound();
        if (isKw("return")) {
            pos++;
            ExprPtr e;
            if (!isOp(";")) e = parseExpression();
            expectOp(";");
            return make_shared<ReturnStmt>(e);
        }
        if (isKw("if")) {
            pos++;
            expectOp("(");
            auto cond = parseExpression();
            expectOp(")");
            auto thenS = parseStatement();
            StmtPtr elseS;
            if (isKw("else")) {
                pos++;
                elseS = parseStatement();
            }
            auto s = make_shared<IfStmt>();
            s->cond = cond; s->thenStmt = thenS; s->elseStmt = elseS;
            return s;
        }
        if (isKw("while")) {
            pos++;
            expectOp("(");
            auto cond = parseExpression();
            expectOp(")");
            auto body = parseStatement();
            auto s = make_shared<WhileStmt>();
            s->cond = cond; s->body = body;
            return s;
        }
        if (isKw("do")) {
            pos++;
            auto body = parseStatement();
            expectKw("while");
            expectOp("(");
            auto cond = parseExpression();
            expectOp(")");
            expectOp(";");
            auto s = make_shared<DoWhileStmt>();
            s->body = body; s->cond = cond;
            return s;
        }
        auto e = parseExpression();
        expectOp(";");
        return make_shared<ExprStmt>(e);
    }

    /* ---------- Top-level definitions ---------- */

    struct Item {
        enum Kind { NONE, VARS, FUNC, STMT } kind = NONE;
        vector<VarDeclInfo> vars;
        shared_ptr<FunctionDef> func;
        StmtPtr stmt;
    };

    shared_ptr<FunctionDef> parseFunctionDef(PrimType retType, Token nameTok) {
        auto f = make_shared<FunctionDef>();
        f->retType = retType;
        f->name = nameTok.text;
        expectOp("(");
        vector<Param> params;
        checkLex();
        if (isKw("void") && peekTok().type == TokType::OP && peekTok().text == ")") {
            pos++;
            f->explicitVoidParam = true;
        } else if (!isOp(")")) {
            while (true) {
                checkLex();
                if (cur().type != TokType::KW) throw unexpected(cur());
                Param p;
                p.type = parseTypeSpec();
                if (matchOp("&")) p.byRef = true;
                checkLex();
                if (cur().type != TokType::ID) throw unexpected(cur());
                p.name = cur().text; pos++;
                if (matchOp("[")) {
                    p.isArray = true;
                    p.arraySize = parseConstInt();
                    expectOp("]");
                }
                params.push_back(p);
                if (matchOp(",")) continue;
                break;
            }
        }
        expectOp(")");
        f->params = params;
        string oldFunc = currentFunction;
        bool oldIn = inFunction;
        currentFunction = f->name;
        inFunction = true;
        localScopes.push_back(unordered_set<string>());
        for (auto& p : params) localScopes.back().insert(p.name);
        try {
            checkLex();
            if (!isOp("{")) throw unexpected(cur());
            f->body = parseCompound();
        } catch (...) {
            localScopes.pop_back();
            currentFunction = oldFunc;
            inFunction = oldIn;
            throw;
        }
        localScopes.pop_back();
        currentFunction = oldFunc;
        inFunction = oldIn;
        return f;
    }

    Item parseItem() {
        Item it;
        checkLex();
        if (cur().type == TokType::EOF_T) return it;
        if (cur().type == TokType::KW &&
            (cur().text == "int" || cur().text == "float" || cur().text == "char" ||
             cur().text == "bool" || cur().text == "string" || cur().text == "void")) {
            bool isVoid = cur().text == "void";
            PrimType t;
            if (isVoid) { pos++; t = PrimType::VOID_T; }
            else t = parseTypeSpec();
            checkLex();
            if (cur().type != TokType::ID) throw unexpected(cur());
            Token nameTok = advance();
            if (isOp("(")) {
                if (isVoid) {
                    it.kind = Item::FUNC;
                    it.func = parseFunctionDef(PrimType::VOID_T, nameTok);
                    return it;
                }
                it.kind = Item::FUNC;
                it.func = parseFunctionDef(t, nameTok);
                return it;
            }
            if (isVoid) throw unexpected(cur());
            it.kind = Item::VARS;
            VarDeclInfo first;
            first.type = t; first.name = nameTok.text;
            if (matchOp("[")) {
                first.isArray = true;
                first.arraySize = parseConstInt();
                expectOp("]");
            }
            it.vars.push_back(first);
            while (matchOp(",")) {
                checkLex();
                if (cur().type != TokType::ID) throw unexpected(cur());
                VarDeclInfo vi;
                vi.type = t; vi.name = cur().text; pos++;
                if (matchOp("[")) {
                    vi.isArray = true;
                    vi.arraySize = parseConstInt();
                    expectOp("]");
                }
                it.vars.push_back(vi);
            }
            expectOp(";");
            return it;
        }
        it.kind = Item::STMT;
        it.stmt = parseStatement();
        return it;
    }

    void skipErrorLine(int lineNo) {
        while (pos < toks.size() && toks[pos].type != TokType::EOF_T && toks[pos].line == lineNo) pos++;
    }

    void resetAfterError() {
        localScopes.clear();
        currentFunction.clear();
        inFunction = false;
        lenientUndef = 0;
    }

    bool atEof() { return cur().type == TokType::EOF_T; }
};

/* ---------- Stmt implementations ---------- */

void ReturnStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    Value v = expr ? expr->eval(rt, sc) : Value::mkVoid();
    throw ReturnSignal(v);
}

void DeclStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    for (auto& vi : decls) {
        auto var = rt.createVar(vi.type, vi.isArray, vi.arraySize);
        sc->define(vi.name, var);
    }
}

void CompoundStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    auto child = make_shared<Scope>(sc);
    for (auto& s : stmts) s->exec(rt, child);
}

void CompoundStmt::pretty(vector<string>& lines, int indent) {
    lines.push_back(string(indent * 2, ' ') + "{");
    for (auto& s : stmts) s->pretty(lines, indent + 1);
    lines.push_back(string(indent * 2, ' ') + "}");
}

void IfStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    Value cv = cond->eval(rt, sc).unwrap();
    if (cv.truthy()) thenStmt->exec(rt, sc);
    else if (elseStmt) elseStmt->exec(rt, sc);
}

void IfStmt::pretty(vector<string>& lines, int indent) {
    string pad(indent * 2, ' ');
    vector<string> ts;
    cond->getTokens(ts);
    string condStr = Pretty::joinTokens(ts);
    string header = pad + "if ( " + condStr + " )";
    auto thenComp = dynamic_pointer_cast<CompoundStmt>(thenStmt);
    if (thenComp) {
        lines.push_back(header + " {");
        for (auto& s : thenComp->stmts) s->pretty(lines, indent + 1);
        if (elseStmt) {
            auto elseComp = dynamic_pointer_cast<CompoundStmt>(elseStmt);
            if (elseComp) {
                lines.push_back(pad + "} else {");
                for (auto& s : elseComp->stmts) s->pretty(lines, indent + 1);
                lines.push_back(pad + "}");
            } else {
                lines.push_back(pad + "} else");
                elseStmt->pretty(lines, indent + 1);
            }
        } else {
            lines.push_back(pad + "}");
        }
    } else {
        lines.push_back(header);
        thenStmt->pretty(lines, indent + 1);
        if (elseStmt) {
            auto elseComp = dynamic_pointer_cast<CompoundStmt>(elseStmt);
            if (elseComp) {
                lines.push_back(pad + "else {");
                for (auto& s : elseComp->stmts) s->pretty(lines, indent + 1);
                lines.push_back(pad + "}");
            } else {
                lines.push_back(pad + "else");
                elseStmt->pretty(lines, indent + 1);
            }
        }
    }
}

void WhileStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    while (true) {
        Value cv = cond->eval(rt, sc).unwrap();
        if (!cv.truthy()) break;
        body->exec(rt, sc);
    }
}

void WhileStmt::pretty(vector<string>& lines, int indent) {
    string pad(indent * 2, ' ');
    vector<string> ts;
    cond->getTokens(ts);
    string header = pad + "while ( " + Pretty::joinTokens(ts) + " )";
    auto comp = dynamic_pointer_cast<CompoundStmt>(body);
    if (comp) {
        lines.push_back(header + " {");
        for (auto& s : comp->stmts) s->pretty(lines, indent + 1);
        lines.push_back(pad + "}");
    } else {
        lines.push_back(header);
        body->pretty(lines, indent + 1);
    }
}

void DoWhileStmt::exec(Runtime& rt, shared_ptr<Scope> sc) {
    do {
        body->exec(rt, sc);
        Value cv = cond->eval(rt, sc).unwrap();
        if (!cv.truthy()) break;
    } while (true);
}

void DoWhileStmt::pretty(vector<string>& lines, int indent) {
    string pad(indent * 2, ' ');
    vector<string> ts;
    cond->getTokens(ts);
    string condStr = Pretty::joinTokens(ts);
    auto comp = dynamic_pointer_cast<CompoundStmt>(body);
    if (comp) {
        lines.push_back(pad + "do {");
        for (auto& s : comp->stmts) s->pretty(lines, indent + 1);
        lines.push_back(pad + "} while ( " + condStr + " ) ;");
    } else {
        lines.push_back(pad + "do");
        body->pretty(lines, indent + 1);
        lines.push_back(pad + "while ( " + condStr + " ) ;");
    }
}

string FunctionDef::prettyFunction(bool proj2Style) {
    vector<string> lines;
    vector<string> htoks = signatureTokens();
    if (explicitVoidParam) htoks.insert(htoks.end() - 1, "void");
    string head = Pretty::joinTokens(htoks);
    if (proj2Style) {
        lines.push_back(head + " {");
    } else {
        lines.push_back(head);
        lines.push_back("{");
    }
    if (auto comp = dynamic_pointer_cast<CompoundStmt>(body)) {
        for (auto& s : comp->stmts) s->pretty(lines, 1);
    } else if (body) {
        body->pretty(lines, 1);
    }
    lines.push_back("}");
    string out;
    for (size_t i = 0; i < lines.size(); i++) {
        if (i) out += "\n";
        out += lines[i];
    }
    return out;
}

/* ---------- Runtime implementation ---------- */

void Runtime::printValue(const Value& vin) {
    Value v = vin.unwrap();
    if (v.kind == ValKind::STR_V) cout << v.s;
    else if (v.kind == ValKind::CHAR_V) cout << v.c;
    else if (v.kind == ValKind::BOOL_V) cout << (v.b ? "true" : "false");
    else if (v.kind == ValKind::INT_V) cout << v.i;
    else if (v.kind == ValKind::FLOAT_V) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%.3f", v.d);
        cout << buf;
    }
}

Value Runtime::callFunction(const string& name, vector<Value>& argVals, shared_ptr<Scope> callerScope, int line) {
    auto it = prog.functions.find(name);
    if (it == prog.functions.end()) {
        throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
    }
    shared_ptr<FunctionDef> f = it->second;
    auto fscope = make_shared<Scope>(globalScope);
    // Bind params
    size_t argc = min(argVals.size(), f->params.size());
    for (size_t i = 0; i < f->params.size(); i++) {
        const Param& p = f->params[i];
        if (i >= argVals.size()) {
            if (p.isArray) {
                fscope->define(p.name, createVar(p.type, true, p.arraySize));
            } else {
                auto v = createVar(p.type, false, 0);
                fscope->define(p.name, v);
            }
            continue;
        }
        if (p.isArray) {
            Value av = argVals[i].unwrap();
            if (av.kind == ValKind::ARRAY_V && av.arr) {
                fscope->define(p.name, av.arr);
            } else {
                fscope->define(p.name, createVar(p.type, true, p.arraySize));
            }
        } else if (p.byRef) {
            // Need reference to caller lvalue cell. We couldn't pass Cell through Value; handle in CallExpr specially.
            // Placeholder: create var; CallExpr handles byRef binding via extra info.
            auto v = createVar(p.type, false, 0);
            v->cell->v = coerceTo(argVals[i], p.type);
            fscope->define(p.name, v);
        } else {
            auto v = createVar(p.type, false, 0);
            v->cell->v = coerceTo(argVals[i], p.type);
            fscope->define(p.name, v);
        }
    }
    try {
        f->body->exec(*this, fscope);
    } catch (ReturnSignal& rs) {
        return rs.v;
    }
    return Value::mkVoid();
}

Value CallExpr::eval(Runtime& rt, shared_ptr<Scope> sc) {
    if (name == "Done") {
        rt.exited = true;
        cout << "Our-C exited ...\n";
        return Value::mkVoid();
    }
    if (name == "ListAllVariables") {
        vector<string> names;
        for (auto& p : rt.prog.globalInfos) names.push_back(p.first);
        sort(names.begin(), names.end());
        for (auto& n : names) cout << n << "\n";
        return Value::mkVoid();
    }
    if (name == "ListAllFunctions") {
        vector<string> names;
        for (auto& p : rt.prog.functions) names.push_back(p.first);
        sort(names.begin(), names.end());
        for (auto& n : names) {
            if (rt.evalMode) {
                auto& f = rt.prog.functions[n];
                vector<string> ptoks;
                for (size_t i = 0; i < f->params.size(); i++) {
                    if (i) ptoks.push_back(",");
                    ptoks.push_back(FunctionDef::typeName(f->params[i].type));
                    if (f->params[i].byRef) ptoks.push_back("&");
                    ptoks.push_back(f->params[i].name);
                    if (f->params[i].isArray) {
                        ptoks.push_back("[");
                        ptoks.push_back(to_string(f->params[i].arraySize));
                        ptoks.push_back("]");
                    }
                }
                cout << n << "(" << Pretty::joinTokens(ptoks) << ")\n";
            } else {
                cout << n << "()\n";
            }
        }
        return Value::mkVoid();
    }
    if (name == "ListVariable") {
        if (!args.empty()) {
            Value v = args[0]->eval(rt, sc).unwrap();
            string vn = v.kind == ValKind::STR_V ? v.s : v.show();
            auto it = rt.prog.globalInfos.find(vn);
            if (it != rt.prog.globalInfos.end()) cout << it->second.prettyStr() << "\n";
        }
        return Value::mkVoid();
    }
    if (name == "ListFunction") {
        if (!args.empty()) {
            Value v = args[0]->eval(rt, sc).unwrap();
            string fn = v.kind == ValKind::STR_V ? v.s : v.show();
            auto it = rt.prog.functions.find(fn);
            if (it != rt.prog.functions.end()) cout << it->second->prettyFunction(!rt.evalMode) << "\n";
        }
        return Value::mkVoid();
    }
    // Handle by-ref params: resolve lvalue cells for args
    auto fit = rt.prog.functions.find(name);
    if (fit != rt.prog.functions.end()) {
        auto f = fit->second;
        // Evaluate args normally first, but for byRef we need cells. We'll evaluate in order and save cells.
        vector<Value> vals;
        vector<shared_ptr<Cell>> refCells;
        for (size_t i = 0; i < args.size(); i++) {
            bool needRef = i < f->params.size() && f->params[i].byRef;
            if (needRef) {
                shared_ptr<Cell> cell;
                if (auto id = dynamic_pointer_cast<IdentExpr>(args[i])) {
                    cell = VarLValue(id->name, id->line).resolve(rt, sc);
                } else if (auto ix = dynamic_pointer_cast<IndexExpr>(args[i])) {
                    cell = IndexLValue(ix->name, ix->index, ix->line).resolve(rt, sc);
                }
                if (cell) {
                    refCells.push_back(cell);
                    vals.push_back(cell->v);
                    continue;
                }
            }
            refCells.push_back(nullptr);
            vals.push_back(args[i]->eval(rt, sc));
        }
        auto fscope = make_shared<Scope>(rt.globalScope);
        for (size_t i = 0; i < f->params.size(); i++) {
            const Param& p = f->params[i];
            if (i >= vals.size()) {
                if (p.isArray) fscope->define(p.name, rt.createVar(p.type, true, p.arraySize));
                else fscope->define(p.name, rt.createVar(p.type, false, 0));
                continue;
            }
            if (p.isArray) {
                Value av = vals[i].unwrap();
                if (av.kind == ValKind::ARRAY_V && av.arr) fscope->define(p.name, av.arr);
                else fscope->define(p.name, rt.createVar(p.type, true, p.arraySize));
            } else if (p.byRef && i < refCells.size() && refCells[i]) {
                auto v = make_shared<Var>(p.type);
                v->cell = refCells[i];
                fscope->define(p.name, v);
            } else {
                auto v = rt.createVar(p.type, false, 0);
                v->cell->v = rt.coerceTo(vals[i], p.type);
                fscope->define(p.name, v);
            }
        }
        try {
            f->body->exec(rt, fscope);
        } catch (ReturnSignal& rs) {
            return rs.v;
        }
        return Value::mkVoid();
    }
    throw EvalError(EvalError::UNDEF, "undefined identifier : '" + name + "'", line);
}

/* ---------- Main interpreter loop ---------- */

class Interpreter {
    Program prog;
    Runtime rt;
    unique_ptr<Parser> parser;
    bool isProj2;
    int currentStartLine = 1;

public:
    Interpreter(bool p2) : rt(prog), isProj2(p2) { rt.evalMode = !p2; }

    void commitItem(Parser::Item& it) {
        if (it.kind == Parser::Item::VARS) {
            for (auto& vi : it.vars) {
                bool exists = prog.globalInfos.count(vi.name) != 0;
                cout << (exists ? "New definition of " : "Definition of ") << vi.name << " entered ...\n";
                GlobalVarInfo gi;
                gi.type = vi.type; gi.name = vi.name; gi.isArray = vi.isArray; gi.arraySize = vi.arraySize;
                prog.globalInfos[vi.name] = gi;
                auto var = rt.createVar(vi.type, vi.isArray, vi.arraySize);
                prog.globals[vi.name] = var;
                rt.globalScope->define(vi.name, var);
                if (!exists) prog.globalVarOrder.push_back(vi.name);
            }
        } else if (it.kind == Parser::Item::FUNC) {
            bool exists = prog.functions.count(it.func->name) != 0;
            cout << (exists ? "New definition of " : "Definition of ") << it.func->name << "() entered ...\n";
            prog.functions[it.func->name] = it.func;
        }
    }

    int lastConsumedLine() {
        if (parser->pos == 0) return 0;
        return parser->toks[parser->pos - 1].line;
    }

    int lineAfterSuccess() {
        int lc = lastConsumedLine();
        if (parser->pos < parser->toks.size() && parser->toks[parser->pos].line == lc)
            return lc;
        return lc + 1;
    }

    string normalizeMsg(string m) {
        if (isProj2) return m;
        const string u1 = "unexpected token : ";
        if (m.rfind(u1, 0) == 0) return "unexpected token " + m.substr(u1.size());
        const string u2 = "undefined identifier : ";
        if (m.rfind(u2, 0) == 0) return "undefined identifier " + m.substr(u2.size());
        return m;
    }

    void run() {
        int testNum;
        if (!(cin >> testNum)) return;
        string rest((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
        Lexer lex(rest);
        auto toks = lex.tokenize();
        parser = make_unique<Parser>(toks, prog, isProj2);
        cout << "Our-C running ...\n";
        int nextStartLine = (rest.find('\n') != string::npos) ? 2 : parser->cur().line;
        while (!rt.exited && !parser->atEof()) {
            cout << "> ";
            int startLine = nextStartLine;
            currentStartLine = startLine;
            try {
                if (parser->cur().type == TokType::DIRECTIVE) {
                    Token dt = parser->advance();
                    rt.appendInput(dt.text);
                    cout << "Input-buffer appended ...\n";
                    nextStartLine = lineAfterSuccess();
                    continue;
                }
                auto item = parser->parseItem();
                if (item.kind == Parser::Item::NONE) break;
                if (item.kind == Parser::Item::VARS || item.kind == Parser::Item::FUNC) {
                    commitItem(item);
                    nextStartLine = lineAfterSuccess();
                    continue;
                }
                // Statement
                if (isProj2) {
                    if (auto es = dynamic_pointer_cast<ExprStmt>(item.stmt)) {
                        if (auto ce = dynamic_pointer_cast<CallExpr>(es->expr)) {
                            if (ce->name == "Done") {
                                cout << "Our-C exited ...\n";
                                rt.exited = true;
                                nextStartLine = lineAfterSuccess();
                                continue;
                            }
                            if (ce->name == "ListAllVariables" || ce->name == "ListAllFunctions" ||
                                ce->name == "ListVariable" || ce->name == "ListFunction") {
                                ce->eval(rt, rt.globalScope);
                                cout << "Statement executed ...\n";
                                nextStartLine = lineAfterSuccess();
                                continue;
                            }
                        }
                    }
                    cout << "Statement executed ...\n";
                } else {
                    try {
                        item.stmt->exec(rt, rt.globalScope);
                    } catch (ReturnSignal&) {
                    }
                    if (rt.exited) { nextStartLine = lineAfterSuccess(); continue; }
                    cout << "Statement executed ...\n";
                }
                nextStartLine = lineAfterSuccess();
            } catch (CompileError& e) {
                int rel = e.line - startLine + 1;
                cout << "Line " << rel << " : " << normalizeMsg(e.msg) << "\n";
                parser->skipErrorLine(e.line);
                parser->resetAfterError();
                nextStartLine = e.line + 1;
            } catch (EvalError& e) {
                if (e.kind == EvalError::UNDEF) {
                    int rel = e.line - startLine + 1;
                    cout << "Line " << rel << " : " << normalizeMsg(e.msg) << "\n";
                } else {
                    cout << normalizeMsg(e.msg) << "\n";
                }
                if (!isProj2) cout << "Statement executed ...\n";
                nextStartLine = lineAfterSuccess();
            }
        }
    }
};

#endif

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
#if PROJECT == 1
    P1Interpreter interp;
    interp.run();
#else
    Interpreter interp(PROJECT == 2);
    interp.run();
#endif
    return 0;
}
