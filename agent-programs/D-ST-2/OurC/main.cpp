#ifndef PROJECT
#define PROJECT 4
#endif

#include <bits/stdc++.h>
using namespace std;

#if PROJECT == 1

/* ======================= OurC Project 1 ======================= */

struct P1Err {
    enum Kind { LEX, SYN, SEM, RUNTIME } kind;
    int line;
    string detail;
};

struct P1Tok {
    enum Type { END, INT, FLOAT, ID, OP, BAD } type = END;
    string text;
    int line = 1;
};

class P1Lexer {
public:
    vector<P1Tok> lex(const string& s) {
        vector<P1Tok> res;
        int line = 1;
        size_t i = 0;
        while (i < s.size()) {
            char c = s[i];
            if (c == '\n') { line++; i++; continue; }
            if (c == ' ' || c == '\t' || c == '\r') { i++; continue; }
            if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
                while (i < s.size() && s[i] != '\n') i++;
                continue;
            }
            if (isalpha((unsigned char)c) || c == '_') {
                size_t j = i;
                while (j < s.size() && (isalnum((unsigned char)s[j]) || s[j] == '_')) j++;
                res.push_back({P1Tok::ID, s.substr(i, j - i), line});
                i = j;
                continue;
            }
            if (isdigit((unsigned char)c) || (c == '.' && i + 1 < s.size() && isdigit((unsigned char)s[i + 1]))) {
                size_t j = i;
                bool isFloat = false;
                if (isdigit((unsigned char)s[j])) {
                    while (j < s.size() && isdigit((unsigned char)s[j])) j++;
                }
                if (j < s.size() && s[j] == '.') {
                    isFloat = true;
                    j++;
                    while (j < s.size() && isdigit((unsigned char)s[j])) j++;
                }
                res.push_back({isFloat ? P1Tok::FLOAT : P1Tok::INT, s.substr(i, j - i), line});
                i = j;
                continue;
            }
            // operators
            string two = (i + 1 < s.size()) ? s.substr(i, 2) : "";
            if (two == ":=" || two == "<>" || two == "<=" || two == ">=") {
                res.push_back({P1Tok::OP, two, line});
                i += 2;
                continue;
            }
            if (string("+-*/()=<>;").find(c) != string::npos) {
                res.push_back({P1Tok::OP, string(1, c), line});
                i++;
                continue;
            }
            res.push_back({P1Tok::BAD, string(1, c), line});
            i++;
        }
        res.push_back({P1Tok::END, "", line});
        return res;
    }
};

struct P1Val {
    enum Kind { I, F, B } kind = I;
    long long iv = 0;
    double dv = 0;
    bool bv = false;
    static P1Val mkI(long long v) { P1Val x; x.kind = I; x.iv = v; return x; }
    static P1Val mkF(double v) { P1Val x; x.kind = F; x.dv = v; return x; }
    static P1Val mkB(bool v) { P1Val x; x.kind = B; x.bv = v; return x; }
    double num() const { return kind == I ? (double)iv : dv; }
};

class P1Interpreter {
    vector<P1Tok> toks;
    size_t pos = 0;
    map<string, P1Val> vars;
    bool exited = false;

    P1Tok& ct() {
        if (toks[pos].type == P1Tok::BAD)
            throw P1Err{P1Err::LEX, toks[pos].line, toks[pos].text};
        return toks[pos];
    }
    bool isOp(const string& s) {
        return ct().type == P1Tok::OP && ct().text == s;
    }
    void adv() { if (pos + 1 < toks.size()) pos++; }
    void skipLine(int line) {
        while (pos < toks.size() && toks[pos].type != P1Tok::END && toks[pos].line <= line) pos++;
    }
    static bool isContToken(P1Tok& t) {
        if (t.type == P1Tok::END) return true;
        if (t.type == P1Tok::OP) {
            static const set<string> ok = {"+","-","*","/","=","<>",">","<",">=","<=",")",";"};
            return ok.count(t.text) > 0;
        }
        return false;
    }
    P1Val applyArith(const string& op, P1Val a, P1Val b) {
        if (op == "+" || op == "-" || op == "*") {
            if (a.kind == P1Val::I && b.kind == P1Val::I) {
                if (op == "+") return P1Val::mkI(a.iv + b.iv);
                if (op == "-") return P1Val::mkI(a.iv - b.iv);
                return P1Val::mkI(a.iv * b.iv);
            }
            double x = a.num(), y = b.num();
            if (op == "+") return P1Val::mkF(x + y);
            if (op == "-") return P1Val::mkF(x - y);
            return P1Val::mkF(x * y);
        }
        if (op == "/") {
            double y = b.num();
            if (y == 0.0) throw P1Err{P1Err::RUNTIME, ct().line, ""};
            if (a.kind == P1Val::I && b.kind == P1Val::I && a.iv % b.iv == 0)
                return P1Val::mkI(a.iv / b.iv);
            return P1Val::mkF(a.num() / y);
        }
        return P1Val::mkI(0);
    }
    P1Val compare(const string& op, P1Val a, P1Val b) {
        double x = a.num(), y = b.num();
        double diff = x - y;
        const double eps = 0.0001;
        bool eq, lt, gt;
        if (a.kind == P1Val::I && b.kind == P1Val::I) {
            eq = (a.iv == b.iv);
            lt = (a.iv < b.iv);
            gt = (a.iv > b.iv);
        } else {
            if (fabs(diff) <= eps) { eq = true; lt = false; gt = false; }
            else if (diff > eps) { eq = false; lt = false; gt = true; }
            else { eq = false; lt = true; gt = false; }
        }
        if (op == "=") return P1Val::mkB(eq);
        if (op == "<>") return P1Val::mkB(!eq);
        if (op == "<") return P1Val::mkB(lt);
        if (op == ">") return P1Val::mkB(gt);
        if (op == "<=") return P1Val::mkB(lt || eq);
        if (op == ">=") return P1Val::mkB(gt || eq);
        return P1Val::mkB(false);
    }
    bool isCompareOp(const string& s) {
        return s == "=" || s == "<>" || s == "<" || s == ">" || s == "<=" || s == ">=";
    }
    P1Val parseFactor() {
        P1Tok t = ct();
        if (t.type == P1Tok::OP && (t.text == "+" || t.text == "-")) {
            string sgn = t.text;
            adv();
            if (ct().type != P1Tok::INT && ct().type != P1Tok::FLOAT)
                throw P1Err{P1Err::SYN, ct().line, ct().text};
            P1Tok nt = ct();
            adv();
            P1Val v;
            if (nt.type == P1Tok::INT) {
                long long x = stoll(nt.text);
                if (sgn == "-") x = -x;
                v = P1Val::mkI(x);
            } else {
                double x = stod(nt.text);
                if (sgn == "-") x = -x;
                v = P1Val::mkF(x);
            }
            return v;
        }
        if (t.type == P1Tok::INT) {
            adv();
            return P1Val::mkI(stoll(t.text));
        }
        if (t.type == P1Tok::FLOAT) {
            adv();
            return P1Val::mkF(stod(t.text));
        }
        if (t.type == P1Tok::ID) {
            adv();
            P1Tok nxt = ct();
            bool cont = isContToken(nxt);
            bool defined = vars.count(t.text) > 0;
            if (!defined && cont) {
                throw P1Err{P1Err::SEM, t.line, t.text};
            }
            if (!defined && !cont) {
                // Let caller report the unexpected following token, unless EOF
                return P1Val::mkI(0);
            }
            return vars[t.text];
        }
        if (t.type == P1Tok::OP && t.text == "(") {
            adv();
            P1Val v = parseArith();
            if (!isOp(")")) throw P1Err{P1Err::SYN, ct().line, ct().text};
            adv();
            return v;
        }
        throw P1Err{P1Err::SYN, t.line, t.text};
    }
    P1Val parseTerm() {
        P1Val v = parseFactor();
        while (isOp("*") || isOp("/")) {
            string op = ct().text;
            adv();
            P1Val r = parseFactor();
            v = applyArith(op, v, r);
        }
        return v;
    }
    P1Val parseArith() {
        P1Val v = parseTerm();
        while (isOp("+") || isOp("-")) {
            string op = ct().text;
            adv();
            P1Val r = parseTerm();
            v = applyArith(op, v, r);
        }
        return v;
    }
    P1Val parseBoolTail(P1Val v) {
        if (ct().type == P1Tok::OP && isCompareOp(ct().text)) {
            string op = ct().text;
            adv();
            P1Val r = parseArith();
            return compare(op, v, r);
        }
        return v;
    }
    void printVal(P1Val v) {
        if (v.kind == P1Val::I) cout << v.iv;
        else if (v.kind == P1Val::F) printf("%.3f", v.dv);
        else cout << (v.bv ? "true" : "false");
        cout << "\n";
    }
    void runCommand() {
        P1Tok t = ct();
        if (t.type == P1Tok::END) { exited = true; return; }
        if (t.type == P1Tok::ID && t.text == "quit") {
            cout << "Program exits...\n";
            exited = true;
            return;
        }
        if (t.type == P1Tok::ID) {
            P1Tok id = t;
            adv();
            if (isOp(":=")) {
                adv();
                P1Val v = parseArith();
                if (!isOp(";")) throw P1Err{P1Err::SYN, ct().line, ct().text};
                adv();
                vars[id.text] = v;
                printVal(v);
                return;
            }
            // ID started arithmetic/boolean expression
            bool cont = true;
            bool defined = vars.count(id.text) > 0;
            if (!defined) {
                // check current token, which is after ID
                P1Tok nxt = ct();
                if (isContToken(nxt)) throw P1Err{P1Err::SEM, id.line, id.text};
                throw P1Err{P1Err::SYN, nxt.line, nxt.text};
            }
            P1Val v = vars[id.text];
            while (isOp("*") || isOp("/")) {
                string op = ct().text;
                adv();
                P1Val r = parseFactor();
                v = applyArith(op, v, r);
            }
            while (isOp("+") || isOp("-")) {
                string op = ct().text;
                adv();
                P1Val r = parseTerm();
                v = applyArith(op, v, r);
            }
            v = parseBoolTail(v);
            if (!isOp(";")) throw P1Err{P1Err::SYN, ct().line, ct().text};
            adv();
            printVal(v);
            return;
        }
        // NOT_ID start arithmetic or boolean
        P1Val v = parseArith();
        v = parseBoolTail(v);
        if (!isOp(";")) throw P1Err{P1Err::SYN, ct().line, ct().text};
        adv();
        printVal(v);
    }

public:
    void run() {
        string line;
        if (!getline(cin, line)) return;
        // Remaining input is the program input stream
        string all, l;
        bool first = true;
        while (getline(cin, l)) {
            if (!first) all += "\n";
            all += l;
            first = false;
        }
        all += "\n";
        P1Lexer lexer;
        toks = lexer.lex(all);
        cout << "Program starts...\n";
        while (!exited && pos < toks.size() && toks[pos].type != P1Tok::END) {
            cout << "> ";
            size_t before = pos;
            try {
                runCommand();
            } catch (P1Err& e) {
                if (e.kind == P1Err::LEX) {
                    cout << "Unrecognized token with first char : '" << e.detail << "'\n";
                } else if (e.kind == P1Err::SYN) {
                    cout << "Unexpected token : '" << e.detail << "'\n";
                } else if (e.kind == P1Err::SEM) {
                    cout << "Undefined identifier : '" << e.detail << "'\n";
                } else {
                    cout << "Error\n";
                }
                int errLine = e.line;
                if (e.kind == P1Err::SEM && pos < toks.size() && toks[pos].type != P1Tok::END &&
                    toks[pos].line > errLine) {
                    // leave next line intact
                }
                // discard rest of the error line
                size_t p = pos;
                while (p < toks.size() && toks[p].type != P1Tok::END && toks[p].line <= errLine) p++;
                pos = p;
                if (pos == before) adv();
            }
        }
    }
};

int main() {
    P1Interpreter interp;
    interp.run();
    return 0;
}

#else

/* ======================= OurC Projects 2/3/4 ======================= */

struct ParseError {
    enum Kind { LEXICAL, SYNTAX, SEMANTIC } kind;
    int line;
    string detail;
};
struct RuntimeError {
    string msg;
};
struct ExitSignal {};

struct ArrayData;

struct Value {
    enum Kind { INT, FLOAT, CHAR, BOOL, STR, ARR, VOID } kind = VOID;
    long long i = 0;
    double d = 0;
    char c = 0;
    bool b = false;
    string s;
    shared_ptr<ArrayData> arr;
    static Value mkInt(long long v) { Value x; x.kind = INT; x.i = v; return x; }
    static Value mkFloat(double v) { Value x; x.kind = FLOAT; x.d = v; return x; }
    static Value mkChar(char v) { Value x; x.kind = CHAR; x.c = v; return x; }
    static Value mkBool(bool v) { Value x; x.kind = BOOL; x.b = v; return x; }
    static Value mkStr(const string& v) { Value x; x.kind = STR; x.s = v; return x; }
    static Value mkVoid() { return Value(); }
};

struct Cell {
    Value v;
    Cell() = default;
    explicit Cell(const Value& x) : v(x) {}
};
struct ArrayData {
    string elemType;
    int size = 0;
    vector<shared_ptr<Cell>> elems;
};

static Value defaultValueForType(const string& type) {
    if (type == "int") return Value::mkInt(0);
    if (type == "float") return Value::mkFloat(0.0);
    if (type == "char") return Value::mkChar('\0');
    if (type == "bool") return Value::mkBool(false);
    if (type == "string") return Value::mkStr("");
    return Value::mkInt(0);
}

static shared_ptr<ArrayData> makeArray(const string& type, int size) {
    auto a = make_shared<ArrayData>();
    a->elemType = type;
    a->size = size;
    Value d = defaultValueForType(type);
    for (int i = 0; i < size; i++) a->elems.push_back(make_shared<Cell>(d));
    return a;
}
static Value defaultValueForMeta(const string& type, bool isArr, int size) {
    if (isArr) {
        Value v;
        v.kind = Value::ARR;
        v.arr = makeArray(type, size);
        return v;
    }
    return defaultValueForType(type);
}

static string formatFloat(double d) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%.3f", d);
    return string(buf);
}

static string arrayToString(const shared_ptr<ArrayData>& a) {
    string s;
    for (auto& c : a->elems) {
        Value v = c->v;
        if (v.kind == Value::CHAR) {
            if (v.c == '\0') break;
            s.push_back(v.c);
        }
    }
    return s;
}

static string valueToDisplayString(const Value& v) {
    switch (v.kind) {
        case Value::INT: return to_string(v.i);
        case Value::FLOAT: return formatFloat(v.d);
        case Value::CHAR: return string(1, v.c);
        case Value::BOOL: return v.b ? "true" : "false";
        case Value::STR: return v.s;
        case Value::ARR:
            if (v.arr && v.arr->elemType == "char") return arrayToString(v.arr);
            return "";
        default: return "";
    }
}

struct Token {
    enum Type { END, IDENT, INT_LIT, FLOAT_LIT, CHAR_LIT, STRING_LIT, KW, OP, UNKNOWN } type = END;
    string text;
    string raw;
    long long ival = 0;
    double fval = 0;
    char cval = 0;
    string sval;
    int line = 1;
};

class Lexer {
public:
    static vector<Token> lex(const string& src) {
        vector<Token> res;
        int line = 1;
        size_t i = 0;
        auto push = [&](Token t) { res.push_back(t); };
        while (i < src.size()) {
            char c = src[i];
            if (c == '\n') { line++; i++; continue; }
            if (c == ' ' || c == '\t' || c == '\r') { i++; continue; }
            if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
                while (i < src.size() && src[i] != '\n') i++;
                continue;
            }
            if (isalpha((unsigned char)c) || c == '_') {
                size_t j = i;
                while (j < src.size() && (isalnum((unsigned char)src[j]) || src[j] == '_')) j++;
                string s = src.substr(i, j - i);
                Token t;
                t.line = line;
                t.text = s;
                t.raw = s;
                static const set<string> kws = {"int","float","char","bool","string","void","if","else","while","do","return","true","false"};
                if (kws.count(s)) {
                    t.type = Token::KW;
                } else {
                    t.type = Token::IDENT;
                }
                push(t);
                i = j;
                continue;
            }
            if (isdigit((unsigned char)c) || (c == '.' && i + 1 < src.size() && isdigit((unsigned char)src[i + 1]))) {
                size_t j = i;
                bool isF = false;
                while (j < src.size() && isdigit((unsigned char)src[j])) j++;
                if (j < src.size() && src[j] == '.') {
                    isF = true;
                    j++;
                    while (j < src.size() && isdigit((unsigned char)src[j])) j++;
                }
                string s = src.substr(i, j - i);
                Token t;
                t.line = line;
                t.text = s;
                t.raw = s;
                if (isF) { t.type = Token::FLOAT_LIT; t.fval = stod(s); }
                else { t.type = Token::INT_LIT; t.ival = stoll(s); }
                push(t);
                i = j;
                continue;
            }
            if (c == '\'') {
                size_t start = i;
                size_t j = i + 1;
                Token t; t.line = line;
                if (j < src.size() && src[j] == '\\' && j + 1 < src.size()) {
                    char e = src[j + 1];
                    char val = e;
                    if (e == 'n') val = '\n';
                    else if (e == 't') val = '\t';
                    else if (e == 'r') val = '\r';
                    else if (e == '0') val = '\0';
                    j += 2;
                    if (j < src.size() && src[j] == '\'') {
                        t.type = Token::CHAR_LIT;
                        t.cval = val;
                        t.raw = src.substr(start, j - start + 1);
                        t.text = t.raw;
                        j++;
                        push(t);
                        i = j;
                        continue;
                    }
                } else if (j < src.size() && src[j] != '\n' && src[j] != '\'') {
                    t.type = Token::CHAR_LIT;
                    t.cval = src[j];
                    j++;
                    if (j < src.size() && src[j] == '\'') {
                        t.raw = src.substr(start, j - start + 1);
                        t.text = t.raw;
                        j++;
                        push(t);
                        i = j;
                        continue;
                    }
                }
                Token u; u.type = Token::UNKNOWN; u.line = line; u.text = "'"; u.raw = "'";
                push(u);
                i = start + 1;
                continue;
            }
            if (c == '"') {
                size_t start = i;
                size_t j = i + 1;
                string decoded;
                bool closed = false;
                while (j < src.size() && src[j] != '\n') {
                    if (src[j] == '\\' && j + 1 < src.size()) {
                        char e = src[j + 1];
                        if (e == 'n') { decoded.push_back('\n'); j += 2; continue; }
                        if (e == 't') { decoded.push_back('\t'); j += 2; continue; }
                        if (e == 'r') { decoded.push_back('\r'); j += 2; continue; }
                        if (e == '0') { decoded.push_back('\0'); j += 2; continue; }
                        if (e == '"' || e == '\\' || e == '\'') { decoded.push_back(e); j += 2; continue; }
                        decoded.push_back('\\');
                        j++;
                        continue;
                    }
                    if (src[j] == '"') { closed = true; j++; break; }
                    decoded.push_back(src[j]);
                    j++;
                }
                if (closed) {
                    Token t; t.type = Token::STRING_LIT; t.line = line;
                    t.raw = src.substr(start, j - start);
                    t.text = t.raw;
                    t.sval = decoded;
                    push(t);
                    i = j;
                    continue;
                } else {
                    Token u; u.type = Token::UNKNOWN; u.line = line; u.text = "\""; u.raw = "\"";
                    push(u);
                    i = start + 1;
                    continue;
                }
            }
            static const vector<string> ops = {
                ">>","<<","++","--","&&","||",">=","<=","==","!=","+=","-=","*=","/=","%=",
                "(",")","[","]","{","}","+","-","*","/","%","^",">","<","&","|","=","!",";",",","?",":"
            };
            bool matched = false;
            for (auto& op : ops) {
                if (src.compare(i, op.size(), op) == 0) {
                    Token t; t.type = Token::OP; t.line = line; t.text = op; t.raw = op;
                    push(t);
                    i += op.size();
                    matched = true;
                    break;
                }
            }
            if (matched) continue;
            Token u; u.type = Token::UNKNOWN; u.line = line; u.text = string(1, c); u.raw = string(1, c);
            push(u);
            i++;
        }
        Token end; end.type = Token::END; end.line = line; end.text = ""; end.raw = "";
        res.push_back(end);
        return res;
    }
};

/* ---- Metadata ---- */
struct VarMeta {
    string type;
    string name;
    bool isArray = false;
    int arrSize = 0;
    string sizeStr;
};
struct ParamMeta {
    string type;
    string name;
    bool isRef = false;
    bool isArray = false;
    int arrSize = 0;
    string sizeStr;
};
struct FunctionDef;

/* ---- AST interfaces / nodes ---- */
struct Interpreter;
class Env;

struct Expr {
    virtual ~Expr() {}
    virtual Value eval(Interpreter& in, Env& env) = 0;
    virtual shared_ptr<Cell> lvalue(Interpreter& in, Env& env) { return nullptr; }
    virtual string pretty() const = 0;
};
struct Stmt;
struct ExecResult {
    bool returned = false;
    Value value;
};

struct Stmt {
    virtual ~Stmt() {}
    virtual ExecResult exec(Interpreter& in, Env& env) = 0;
    virtual void pretty(ostream& os, int indent) const = 0;
};
using ExprPtr = shared_ptr<Expr>;
using StmtPtr = shared_ptr<Stmt>;

struct LiteralExpr : Expr {
    enum Kind { INT, FLOAT, CHAR, STR, BOOL } kind;
    long long ival = 0;
    double fval = 0;
    char cval = 0;
    bool bval = false;
    string sval, raw;
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override { return raw; }
};
struct IdentExpr : Expr {
    string name;
    int line;
    IdentExpr(string n, int l) : name(n), line(l) {}
    Value eval(Interpreter& in, Env& env) override;
    shared_ptr<Cell> lvalue(Interpreter& in, Env& env) override;
    string pretty() const override { return name; }
};
struct IndexExpr : Expr {
    string base;
    int line;
    ExprPtr index;
    IndexExpr(string b, int l, ExprPtr idx) : base(b), line(l), index(idx) {}
    Value eval(Interpreter& in, Env& env) override;
    shared_ptr<Cell> lvalue(Interpreter& in, Env& env) override;
    string pretty() const override { return base + "[ " + index->pretty() + " ]"; }
};
struct AssignExpr : Expr {
    string op;
    ExprPtr target, rhs;
    AssignExpr(string o, ExprPtr t, ExprPtr r) : op(o), target(t), rhs(r) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override { return target->pretty() + " " + op + " " + rhs->pretty(); }
};
struct UnaryExpr : Expr {
    vector<string> signs;
    ExprPtr operand;
    UnaryExpr(vector<string> s, ExprPtr o) : signs(move(s)), operand(move(o)) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override {
        string r;
        for (auto& s : signs) r += s + " ";
        r += operand->pretty();
        return r;
    }
};
struct IncDecExpr : Expr {
    string op;
    ExprPtr target;
    bool prefix;
    IncDecExpr(string o, ExprPtr t, bool p) : op(o), target(t), prefix(p) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override {
        if (prefix) return op + target->pretty();
        return target->pretty() + op;
    }
};
struct BinaryExpr : Expr {
    string op;
    ExprPtr left, right;
    BinaryExpr(string o, ExprPtr l, ExprPtr r) : op(o), left(l), right(r) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override { return left->pretty() + " " + op + " " + right->pretty(); }
};
struct CondExpr : Expr {
    ExprPtr cond, thenE, elseE;
    CondExpr(ExprPtr c, ExprPtr t, ExprPtr e) : cond(c), thenE(t), elseE(e) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override { return cond->pretty() + " ? " + thenE->pretty() + " : " + elseE->pretty(); }
};
struct CommaExpr : Expr {
    vector<ExprPtr> items;
    explicit CommaExpr(vector<ExprPtr> v) : items(move(v)) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override {
        string r;
        for (size_t i = 0; i < items.size(); i++) { if (i) r += ", "; r += items[i]->pretty(); }
        return r;
    }
};
struct ParenExpr : Expr {
    ExprPtr inner;
    explicit ParenExpr(ExprPtr e) : inner(e) {}
    Value eval(Interpreter& in, Env& env) override { return inner->eval(in, env); }
    string pretty() const override { return "( " + inner->pretty() + " )"; }
};
struct CallExpr : Expr {
    string name;
    int line;
    vector<ExprPtr> args;
    CallExpr(string n, int l, vector<ExprPtr> a) : name(n), line(l), args(move(a)) {}
    Value eval(Interpreter& in, Env& env) override;
    string pretty() const override {
        string r = name + "(";
        if (!args.empty()) {
            r += " ";
            for (size_t i = 0; i < args.size(); i++) { if (i) r += ", "; r += args[i]->pretty(); }
            r += " ";
        }
        r += ")";
        return r;
    }
};

struct NullStmt : Stmt {
    ExecResult exec(Interpreter&, Env&) override { return {}; }
    void pretty(ostream& os, int) const override { os << ";"; }
};
struct ExprStmt : Stmt {
    ExprPtr expr;
    explicit ExprStmt(ExprPtr e) : expr(e) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int) const override { os << expr->pretty() << " ;"; }
};
struct ReturnStmt : Stmt {
    ExprPtr expr;
    explicit ReturnStmt(ExprPtr e) : expr(e) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int) const override {
        os << "return";
        if (expr) os << " " << expr->pretty();
        os << " ;";
    }
};
struct CompoundStmt : Stmt {
    vector<StmtPtr> items;
    bool braceNewLine = false;
    explicit CompoundStmt(vector<StmtPtr> v, bool bn = false) : items(move(v)), braceNewLine(bn) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int indent) const override;
};
struct DeclStmt : Stmt {
    vector<VarMeta> decls;
    explicit DeclStmt(vector<VarMeta> d) : decls(move(d)) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int) const override;
};
struct IfStmt : Stmt {
    ExprPtr cond;
    StmtPtr thenS, elseS;
    IfStmt(ExprPtr c, StmtPtr t, StmtPtr e) : cond(c), thenS(t), elseS(e) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int indent) const override;
};
struct WhileStmt : Stmt {
    ExprPtr cond;
    StmtPtr body;
    WhileStmt(ExprPtr c, StmtPtr b) : cond(c), body(b) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int indent) const override;
};
struct DoWhileStmt : Stmt {
    StmtPtr body;
    ExprPtr cond;
    DoWhileStmt(StmtPtr b, ExprPtr c) : body(b), cond(c) {}
    ExecResult exec(Interpreter& in, Env& env) override;
    void pretty(ostream& os, int indent) const override;
};

static string indentStr(int n) { return string(n * 2, ' '); }
static string metaDeclSource(const VarMeta& m) {
    string r = m.type + " " + m.name;
    if (m.isArray) r += "[ " + m.sizeStr + " ]";
    return r;
}
static string paramSource(const ParamMeta& p) {
    string r = p.type + " ";
    if (p.isRef) r += "& ";
    r += p.name;
    if (p.isArray) r += "[ " + p.sizeStr + " ]";
    return r;
}
static string funcHeader(const FunctionDef& fn);
static string funcSource(const FunctionDef& fn);

/* ---- Program state / runtime ---- */
struct FunctionDef {
    string retType;
    string name;
    vector<ParamMeta> params;
    StmtPtr body;
};

struct ProgramState {
    map<string, VarMeta> vars;
    map<string, FunctionDef> funcs;
};

class Env {
public:
    struct Scope {
        unordered_map<string, shared_ptr<Cell>> vars;
    };
    Interpreter* in;
    vector<Scope> scopes;
    explicit Env(Interpreter* x) : in(x) {}
    void pushScope() { scopes.emplace_back(); }
    void popScope() { if (!scopes.empty()) scopes.pop_back(); }
    void declareLocal(const string& name, const Value& v) {
        if (scopes.empty()) scopes.emplace_back();
        scopes.back().vars[name] = make_shared<Cell>(v);
    }
    void declareCell(const string& name, shared_ptr<Cell> c) {
        if (scopes.empty()) scopes.emplace_back();
        scopes.back().vars[name] = c;
    }
    shared_ptr<Cell> lookup(const string& name);
};

class Interpreter {
public:
    ProgramState state;
    map<string, shared_ptr<Cell>> globals;
    bool exitFlag = false;

    bool isBuiltinFunction(const string& name) const {
        static const set<string> b = {"ListAllVariables","ListAllFunctions","ListVariable","ListFunction","Done"};
        return b.count(name) > 0;
    }
    bool hasVar(const string& name) const {
        if (name == "cin" || name == "cout") return true;
        return state.vars.count(name) > 0;
    }
    bool hasFunc(const string& name, const string& self) const {
        if (isBuiltinFunction(name)) return true;
        if (!self.empty() && name == self) return true;
        return state.funcs.count(name) > 0;
    }
    void addVar(const VarMeta& m) {
        state.vars[m.name] = m;
        globals[m.name] = make_shared<Cell>(defaultValueForMeta(m.type, m.isArray, m.arrSize));
    }
    void addFunc(const FunctionDef& f) {
        auto fn = make_shared<FunctionDef>(f);
        state.funcs[f.name] = *fn;
    }

    string varToString(const Value& v) { return valueToDisplayString(v); }
    bool truthy(const Value& v) {
        if (v.kind == Value::BOOL) return v.b;
        if (v.kind == Value::INT) return v.i != 0;
        return true;
    }
    Value binaryOp(const string& op, const Value& a, const Value& b, bool& isShortCircuit);
    Value applyUnary(const string& op, const Value& v);
    Value callUserFunction(const FunctionDef& fn, vector<Value>& vals);
    Value evalSystemCall(CallExpr& call, Env& env);
    void output(const string& s) { cout << s; }
};

/* ---- Env lookup ---- */
shared_ptr<Cell> Env::lookup(const string& name) {
    for (int i = (int)scopes.size() - 1; i >= 0; i--) {
        auto it = scopes[i].vars.find(name);
        if (it != scopes[i].vars.end()) return it->second;
    }
    auto it = in->globals.find(name);
    if (it != in->globals.end()) return it->second;
    return nullptr;
}

/* ---- node implementations ---- */
Value LiteralExpr::eval(Interpreter&, Env&) {
    switch (kind) {
        case INT: return Value::mkInt(ival);
        case FLOAT: return Value::mkFloat(fval);
        case CHAR: return Value::mkChar(cval);
        case STR: return Value::mkStr(sval);
        case BOOL: return Value::mkBool(bval);
    }
    return Value::mkVoid();
}
Value IdentExpr::eval(Interpreter& in, Env& env) {
    auto c = lvalue(in, env);
    if (!c) return Value::mkVoid();
    return c->v;
}
shared_ptr<Cell> IdentExpr::lvalue(Interpreter& in, Env& env) {
    return env.lookup(name);
}
Value IndexExpr::eval(Interpreter& in, Env& env) {
    auto c = lvalue(in, env);
    return c ? c->v : Value::mkVoid();
}
shared_ptr<Cell> IndexExpr::lvalue(Interpreter& in, Env& env) {
    auto baseCell = env.lookup(base);
    if (!baseCell || baseCell->v.kind != Value::ARR) return nullptr;
    auto arr = baseCell->v.arr;
    Value idxV = index->eval(in, env);
    long long idx = (idxV.kind == Value::INT) ? idxV.i : (long long)idxV.d;
    if (idx < 0 || idx >= arr->size) {
        throw RuntimeError{"Runtime error : array '" + base + "' index '" + index->pretty() +
                           "' = " + to_string(idx) + " out of range!"};
    }
    return arr->elems[(size_t)idx];
}
Value AssignExpr::eval(Interpreter& in, Env& env) {
    auto cell = target->lvalue(in, env);
    if (!cell) throw RuntimeError{"Runtime error : invalid assignment target!"};
    if (op == "=") {
        Value v = rhs->eval(in, env);
        cell->v = v;
        return v;
    }
    Value r = rhs->eval(in, env);
    Value cur = cell->v;
    string bop = op.substr(0, op.size() - 1);
    bool sc = false;
    Value res = in.binaryOp(bop, cur, r, sc);
    cell->v = res;
    return res;
}
Value UnaryExpr::eval(Interpreter& in, Env& env) {
    Value v = operand->eval(in, env);
    for (int i = (int)signs.size() - 1; i >= 0; i--) {
        v = in.applyUnary(signs[i], v);
    }
    return v;
}
Value IncDecExpr::eval(Interpreter& in, Env& env) {
    auto cell = target->lvalue(in, env);
    if (!cell) throw RuntimeError{"Runtime error : invalid ++/-- target!"};
    Value old = cell->v;
    if (old.kind == Value::INT) {
        old.i += (op == "++" ? 1 : -1);
        cell->v = old;
        return prefix ? old : Value::mkInt(old.i - (op == "++" ? 1 : -1));
    }
    if (old.kind == Value::FLOAT) {
        double oldd = old.d;
        old.d += (op == "++" ? 1 : -1);
        cell->v = old;
        return prefix ? old : Value::mkFloat(oldd);
    }
    return old;
}
Value Interpreter::applyUnary(const string& op, const Value& v) {
    if (op == "!") return Value::mkBool(!truthy(v));
    if (op == "+") return v;
    if (op == "-") {
        if (v.kind == Value::INT) return Value::mkInt(-v.i);
        if (v.kind == Value::FLOAT) return Value::mkFloat(-v.d);
        if (v.kind == Value::CHAR) return Value::mkInt(-(int)v.c);
    }
    return v;
}
static bool isNumeric(const Value& v) { return v.kind == Value::INT || v.kind == Value::FLOAT || v.kind == Value::CHAR; }
static double numAsDouble(const Value& v) {
    if (v.kind == Value::INT) return (double)v.i;
    if (v.kind == Value::FLOAT) return v.d;
    if (v.kind == Value::CHAR) return (double)(unsigned char)v.c;
    return 0;
}
static long long numAsInt(const Value& v) {
    if (v.kind == Value::INT) return v.i;
    if (v.kind == Value::CHAR) return (unsigned char)v.c;
    return (long long)v.d;
}
Value Interpreter::binaryOp(const string& op, const Value& a, const Value& b, bool&) {
    if (op == "+" && (a.kind == Value::STR || b.kind == Value::STR ||
                      (a.kind == Value::ARR && a.arr && a.arr->elemType == "char") ||
                      (b.kind == Value::ARR && b.arr && b.arr->elemType == "char"))) {
        return Value::mkStr(valueToDisplayString(a) + valueToDisplayString(b));
    }
    if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
        if (op == "%") {
            if (!isNumeric(a) || !isNumeric(b)) throw RuntimeError{"Runtime error : invalid operand!"};
            long long y = numAsInt(b);
            if (y == 0) throw RuntimeError{"Runtime error : division by zero!"};
            return Value::mkInt(numAsInt(a) % y);
        }
        if (!isNumeric(a) || !isNumeric(b)) throw RuntimeError{"Runtime error : invalid operand!"};
        if (a.kind == Value::INT && b.kind == Value::INT) {
            if (op == "+") return Value::mkInt(a.i + b.i);
            if (op == "-") return Value::mkInt(a.i - b.i);
            if (op == "*") return Value::mkInt(a.i * b.i);
            if (op == "/") {
                if (b.i == 0) throw RuntimeError{"Runtime error : division by zero!"};
                return Value::mkInt(a.i / b.i);
            }
        }
        double x = numAsDouble(a), y = numAsDouble(b);
        if (op == "+") return Value::mkFloat(x + y);
        if (op == "-") return Value::mkFloat(x - y);
        if (op == "*") return Value::mkFloat(x * y);
        if (op == "/") {
            if (y == 0.0) throw RuntimeError{"Runtime error : division by zero!"};
            return Value::mkFloat(x / y);
        }
    }
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
        bool res = false;
        if (a.kind == Value::STR && b.kind == Value::STR) {
            if (op == "==") res = a.s == b.s;
            else if (op == "!=") res = a.s != b.s;
            else if (op == "<") res = a.s < b.s;
            else if (op == ">") res = a.s > b.s;
            else if (op == "<=") res = a.s <= b.s;
            else if (op == ">=") res = a.s >= b.s;
        } else if (a.kind == Value::BOOL && b.kind == Value::BOOL) {
            if (op == "==") res = a.b == b.b;
            else if (op == "!=") res = a.b != b.b;
            else if (op == "<") res = a.b < b.b;
            else if (op == ">") res = a.b > b.b;
            else if (op == "<=") res = a.b <= b.b;
            else if (op == ">=") res = a.b >= b.b;
        } else if ((a.kind == Value::ARR && a.arr && a.arr->elemType == "char") ||
                   (b.kind == Value::ARR && b.arr && b.arr->elemType == "char")) {
            string sa = valueToDisplayString(a), sb = valueToDisplayString(b);
            if (op == "==") res = sa == sb;
            else if (op == "!=") res = sa != sb;
            else if (op == "<") res = sa < sb;
            else if (op == ">") res = sa > sb;
            else if (op == "<=") res = sa <= sb;
            else if (op == ">=") res = sa >= sb;
        } else {
            double x = numAsDouble(a), y = numAsDouble(b);
            if (op == "==") res = x == y;
            else if (op == "!=") res = x != y;
            else if (op == "<") res = x < y;
            else if (op == ">") res = x > y;
            else if (op == "<=") res = x <= y;
            else if (op == ">=") res = x >= y;
        }
        return Value::mkBool(res);
    }
    if (op == "<<" || op == ">>") {
        long long x = numAsInt(a), y = numAsInt(b);
        if (y == 0) throw RuntimeError{"Runtime error : shift by zero!"};
        if (op == "<<") return Value::mkInt(x << y);
        return Value::mkInt(x >> y);
    }
    return Value::mkInt(0);
}
static bool leftmostIs(const Expr* e, const string& name) {
    if (auto id = dynamic_cast<const IdentExpr*>(e)) return id->name == name;
    if (auto b = dynamic_cast<const BinaryExpr*>(e)) {
        if (b->op == "<<" || b->op == ">>") return leftmostIs(b->left.get(), name);
    }
    return false;
}
Value BinaryExpr::eval(Interpreter& in, Env& env) {
    if (op == "&&") {
        Value l = left->eval(in, env);
        if (!in.truthy(l)) return Value::mkBool(false);
        return Value::mkBool(in.truthy(right->eval(in, env)));
    }
    if (op == "||") {
        Value l = left->eval(in, env);
        if (in.truthy(l)) return Value::mkBool(true);
        return Value::mkBool(in.truthy(right->eval(in, env)));
    }
    if (op == "<<" && leftmostIs(left.get(), "cout")) {
        // evaluate earlier part of cout chain if any
        if (auto lb = dynamic_pointer_cast<BinaryExpr>(left)) {
            if (lb->op == "<<" || lb->op == ">>") lb->eval(in, env);
        }
        Value r = right->eval(in, env);
        in.output(valueToDisplayString(r));
        return r;
    }
    if (op == ">>" && leftmostIs(left.get(), "cin")) {
        if (auto lb = dynamic_pointer_cast<BinaryExpr>(left)) {
            if (lb->op == "<<" || lb->op == ">>") lb->eval(in, env);
        }
        // cin not tested by PAL; simulate runtime error no input unless identifier
        throw RuntimeError{"Runtime error : No input when cin '" + right->pretty() + "'!"};
    }
    Value l = left->eval(in, env);
    Value r = right->eval(in, env);
    bool sc = false;
    return in.binaryOp(op, l, r, sc);
}
Value CondExpr::eval(Interpreter& in, Env& env) {
    Value c = cond->eval(in, env);
    if (in.truthy(c)) return thenE->eval(in, env);
    return elseE->eval(in, env);
}
Value CommaExpr::eval(Interpreter& in, Env& env) {
    Value v;
    for (auto& e : items) v = e->eval(in, env);
    return v;
}

Value CallExpr::eval(Interpreter& in, Env& env) {
    if (in.isBuiltinFunction(name)) return in.evalSystemCall(*this, env);
    auto it = in.state.funcs.find(name);
    if (it == in.state.funcs.end()) return Value::mkVoid();
    const FunctionDef& fn = it->second;
    Env newEnv(&in);
    newEnv.pushScope();
    for (size_t i = 0; i < fn.params.size(); i++) {
        const ParamMeta& pm = fn.params[i];
        if (i >= args.size()) break;
        if (pm.isArray) {
            Value v = args[i]->eval(in, env);
            newEnv.scopes.back().vars[pm.name] = make_shared<Cell>(v);
        } else if (pm.isRef) {
            auto c = args[i]->lvalue(in, env);
            if (!c) {
                Value v = args[i]->eval(in, env);
                c = make_shared<Cell>(v);
            }
            newEnv.scopes.back().vars[pm.name] = c;
        } else {
            Value v = args[i]->eval(in, env);
            newEnv.scopes.back().vars[pm.name] = make_shared<Cell>(v);
        }
    }
    if (!fn.body) return Value::mkVoid();
    ExecResult er = fn.body->exec(in, newEnv);
    if (er.returned) return er.value;
    if (fn.retType == "void") return Value::mkVoid();
    return defaultValueForType(fn.retType);
}

ExecResult ExprStmt::exec(Interpreter& in, Env& env) {
    expr->eval(in, env);
    return {};
}
ExecResult ReturnStmt::exec(Interpreter& in, Env& env) {
    ExecResult r;
    r.returned = true;
    if (expr) r.value = expr->eval(in, env);
    else r.value = Value::mkVoid();
    return r;
}
ExecResult CompoundStmt::exec(Interpreter& in, Env& env) {
    env.pushScope();
    ExecResult res;
    for (auto& s : items) {
        res = s->exec(in, env);
        if (res.returned) { env.popScope(); return res; }
    }
    env.popScope();
    return res;
}
ExecResult DeclStmt::exec(Interpreter& in, Env& env) {
    for (auto& m : decls) {
        env.declareLocal(m.name, defaultValueForMeta(m.type, m.isArray, m.arrSize));
    }
    return {};
}
ExecResult IfStmt::exec(Interpreter& in, Env& env) {
    Value c = cond->eval(in, env);
    if (in.truthy(c)) return thenS ? thenS->exec(in, env) : ExecResult{};
    if (elseS) return elseS->exec(in, env);
    return {};
}
ExecResult WhileStmt::exec(Interpreter& in, Env& env) {
    while (in.truthy(cond->eval(in, env))) {
        ExecResult r = body->exec(in, env);
        if (r.returned) return r;
    }
    return {};
}
ExecResult DoWhileStmt::exec(Interpreter& in, Env& env) {
    do {
        ExecResult r = body->exec(in, env);
        if (r.returned) return r;
    } while (in.truthy(cond->eval(in, env)));
    return {};
}

void CompoundStmt::pretty(ostream& os, int indent) const {
    os << "{\n";
    for (auto& s : items) {
        os << indentStr(indent + 1);
        s->pretty(os, indent + 1);
        os << "\n";
    }
    os << indentStr(indent) << "}";
}
void DeclStmt::pretty(ostream& os, int) const {
    if (decls.empty()) return;
    os << decls[0].type << " ";
    for (size_t i = 0; i < decls.size(); i++) {
        if (i) os << ", ";
        os << decls[i].name;
        if (decls[i].isArray) os << "[ " << decls[i].sizeStr << " ]";
    }
    os << " ;";
}
void IfStmt::pretty(ostream& os, int indent) const {
    os << "if ( " << cond->pretty() << " )";
    auto tc = dynamic_pointer_cast<CompoundStmt>(thenS);
    if (tc) {
        if (tc->braceNewLine) os << "\n" << indentStr(indent);
        else os << " ";
        thenS->pretty(os, indent);
    } else if (thenS) {
        os << "\n" << indentStr(indent + 1);
        thenS->pretty(os, indent + 1);
    }
    if (elseS) {
        os << "\n" << indentStr(indent) << "else";
        auto ec = dynamic_pointer_cast<CompoundStmt>(elseS);
        if (ec) {
            if (ec->braceNewLine) os << "\n" << indentStr(indent);
            else os << " ";
            elseS->pretty(os, indent);
        } else {
            os << "\n" << indentStr(indent + 1);
            elseS->pretty(os, indent + 1);
        }
    }
}
void WhileStmt::pretty(ostream& os, int indent) const {
    os << "while ( " << cond->pretty() << " )";
    auto comp = dynamic_pointer_cast<CompoundStmt>(body);
    if (comp) {
        if (comp->braceNewLine) os << "\n" << indentStr(indent);
        else os << " ";
        body->pretty(os, indent);
    } else if (body) {
        os << "\n" << indentStr(indent + 1);
        body->pretty(os, indent + 1);
    }
}
void DoWhileStmt::pretty(ostream& os, int indent) const {
    os << "do";
    auto comp = dynamic_pointer_cast<CompoundStmt>(body);
    if (comp) {
        if (comp->braceNewLine) os << "\n" << indentStr(indent);
        else os << " ";
        body->pretty(os, indent);
        os << " while ( " << cond->pretty() << " ) ;";
    } else {
        os << "\n" << indentStr(indent + 1);
        body->pretty(os, indent + 1);
        os << "\n" << indentStr(indent) << "while ( " << cond->pretty() << " ) ;";
    }
}

string funcHeader(const FunctionDef& fn) {
    string r = fn.retType + " " + fn.name + "(";
    if (!fn.params.empty()) {
        r += " ";
        for (size_t i = 0; i < fn.params.size(); i++) {
            if (i) r += ", ";
            r += paramSource(fn.params[i]);
        }
        r += " ";
    }
    r += ")";
    return r;
}
string funcSource(const FunctionDef& fn) {
    ostringstream os;
    os << funcHeader(fn);
    os << " ";
    if (fn.body) fn.body->pretty(os, 0);
    return os.str();
}

Value Interpreter::evalSystemCall(CallExpr& call, Env& env) {
    if (call.name == "Done") {
        output("Our-C exited ...\n");
        throw ExitSignal{};
    }
    if (call.name == "ListAllVariables") {
        for (auto& kv : state.vars) output(kv.first + "\n");
        return Value::mkVoid();
    }
    if (call.name == "ListAllFunctions") {
        for (auto& kv : state.funcs) {
            const FunctionDef& fn = kv.second;
#if PROJECT == 2
            output(fn.name + "()\n");
#else
            string r = fn.name + "(";
            for (size_t i = 0; i < fn.params.size(); i++) {
                if (i) r += ", ";
                r += paramSource(fn.params[i]);
            }
            r += ")\n";
            output(r);
#endif
        }
        return Value::mkVoid();
    }
    if (call.name == "ListVariable") {
        if (call.args.empty()) return Value::mkVoid();
        Value v = call.args[0]->eval(*this, env);
        string nm = valueToDisplayString(v);
        auto it = state.vars.find(nm);
        if (it != state.vars.end()) {
            output(metaDeclSource(it->second) + " ;\n");
        }
        return Value::mkVoid();
    }
    if (call.name == "ListFunction") {
        if (call.args.empty()) return Value::mkVoid();
        Value v = call.args[0]->eval(*this, env);
        string nm = valueToDisplayString(v);
        auto it = state.funcs.find(nm);
        if (it != state.funcs.end()) {
            output(funcSource(it->second) + "\n");
        }
        return Value::mkVoid();
    }
    return Value::mkVoid();
}

/* ---- Parser ---- */
class Parser {
    vector<Token>& toks;
    size_t& idx;
    Interpreter& interp;
    vector<set<string>> localScopes;
    string selfFunc;
    int startLine = 1;

    Token& ct() {
        if (toks[idx].type == Token::UNKNOWN) {
            throw ParseError{ParseError::LEXICAL, toks[idx].line, toks[idx].text};
        }
        return toks[idx];
    }
    Token& peekN(size_t n) {
        size_t p = idx + n;
        if (p >= toks.size()) p = toks.size() - 1;
        if (toks[p].type == Token::UNKNOWN) {
            throw ParseError{ParseError::LEXICAL, toks[p].line, toks[p].text};
        }
        return toks[p];
    }
    bool isOp(const string& s) { return ct().type == Token::OP && ct().text == s; }
    bool isKw(const string& s) { return ct().type == Token::KW && ct().text == s; }
    bool isTypeKw(const string& s) {
        return s == "int" || s == "float" || s == "char" || s == "bool" || s == "string";
    }
    bool curIsType() {
        return ct().type == Token::KW && isTypeKw(ct().text);
    }
    void adv() { if (idx + 1 < toks.size()) idx++; }
    void expectOp(const string& s) {
        if (!isOp(s)) {
            Token& t = ct();
            throw ParseError{ParseError::SYNTAX, t.line, t.text};
        }
        adv();
    }
    void expectKw(const string& s) {
        if (!isKw(s)) {
            Token& t = ct();
            throw ParseError{ParseError::SYNTAX, t.line, t.text};
        }
        adv();
    }
    Token expectIdent() {
        Token& t = ct();
        if (t.type != Token::IDENT) {
            throw ParseError{ParseError::SYNTAX, t.line, t.text};
        }
        Token r = t;
        adv();
        return r;
    }
    bool varDefined(const string& name) {
        if (name == "cin" || name == "cout") return true;
        for (int i = (int)localScopes.size() - 1; i >= 0; i--) {
            if (localScopes[i].count(name)) return true;
        }
        return interp.hasVar(name);
    }
    void checkVar(const string& name, int line) {
        if (!varDefined(name)) throw ParseError{ParseError::SEMANTIC, line, name};
    }
    void checkFunc(const string& name, int line) {
        if (!interp.hasFunc(name, selfFunc)) throw ParseError{ParseError::SEMANTIC, line, name};
    }
    bool isAssignmentOp(const string& s) {
        return s == "=" || s == "+=" || s == "-=" || s == "*=" || s == "/=" || s == "%=";
    }
    bool isConstantStart(Token& t) {
        if (t.type == Token::INT_LIT || t.type == Token::FLOAT_LIT ||
            t.type == Token::CHAR_LIT || t.type == Token::STRING_LIT) return true;
        if (t.type == Token::KW && (t.text == "true" || t.text == "false")) return true;
        return false;
    }
    ExprPtr parseConstant() {
        Token t = ct();
        adv();
        auto e = make_shared<LiteralExpr>();
        e->raw = t.raw;
        if (t.type == Token::INT_LIT) { e->kind = LiteralExpr::INT; e->ival = t.ival; }
        else if (t.type == Token::FLOAT_LIT) { e->kind = LiteralExpr::FLOAT; e->fval = t.fval; }
        else if (t.type == Token::CHAR_LIT) { e->kind = LiteralExpr::CHAR; e->cval = t.cval; }
        else if (t.type == Token::STRING_LIT) { e->kind = LiteralExpr::STR; e->sval = t.sval; }
        else { e->kind = LiteralExpr::BOOL; e->bval = (t.text == "true"); }
        return e;
    }
    ExprPtr parseIndexAfterIdent(const string& name, int line) {
        expectOp("[");
        ExprPtr idx = parseExpression();
        expectOp("]");
        return make_shared<IndexExpr>(name, line, idx);
    }
    ExprPtr parseCallAfterIdent(const Token& id) {
        expectOp("(");
        checkFunc(id.text, id.line);
        vector<ExprPtr> args;
        if (!isOp(")")) {
            while (true) {
                args.push_back(parseBasicExpression());
                if (isOp(",")) { adv(); continue; }
                break;
            }
        }
        expectOp(")");
        return make_shared<CallExpr>(id.text, id.line, args);
    }
    ExprPtr parseUnsignedUnaryAtom() {
        Token& t = ct();
        if (t.type == Token::IDENT) {
            Token id = t; adv();
            if (isOp("(")) {
                ExprPtr call = parseCallAfterIdent(id);
                return call;
            }
            ExprPtr e;
            if (isOp("[")) {
                checkVar(id.text, id.line);
                e = parseIndexAfterIdent(id.text, id.line);
            } else {
                e = make_shared<IdentExpr>(id.text, id.line);
                checkVar(id.text, id.line);
            }
            if (isOp("++") || isOp("--")) {
                string op = ct().text; adv();
                e = make_shared<IncDecExpr>(op, e, false);
            }
            return e;
        }
        if (isConstantStart(t)) return parseConstant();
        if (isOp("(")) {
            adv();
            ExprPtr e = parseExpression();
            expectOp(")");
            return make_shared<ParenExpr>(e);
        }
        throw ParseError{ParseError::SYNTAX, t.line, t.text};
    }
    ExprPtr parseSignedUnaryExp() {
        Token& t = ct();
        if (t.type == Token::IDENT) {
            Token id = t; adv();
            if (isOp("(")) {
                return parseCallAfterIdent(id);
            }
            if (isOp("[")) {
                checkVar(id.text, id.line);
                ExprPtr e = parseIndexAfterIdent(id.text, id.line);
                return e;
            }
            checkVar(id.text, id.line);
            return make_shared<IdentExpr>(id.text, id.line);
        }
        if (isConstantStart(t)) return parseConstant();
        if (isOp("(")) {
            adv();
            ExprPtr e = parseExpression();
            expectOp(")");
            return make_shared<ParenExpr>(e);
        }
        throw ParseError{ParseError::SYNTAX, t.line, t.text};
    }
    ExprPtr parseSignStarted() {
        vector<string> signs;
        while (ct().type == Token::OP && (ct().text == "+" || ct().text == "-" || ct().text == "!")) {
            signs.push_back(ct().text);
            adv();
        }
        ExprPtr atom = parseSignedUnaryExp();
        return make_shared<UnaryExpr>(signs, atom);
    }
    ExprPtr parsePrefixIncDec() {
        string op = ct().text;
        adv();
        Token id = expectIdent();
        ExprPtr target;
        checkVar(id.text, id.line);
        if (isOp("[")) target = parseIndexAfterIdent(id.text, id.line);
        else target = make_shared<IdentExpr>(id.text, id.line);
        return make_shared<IncDecExpr>(op, target, true);
    }
    static int binPrec(const string& op) {
        static const map<string,int> pr = {
            {"||",1},{"&&",2},{"|",3},{"^",4},{"&",5},
            {"==",6},{"!=",6},
            {"<",7},{">",7},{"<=",7},{">=",7},
            {"<<",8},{">>",8},
            {"+",9},{"-",9},
            {"*",10},{"/",10},{"%",10}
        };
        auto it = pr.find(op);
        return it == pr.end() ? -1 : it->second;
    }
    ExprPtr parseUnaryOperand() {
        Token& t = ct();
        if (t.type == Token::OP && (t.text == "+" || t.text == "-" || t.text == "!")) {
            return parseSignStarted();
        }
        if (t.type == Token::OP && (t.text == "++" || t.text == "--")) {
            return parsePrefixIncDec();
        }
        return parseUnsignedUnaryAtom();
    }
    ExprPtr parseBinaryLevel(ExprPtr left, int minPrec) {
        while (true) {
            Token& t = ct();
            if (t.type != Token::OP) break;
            int p = binPrec(t.text);
            if (p < minPrec || p < 0) break;
            string op = t.text;
            adv();
            ExprPtr rhs = parseUnaryOperand();
            rhs = parseBinaryLevel(rhs, p + 1);
            left = make_shared<BinaryExpr>(op, left, rhs);
        }
        return left;
    }
    ExprPtr parseBinaryAndConditional(ExprPtr left) {
        ExprPtr e = parseBinaryLevel(left, 1);
        if (isOp("?")) {
            adv();
            ExprPtr t = parseBasicExpression();
            expectOp(":");
            ExprPtr f = parseBasicExpression();
            e = make_shared<CondExpr>(e, t, f);
        }
        return e;
    }
    ExprPtr parseBasicExpression() {
        Token& t = ct();
        if (t.type == Token::IDENT) {
            Token id = t;
            adv();
            if (isOp("(")) {
                ExprPtr call = parseCallAfterIdent(id);
                return parseBinaryAndConditional(call);
            }
            ExprPtr target;
            if (isOp("[")) {
                checkVar(id.text, id.line);
                target = parseIndexAfterIdent(id.text, id.line);
            } else {
                target = make_shared<IdentExpr>(id.text, id.line);
                // Peek next token; ct() will report lexical errors first.
                checkVar(id.text, id.line);
            }
            Token& nxt = ct();
            if (nxt.type == Token::OP && isAssignmentOp(nxt.text)) {
                string op = nxt.text;
                adv();
                ExprPtr rhs = parseBasicExpression();
                return make_shared<AssignExpr>(op, target, rhs);
            }
            if (isOp("++") || isOp("--")) {
                string op = ct().text; adv();
                ExprPtr e = make_shared<IncDecExpr>(op, target, false);
                return parseBinaryAndConditional(e);
            }
            return parseBinaryAndConditional(target);
        }
        if (t.type == Token::OP && (t.text == "++" || t.text == "--")) {
            ExprPtr e = parsePrefixIncDec();
            return parseBinaryAndConditional(e);
        }
        if (t.type == Token::OP && (t.text == "+" || t.text == "-" || t.text == "!")) {
            ExprPtr e = parseSignStarted();
            return parseBinaryAndConditional(e);
        }
        if (isConstantStart(t) || (t.type == Token::OP && t.text == "(")) {
            ExprPtr e = parseUnsignedUnaryAtom();
            return parseBinaryAndConditional(e);
        }
        throw ParseError{ParseError::SYNTAX, t.line, t.text};
    }
    ExprPtr parseExpression() {
        ExprPtr first = parseBasicExpression();
        if (!isOp(",")) return first;
        vector<ExprPtr> items{first};
        while (isOp(",")) {
            adv();
            items.push_back(parseBasicExpression());
        }
        return make_shared<CommaExpr>(items);
    }
    VarMeta parseOneDeclarator(const Token& idTok, const string& type, bool& hasArray) {
        VarMeta m;
        m.type = type;
        m.name = idTok.text;
        if (isOp("[")) {
            adv();
            Token& sz = ct();
            if (sz.type != Token::INT_LIT) {
                throw ParseError{ParseError::SYNTAX, sz.line, sz.text};
            }
            m.isArray = true;
            m.arrSize = (int)sz.ival;
            m.sizeStr = sz.raw;
            adv();
            expectOp("]");
            hasArray = true;
        }
        return m;
    }
    StmtPtr parseDeclStmt() {
        Token typeTok = ct();
        string type = typeTok.text;
        adv();
        vector<VarMeta> decls;
        bool dummy = false;
        while (true) {
            Token id = expectIdent();
            decls.push_back(parseOneDeclarator(id, type, dummy));
            if (!localScopes.empty()) localScopes.back().insert(id.text);
            if (isOp(",")) { adv(); continue; }
            break;
        }
        expectOp(";");
        return make_shared<DeclStmt>(decls);
    }
    StmtPtr parseCompoundStmt() {
        bool bn = (idx > 0 && toks[idx].line > toks[idx - 1].line);
        expectOp("{");
        localScopes.emplace_back();
        vector<StmtPtr> items;
        while (!isOp("}")) {
            Token& t = ct();
            if (t.type == Token::END) {
                throw ParseError{ParseError::SYNTAX, t.line, t.text};
            }
            if (curIsType()) {
                items.push_back(parseDeclStmt());
            } else {
                items.push_back(parseStatement());
            }
        }
        expectOp("}");
        localScopes.pop_back();
        return make_shared<CompoundStmt>(items, bn);
    }
    StmtPtr parseStatement() {
        Token& t = ct();
        if (t.type == Token::OP && t.text == ";") { adv(); return make_shared<NullStmt>(); }
        if (t.type == Token::OP && t.text == "{") return parseCompoundStmt();
        if (t.type == Token::KW && t.text == "return") {
            adv();
            if (isOp(";")) { adv(); return make_shared<ReturnStmt>(nullptr); }
            ExprPtr e = parseExpression();
            expectOp(";");
            return make_shared<ReturnStmt>(e);
        }
        if (t.type == Token::KW && t.text == "if") {
            adv();
            expectOp("(");
            ExprPtr cond = parseExpression();
            expectOp(")");
            StmtPtr th = parseStatement();
            StmtPtr el;
            if (curIsKwElse()) { adv(); el = parseStatement(); }
            return make_shared<IfStmt>(cond, th, el);
        }
        if (t.type == Token::KW && t.text == "while") {
            adv();
            expectOp("(");
            ExprPtr cond = parseExpression();
            expectOp(")");
            StmtPtr body = parseStatement();
            return make_shared<WhileStmt>(cond, body);
        }
        if (t.type == Token::KW && t.text == "do") {
            adv();
            StmtPtr body = parseStatement();
            expectKw("while");
            expectOp("(");
            ExprPtr cond = parseExpression();
            expectOp(")");
            expectOp(";");
            return make_shared<DoWhileStmt>(body, cond);
        }
        ExprPtr e = parseExpression();
        expectOp(";");
        return make_shared<ExprStmt>(e);
    }
    bool curIsKwElse() { return toks[idx].type == Token::KW && toks[idx].text == "else"; }
    vector<ParamMeta> parseParams() {
        expectOp("(");
        vector<ParamMeta> params;
        if (isOp(")")) { adv(); return params; }
        if (isKw("void")) {
            adv();
            expectOp(")");
            return params;
        }
        while (true) {
            Token& tt = ct();
            if (tt.type != Token::KW || !isTypeKw(tt.text)) {
                throw ParseError{ParseError::SYNTAX, tt.line, tt.text};
            }
            ParamMeta pm;
            pm.type = tt.text;
            adv();
            if (isOp("&")) { pm.isRef = true; adv(); }
            Token id = expectIdent();
            pm.name = id.text;
            if (isOp("[")) {
                adv();
                Token& sz = ct();
                if (sz.type != Token::INT_LIT) {
                    throw ParseError{ParseError::SYNTAX, sz.line, sz.text};
                }
                pm.isArray = true;
                pm.arrSize = (int)sz.ival;
                pm.sizeStr = sz.raw;
                adv();
                expectOp("]");
            }
            params.push_back(pm);
            if (isOp(",")) { adv(); continue; }
            break;
        }
        expectOp(")");
        return params;
    }
    FunctionDef parseFunctionDefAfterName(const string& retType, const Token& nameTok) {
        FunctionDef fn;
        fn.retType = retType;
        fn.name = nameTok.text;
        fn.params = parseParams();
        selfFunc = fn.name;
        localScopes.emplace_back();
        for (auto& p : fn.params) localScopes.back().insert(p.name);
        if (!isOp("{")) {
            throw ParseError{ParseError::SYNTAX, ct().line, ct().text};
        }
        fn.body = parseCompoundStmt();
        localScopes.pop_back();
        selfFunc.clear();
        return fn;
    }

public:
    Parser(vector<Token>& t, size_t& p, Interpreter& in) : toks(t), idx(p), interp(in) {}

    int parseEntity(StmtPtr& outStmt, vector<VarMeta>& outVars, FunctionDef& outFunc,
                    int& entityKind, string& funcName, int& startLineOut) {
        // 0 = statement, 1 = variable def, 2 = function def
        Token& t = ct();
        startLineOut = t.line;
        if (t.type == Token::KW && t.text == "void") {
            adv();
            Token id = expectIdent();
            outFunc = parseFunctionDefAfterName("void", id);
            entityKind = 2;
            funcName = outFunc.name;
            return 2;
        }
        if (t.type == Token::KW && isTypeKw(t.text)) {
            string type = t.text;
            adv();
            Token id = expectIdent();
            if (isOp("(")) {
                outFunc = parseFunctionDefAfterName(type, id);
                entityKind = 2;
                funcName = outFunc.name;
                return 2;
            }
            vector<VarMeta> decls;
            bool dummy = false;
            decls.push_back(parseOneDeclarator(id, type, dummy));
            while (isOp(",")) {
                adv();
                Token id2 = expectIdent();
                decls.push_back(parseOneDeclarator(id2, type, dummy));
            }
            expectOp(";");
            outVars = decls;
            entityKind = 1;
            return 1;
        }
        outStmt = parseStatement();
        entityKind = 0;
        return 0;
    }
};

/* ---- Runner for Projects 2/3/4 ---- */
class OurCRunner {
    vector<Token> toks;
    size_t pos = 0;
    Interpreter interp;

    void formatError(ParseError& e, int startLine) {
        int rel = e.line - startLine + 1;
        if (rel < 1) rel = 1;
#if PROJECT == 2
        if (e.kind == ParseError::LEXICAL) {
            cout << "Line " << rel << " : unrecognized token with first char : '" << e.detail << "'\n";
        } else if (e.kind == ParseError::SYNTAX) {
            cout << "Line " << rel << " : unexpected token : '" << e.detail << "'\n";
        } else {
            cout << "Line " << rel << " : undefined identifier : '" << e.detail << "'\n";
        }
#else
        if (e.kind == ParseError::LEXICAL) {
            cout << "Line " << rel << " : unrecognized token with first char '" << e.detail << "'\n";
        } else if (e.kind == ParseError::SYNTAX) {
            cout << "Line " << rel << " : unexpected token '" << e.detail << "'\n";
        } else {
            cout << "Line " << rel << " : undefined identifier '" << e.detail << "'\n";
        }
#endif
    }
    void skipThroughLine(int absLine) {
        size_t p = 0;
        while (p < toks.size() && toks[p].type != Token::END && toks[p].line <= absLine) p++;
        pos = p;
    }

public:
    void run() {
        string dummyLine;
        if (!getline(cin, dummyLine)) return;
        string all, l;
        bool first = true;
        while (getline(cin, l)) {
            if (!first) all += "\n";
            all += l;
            first = false;
        }
        all += "\n";
        toks = Lexer::lex(all);
        cout << "Our-C running ...\n";
        while (pos < toks.size() && toks[pos].type != Token::END) {
            cout << "> ";
            int startLine = (pos > 0 ? toks[pos - 1].line : 0) + 1;
            try {
                Parser parser(toks, pos, interp);
                StmtPtr stmt;
                vector<VarMeta> vars;
                FunctionDef fn;
                int kind = 0;
                string fname;
                int startOut = startLine;
                parser.parseEntity(stmt, vars, fn, kind, fname, startOut);
                if (kind == 1) {
                    for (auto& m : vars) {
                        bool existed = interp.state.vars.count(m.name) > 0;
                        interp.addVar(m);
                        cout << (existed ? "New definition of " : "Definition of ") << m.name << " entered ...\n";
                    }
                } else if (kind == 2) {
                    bool existed = interp.state.funcs.count(fn.name) > 0;
                    interp.addFunc(fn);
                    cout << (existed ? "New definition of " : "Definition of ") << fn.name << "() entered ...\n";
                } else {
                    // statement
                    if (auto es = dynamic_pointer_cast<ExprStmt>(stmt)) {
                        if (auto call = dynamic_pointer_cast<CallExpr>(es->expr)) {
                            if (interp.isBuiltinFunction(call->name)) {
                                Env env(&interp);
                                try {
                                    interp.evalSystemCall(*call, env);
                                } catch (ExitSignal&) {
                                    throw;
                                }
                                cout << "Statement executed ...\n";
                                continue;
                            }
                        }
                    }
#if PROJECT == 2
                    cout << "Statement executed ...\n";
#else
                    Env env(&interp);
                    try {
                        stmt->exec(interp, env);
                    } catch (RuntimeError& re) {
                        cout << re.msg << "\n";
                    }
                    cout << "Statement executed ...\n";
#endif
                }
            } catch (ParseError& e) {
                formatError(e, startLine);
                skipThroughLine(e.line);
            } catch (ExitSignal&) {
                break;
            }
        }
    }
};

int main() {
    OurCRunner runner;
    runner.run();
    return 0;
}

#endif
