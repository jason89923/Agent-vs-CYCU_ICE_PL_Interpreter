#define PROJECT 1
#include <bits/stdc++.h>
using namespace std;

enum class TokKind {
    END, IDENT, SYMBOL, INT, FLOAT, STRING, CHAR, UNKNOWN
};

struct Token {
    TokKind kind = TokKind::END;
    string text;
    long long ival = 0;
    double fval = 0;
    char cval = 0;
    string sval;
    int line = 1;
};

class Lexer {
public:
    vector<Token> tokenize(const string& src) {
        vector<Token> out;
        int line = 1;
        size_t i = 0, n = src.size();
        auto push = [&](TokKind k, const string& t, int ln) {
            Token tk; tk.kind = k; tk.text = t; tk.line = ln; out.push_back(tk);
        };
        while (i < n) {
            char c = src[i];
            if (c == '\n') { line++; i++; continue; }
            if (c == '\r' || c == ' ' || c == '\t' || c == '\f' || c == '\v') { i++; continue; }
            if (c == '/' && i + 1 < n && src[i+1] == '/') {
                while (i < n && src[i] != '\n') i++;
                continue;
            }
            if (c == '/' && i + 1 < n && src[i+1] == '*') {
                i += 2;
                while (i + 1 < n && !(src[i] == '*' && src[i+1] == '/')) {
                    if (src[i] == '\n') line++;
                    i++;
                }
                i += 2;
                continue;
            }
            if (isalpha((unsigned char)c) || c == '_') {
                size_t j = i;
                while (j < n && (isalnum((unsigned char)src[j]) || src[j] == '_')) j++;
                string id = src.substr(i, j - i);
                push(TokKind::IDENT, id, line);
                i = j;
                continue;
            }
            if (isdigit((unsigned char)c) || (c == '.' && i + 1 < n && isdigit((unsigned char)src[i+1]))) {
                size_t j = i;
                bool isFloat = false;
                if (src[j] == '.') { isFloat = true; j++; }
                while (j < n && isdigit((unsigned char)src[j])) j++;
                if (!isFloat && j < n && src[j] == '.') {
                    isFloat = true;
                    j++;
                    while (j < n && isdigit((unsigned char)src[j])) j++;
                }
                string num = src.substr(i, j - i);
                Token tk;
                tk.kind = isFloat ? TokKind::FLOAT : TokKind::INT;
                tk.text = num;
                tk.line = line;
                if (isFloat) tk.fval = stod(num);
                else tk.ival = stoll(num);
                out.push_back(tk);
                i = j;
                continue;
            }
            if (c == '"') {
                size_t j = i + 1;
                string val;
                int ln = line;
                while (j < n && src[j] != '"') {
                    if (src[j] == '\\' && j + 1 < n) {
                        j++;
                        char e = src[j];
                        switch (e) {
                            case 'n': val.push_back('\n'); break;
                            case 't': val.push_back('\t'); break;
                            case 'r': val.push_back('\r'); break;
                            case 'a': val.push_back('\a'); break;
                            case 'b': val.push_back('\b'); break;
                            case 'f': val.push_back('\f'); break;
                            case 'v': val.push_back('\v'); break;
                            case '0': val.push_back('\0'); break;
                            case '\\': val.push_back('\\'); break;
                            case '"': val.push_back('"'); break;
                            case '\'': val.push_back('\''); break;
                            default: val.push_back(e); break;
                        }
                        j++;
                    } else {
                        if (src[j] == '\n') ln++;
                        val.push_back(src[j]);
                        j++;
                    }
                }
                if (j < n && src[j] == '"') j++;
                Token tk; tk.kind = TokKind::STRING; tk.text = src.substr(i, j - i); tk.sval = val; tk.line = ln;
                out.push_back(tk);
                i = j;
                continue;
            }
            if (c == '\'') {
                size_t j = i + 1;
                char val = 0;
                int ln = line;
                if (j < n && src[j] == '\\' && j + 1 < n) {
                    j++;
                    char e = src[j];
                    switch (e) {
                        case 'n': val = '\n'; break;
                        case 't': val = '\t'; break;
                        case 'r': val = '\r'; break;
                        case '0': val = '\0'; break;
                        case '\\': val = '\\'; break;
                        case '\'': val = '\''; break;
                        default: val = e; break;
                    }
                    j++;
                } else if (j < n) {
                    val = src[j++];
                }
                if (j < n && src[j] == '\'') j++;
                Token tk; tk.kind = TokKind::CHAR; tk.text = src.substr(i, j - i); tk.cval = val; tk.line = ln;
                out.push_back(tk);
                i = j;
                continue;
            }
            static const vector<string> ops3 = {"<<=", ">>="};
            static const vector<string> ops2 = {
                "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||",
                "+=", "-=", "*=", "/=", "%=", "->", "::", ":="
            };
            bool matched = false;
            if (PROJECT != 1 && i + 3 <= n) {
                string s3 = src.substr(i, 3);
                for (auto& o : ops3) if (s3 == o) {
                    push(TokKind::SYMBOL, o, line); i += 3; matched = true; break;
                }
            }
            if (matched) continue;
            if (i + 2 <= n) {
                string s2 = src.substr(i, 2);
                static const set<string> p1Unsupported = {"<<", ">>", "->", "::"};
                if (PROJECT == 1 && p1Unsupported.count(s2)) s2 = "";
                for (auto& o : ops2) if (s2 == o) {
                    push(TokKind::SYMBOL, o, line); i += 2; matched = true; break;
                }
            }
            if (matched) continue;
            string s1(1, c);
            if (string("+-*/%<>=!&|^~?:;,.()[]{}").find(c) != string::npos) {
                push(TokKind::SYMBOL, s1, line);
            } else {
                push(TokKind::UNKNOWN, s1, line);
            }
            i++;
        }
        Token eof; eof.kind = TokKind::END; eof.text = ""; eof.line = line;
        out.push_back(eof);
        return out;
    }
};

struct RVal;
struct ArrayObj;
struct Cell;

enum class ValKind { VOID, INT, FLOAT, BOOL, CHAR, STRING, ARRAY };

struct ArrayObj {
    string elemType;
    int size = 0;
    vector<shared_ptr<Cell>> elems;
};

struct RVal {
    ValKind kind = ValKind::VOID;
    long long i = 0;
    double f = 0;
    bool b = false;
    char c = 0;
    string s;
    shared_ptr<ArrayObj> arr;
    static RVal makeVoid() { return RVal(); }
    static RVal makeInt(long long v) { RVal r; r.kind = ValKind::INT; r.i = v; return r; }
    static RVal makeFloat(double v) { RVal r; r.kind = ValKind::FLOAT; r.f = v; return r; }
    static RVal makeBool(bool v) { RVal r; r.kind = ValKind::BOOL; r.b = v; return r; }
    static RVal makeChar(char v) { RVal r; r.kind = ValKind::CHAR; r.c = v; return r; }
    static RVal makeString(const string& v) { RVal r; r.kind = ValKind::STRING; r.s = v; return r; }
    static RVal makeArray(shared_ptr<ArrayObj> a) { RVal r; r.kind = ValKind::ARRAY; r.arr = a; return r; }
};

struct Cell {
    string type;
    RVal val;
    Cell(const string& t, const RVal& v) : type(t), val(v) {}
};

struct ParseError { string msg; int line; ParseError(const string& m, int l) : msg(m), line(l) {} };
struct RuntimeError { string msg; RuntimeError(const string& m) : msg(m) {} };
struct ReturnSignal { RVal val; ReturnSignal(const RVal& v) : val(v) {} };
struct BreakSignal {};
struct ContinueSignal {};
struct DoneSignal {};

class Runtime;
class Expr {
public:
    int line = 1;
    virtual ~Expr() {}
    virtual RVal eval(Runtime& rt) = 0;
    virtual shared_ptr<Cell> evalLValue(Runtime& rt) { (void)rt; throw RuntimeError("not an lvalue"); }
};
class Stmt {
public:
    int line = 1;
    virtual ~Stmt() {}
    virtual void exec(Runtime& rt) = 0;
};

class ExprInt : public Expr {
public:
    long long v;
    ExprInt(long long x) : v(x) {}
    RVal eval(Runtime&) override { return RVal::makeInt(v); }
};
class ExprFloat : public Expr {
public:
    double v;
    ExprFloat(double x) : v(x) {}
    RVal eval(Runtime&) override { return RVal::makeFloat(v); }
};
class ExprBool : public Expr {
public:
    bool v;
    ExprBool(bool x) : v(x) {}
    RVal eval(Runtime&) override { return RVal::makeBool(v); }
};
class ExprChar : public Expr {
public:
    char v;
    ExprChar(char x) : v(x) {}
    RVal eval(Runtime&) override { return RVal::makeChar(v); }
};
class ExprString : public Expr {
public:
    string v;
    ExprString(const string& x) : v(x) {}
    RVal eval(Runtime&) override { return RVal::makeString(v); }
};
class ExprVar : public Expr {
public:
    string name;
    ExprVar(const string& n) : name(n) {}
    RVal eval(Runtime& rt) override;
    shared_ptr<Cell> evalLValue(Runtime& rt) override;
};
class ExprIndex : public Expr {
public:
    shared_ptr<Expr> base, index;
    ExprIndex(shared_ptr<Expr> b, shared_ptr<Expr> i) : base(b), index(i) {}
    RVal eval(Runtime& rt) override;
    shared_ptr<Cell> evalLValue(Runtime& rt) override;
};
class ExprUnary : public Expr {
public:
    string op;
    shared_ptr<Expr> e;
    ExprUnary(const string& o, shared_ptr<Expr> x) : op(o), e(x) {}
    RVal eval(Runtime& rt) override;
};
class ExprPostfix : public Expr {
public:
    string op;
    shared_ptr<Expr> e;
    ExprPostfix(const string& o, shared_ptr<Expr> x) : op(o), e(x) {}
    RVal eval(Runtime& rt) override;
};
class ExprBinary : public Expr {
public:
    string op;
    shared_ptr<Expr> l, r;
    ExprBinary(const string& o, shared_ptr<Expr> a, shared_ptr<Expr> b) : op(o), l(a), r(b) {}
    RVal eval(Runtime& rt) override;
};
class ExprAssign : public Expr {
public:
    string op;
    shared_ptr<Expr> lhs, rhs;
    ExprAssign(const string& o, shared_ptr<Expr> a, shared_ptr<Expr> b) : op(o), lhs(a), rhs(b) {}
    RVal eval(Runtime& rt) override;
};
class ExprTernary : public Expr {
public:
    shared_ptr<Expr> c, t, f;
    ExprTernary(shared_ptr<Expr> cc, shared_ptr<Expr> tt, shared_ptr<Expr> ff) : c(cc), t(tt), f(ff) {}
    RVal eval(Runtime& rt) override;
};
class ExprComma : public Expr {
public:
    shared_ptr<Expr> l, r;
    ExprComma(shared_ptr<Expr> a, shared_ptr<Expr> b) : l(a), r(b) {}
    RVal eval(Runtime& rt) override { l->eval(rt); return r->eval(rt); }
};
class ExprCall : public Expr {
public:
    string name;
    vector<shared_ptr<Expr>> args;
    ExprCall(const string& n, vector<shared_ptr<Expr>> a) : name(n), args(a) {}
    RVal eval(Runtime& rt) override;
};

struct Param {
    string type;
    string name;
    bool byRef = false;
    bool isArray = false;
    int arraySize = 0;
};
struct Function {
    string name;
    string retType;
    vector<Param> params;
    shared_ptr<Stmt> body;
    vector<pair<string,string>> localDecls;
};

struct Scope {
    unordered_map<string, shared_ptr<Cell>> vars;
};

class Runtime {
public:
    vector<shared_ptr<Scope>> scopes;
    unordered_map<string, shared_ptr<Function>> funcs;
    shared_ptr<Scope> globalScope;
    Runtime() {
        globalScope = make_shared<Scope>();
        scopes.push_back(globalScope);
    }
    shared_ptr<Cell> lookup(const string& name) {
        for (int i = (int)scopes.size() - 1; i >= 0; i--) {
            auto it = scopes[i]->vars.find(name);
            if (it != scopes[i]->vars.end()) return it->second;
        }
        return nullptr;
    }
    void declare(const string& name, const string& type, const RVal& val) {
        scopes.back()->vars[name] = make_shared<Cell>(type, val);
    }
    void declareAlias(const string& name, shared_ptr<Cell> cell) {
        scopes.back()->vars[name] = cell;
    }
    static bool truthy(const RVal& v) {
        switch (v.kind) {
            case ValKind::BOOL: return v.b;
            case ValKind::INT: return v.i != 0;
            case ValKind::FLOAT: return v.f != 0;
            case ValKind::CHAR: return v.c != 0;
            case ValKind::STRING: return !v.s.empty();
            case ValKind::ARRAY: return v.arr != nullptr;
            default: return false;
        }
    }
    static long long asInt(const RVal& v) {
        switch (v.kind) {
            case ValKind::INT: return v.i;
            case ValKind::FLOAT: return (long long)v.f;
            case ValKind::BOOL: return v.b ? 1 : 0;
            case ValKind::CHAR: return (long long)(unsigned char)v.c;
            default: return 0;
        }
    }
    static double asDouble(const RVal& v) {
        switch (v.kind) {
            case ValKind::INT: return (double)v.i;
            case ValKind::FLOAT: return v.f;
            case ValKind::BOOL: return v.b ? 1 : 0;
            case ValKind::CHAR: return (double)(unsigned char)v.c;
            default: return 0;
        }
    }
    static bool isNumeric(const RVal& v) {
        return v.kind == ValKind::INT || v.kind == ValKind::FLOAT || v.kind == ValKind::BOOL || v.kind == ValKind::CHAR;
    }
    static RVal defaultValue(const string& type) {
        if (type == "int") return RVal::makeInt(0);
        if (type == "float") return RVal::makeFloat(0.0);
        if (type == "bool") return RVal::makeBool(false);
        if (type == "char") return RVal::makeChar(0);
        if (type == "string") return RVal::makeString("");
        return RVal::makeVoid();
    }
    static RVal coerce(const string& type, const RVal& v) {
        if (type == "int") {
            if (v.kind == ValKind::INT) return v;
            if (v.kind == ValKind::FLOAT) return RVal::makeInt((long long)v.f);
            if (v.kind == ValKind::BOOL) return RVal::makeInt(v.b ? 1 : 0);
            if (v.kind == ValKind::CHAR) return RVal::makeInt((unsigned char)v.c);
            return RVal::makeInt(0);
        }
        if (type == "float") {
            if (v.kind == ValKind::FLOAT) return v;
            return RVal::makeFloat(asDouble(v));
        }
        if (type == "bool") {
            if (v.kind == ValKind::BOOL) return v;
            return RVal::makeBool(truthy(v));
        }
        if (type == "char") {
            if (v.kind == ValKind::CHAR) return v;
            return RVal::makeChar((char)asInt(v));
        }
        if (type == "string") {
            if (v.kind == ValKind::STRING) return v;
            if (v.kind == ValKind::CHAR) return RVal::makeString(string(1, v.c));
            if (v.kind == ValKind::INT) return RVal::makeString(to_string(v.i));
            return RVal::makeString("");
        }
        return v;
    }
    string format(const RVal& v) const {
        switch (v.kind) {
            case ValKind::INT: return to_string(v.i);
            case ValKind::FLOAT: {
                char buf[64];
                snprintf(buf, sizeof(buf), "%.3f", v.f);
                return string(buf);
            }
            case ValKind::BOOL: return v.b ? "true" : "false";
            case ValKind::CHAR: return string(1, v.c);
            case ValKind::STRING: return v.s;
            default: return "";
        }
    }
    string binaryValueString(const RVal& v) const {
        if (v.kind == ValKind::CHAR) return string(1, v.c);
        if (v.kind == ValKind::STRING) return v.s;
        return format(v);
    }
    RVal applyBinary(const string& op, const RVal& a, const RVal& b);
    void writeValue(const RVal& v) { cout << format(v); }
};

RVal ExprVar::eval(Runtime& rt) {
    auto c = rt.lookup(name);
    if (!c) throw RuntimeError("undefined identifier '" + name + "'");
    return c->val;
}
shared_ptr<Cell> ExprVar::evalLValue(Runtime& rt) {
    auto c = rt.lookup(name);
    if (!c) throw RuntimeError("undefined identifier '" + name + "'");
    return c;
}
RVal ExprIndex::eval(Runtime& rt) {
    auto c = evalLValue(rt);
    return c->val;
}
shared_ptr<Cell> ExprIndex::evalLValue(Runtime& rt) {
    RVal b = base->eval(rt);
    if (b.kind != ValKind::ARRAY || !b.arr) throw RuntimeError("not an array");
    long long idx = Runtime::asInt(index->eval(rt));
    if (idx < 0 || idx >= (long long)b.arr->elems.size()) throw RuntimeError("array index out of range");
    return b.arr->elems[(size_t)idx];
}

RVal Runtime::applyBinary(const string& op, const RVal& a, const RVal& b) {
    if (op == "+") {
        if (a.kind == ValKind::STRING || b.kind == ValKind::STRING) {
            return RVal::makeString(binaryValueString(a) + binaryValueString(b));
        }
        if (a.kind == ValKind::FLOAT || b.kind == ValKind::FLOAT)
            return RVal::makeFloat(asDouble(a) + asDouble(b));
        return RVal::makeInt(asInt(a) + asInt(b));
    }
    if (op == "-") {
        if (a.kind == ValKind::FLOAT || b.kind == ValKind::FLOAT)
            return RVal::makeFloat(asDouble(a) - asDouble(b));
        return RVal::makeInt(asInt(a) - asInt(b));
    }
    if (op == "*") {
        if (a.kind == ValKind::FLOAT || b.kind == ValKind::FLOAT)
            return RVal::makeFloat(asDouble(a) * asDouble(b));
        return RVal::makeInt(asInt(a) * asInt(b));
    }
    if (op == "/") {
        if (a.kind == ValKind::FLOAT || b.kind == ValKind::FLOAT) {
            double d = asDouble(b);
            if (d == 0) throw RuntimeError("division by zero");
            return RVal::makeFloat(asDouble(a) / d);
        }
        long long d = asInt(b);
        if (d == 0) throw RuntimeError("division by zero");
        return RVal::makeInt(asInt(a) / d);
    }
    if (op == "%") {
        long long d = asInt(b);
        if (d == 0) throw RuntimeError("division by zero");
        return RVal::makeInt(asInt(a) % d);
    }
    if (op == "<<" ) return RVal::makeInt(asInt(a) << asInt(b));
    if (op == ">>" ) return RVal::makeInt(asInt(a) >> asInt(b));
    if (op == "&") return RVal::makeInt(asInt(a) & asInt(b));
    if (op == "|") return RVal::makeInt(asInt(a) | asInt(b));
    if (op == "^") return RVal::makeInt(asInt(a) ^ asInt(b));
    if (op == "<" || op == "<=" || op == ">" || op == ">=" || op == "==" || op == "!=") {
        if (a.kind == ValKind::STRING || b.kind == ValKind::STRING) {
            string sa = a.kind == ValKind::STRING ? a.s : binaryValueString(a);
            string sb = b.kind == ValKind::STRING ? b.s : binaryValueString(b);
            if (op == "==") return RVal::makeBool(sa == sb);
            if (op == "!=") return RVal::makeBool(sa != sb);
            if (op == "<") return RVal::makeBool(sa < sb);
            if (op == "<=") return RVal::makeBool(sa <= sb);
            if (op == ">") return RVal::makeBool(sa > sb);
            return RVal::makeBool(sa >= sb);
        }
        double x = asDouble(a), y = asDouble(b);
        if (a.kind == ValKind::CHAR && b.kind == ValKind::CHAR) { x = (unsigned char)a.c; y = (unsigned char)b.c; }
        if (op == "<") return RVal::makeBool(x < y);
        if (op == "<=") return RVal::makeBool(x <= y);
        if (op == ">") return RVal::makeBool(x > y);
        if (op == ">=") return RVal::makeBool(x >= y);
        if (op == "==") return RVal::makeBool(x == y);
        return RVal::makeBool(x != y);
    }
    return RVal::makeVoid();
}

RVal ExprUnary::eval(Runtime& rt) {
    if (op == "!") {
        RVal v = e->eval(rt);
        return RVal::makeBool(!Runtime::truthy(v));
    }
    if (op == "++" || op == "--") {
        auto c = e->evalLValue(rt);
        RVal cur = c->val;
        RVal next;
        if (cur.kind == ValKind::FLOAT) next = RVal::makeFloat(op == "++" ? cur.f + 1 : cur.f - 1);
        else next = RVal::makeInt(op == "++" ? Runtime::asInt(cur) + 1 : Runtime::asInt(cur) - 1);
        c->val = Runtime::coerce(c->type, next);
        return c->val;
    }
    RVal v = e->eval(rt);
    if (op == "-") {
        if (v.kind == ValKind::FLOAT) return RVal::makeFloat(-v.f);
        return RVal::makeInt(-Runtime::asInt(v));
    }
    if (op == "+") {
        if (v.kind == ValKind::FLOAT) return v;
        return RVal::makeInt(Runtime::asInt(v));
    }
    if (op == "~") return RVal::makeInt(~Runtime::asInt(v));
    return v;
}
RVal ExprPostfix::eval(Runtime& rt) {
    auto c = e->evalLValue(rt);
    RVal old = c->val;
    RVal next;
    if (old.kind == ValKind::FLOAT) next = RVal::makeFloat(op == "++" ? old.f + 1 : old.f - 1);
    else next = RVal::makeInt(op == "++" ? Runtime::asInt(old) + 1 : Runtime::asInt(old) - 1);
    c->val = Runtime::coerce(c->type, next);
    return old;
}

RVal ExprBinary::eval(Runtime& rt) {
    if (op == "&&") {
        RVal lv = l->eval(rt);
        if (!Runtime::truthy(lv)) return RVal::makeBool(false);
        RVal rv = r->eval(rt);
        return RVal::makeBool(Runtime::truthy(rv));
    }
    if (op == "||") {
        RVal lv = l->eval(rt);
        if (Runtime::truthy(lv)) return RVal::makeBool(true);
        RVal rv = r->eval(rt);
        return RVal::makeBool(Runtime::truthy(rv));
    }
    RVal a = l->eval(rt);
    RVal b = r->eval(rt);
    return rt.applyBinary(op, a, b);
}
RVal ExprAssign::eval(Runtime& rt) {
    auto c = lhs->evalLValue(rt);
    if (op == "=") {
        RVal v = rhs->eval(rt);
        c->val = Runtime::coerce(c->type, v);
        return c->val;
    }
    string baseOp = op.substr(0, op.size() - 1);
    RVal v = rhs->eval(rt);
    RVal cur = c->val;
    RVal res = rt.applyBinary(baseOp, cur, v);
    c->val = Runtime::coerce(c->type, res);
    return c->val;
}
RVal ExprTernary::eval(Runtime& rt) {
    RVal cv = c->eval(rt);
    if (Runtime::truthy(cv)) return t->eval(rt);
    return f->eval(rt);
}
RVal ExprCall::eval(Runtime& rt) {
    auto it = rt.funcs.find(name);
    if (it == rt.funcs.end()) throw RuntimeError("undefined identifier '" + name + "'");
    auto fn = it->second;
    auto funcScope = make_shared<Scope>();
    for (size_t i = 0; i < fn->params.size(); i++) {
        Param& p = fn->params[i];
        if (i >= args.size()) break;
        if (p.isArray) {
            RVal av = args[i]->eval(rt);
            if (av.kind != ValKind::ARRAY) av = RVal::makeArray(nullptr);
            funcScope->vars[p.name] = make_shared<Cell>("array", av);
        } else if (p.byRef) {
            auto cell = args[i]->evalLValue(rt);
            funcScope->vars[p.name] = cell;
        } else {
            RVal av = args[i]->eval(rt);
            funcScope->vars[p.name] = make_shared<Cell>(p.type, Runtime::coerce(p.type, av));
        }
    }
    auto savedScopes = rt.scopes;
    rt.scopes.clear();
    rt.scopes.push_back(rt.globalScope);
    rt.scopes.push_back(funcScope);
    RVal result = Runtime::defaultValue(fn->retType);
    try {
        fn->body->exec(rt);
    } catch (ReturnSignal& rs) {
        result = Runtime::coerce(fn->retType, rs.val);
    } catch (...) {
        rt.scopes = savedScopes;
        throw;
    }
    rt.scopes = savedScopes;
    return result;
}

class StmtExpr : public Stmt {
public:
    shared_ptr<Expr> e;
    StmtExpr(shared_ptr<Expr> x) : e(x) {}
    void exec(Runtime& rt) override { e->eval(rt); }
};
class StmtEmpty : public Stmt {
public:
    void exec(Runtime&) override {}
};
class StmtBlock : public Stmt {
public:
    vector<shared_ptr<Stmt>> stmts;
    void exec(Runtime& rt) override {
        rt.scopes.push_back(make_shared<Scope>());
        try {
            for (auto& s : stmts) s->exec(rt);
        } catch (...) {
            rt.scopes.pop_back();
            throw;
        }
        rt.scopes.pop_back();
    }
};
struct Declarator {
    string name;
    string type;
    bool isArray = false;
    shared_ptr<Expr> sizeExpr;
    shared_ptr<Expr> init;
};
class StmtDecl : public Stmt {
public:
    vector<Declarator> decls;
    bool announce = false;
    void exec(Runtime& rt) override {
        for (auto& d : decls) {
            bool existed = rt.scopes.back()->vars.count(d.name) > 0;
            RVal val;
            if (d.isArray) {
                int sz = d.sizeExpr ? (int)Runtime::asInt(d.sizeExpr->eval(rt)) : 0;
                auto arr = make_shared<ArrayObj>();
                arr->elemType = d.type;
                arr->size = sz;
                for (int i = 0; i < sz; i++) {
                    arr->elems.push_back(make_shared<Cell>(d.type, Runtime::defaultValue(d.type)));
                }
                val = RVal::makeArray(arr);
                rt.declare(d.name, "array", val);
            } else {
                if (d.init) val = Runtime::coerce(d.type, d.init->eval(rt));
                else val = Runtime::defaultValue(d.type);
                rt.declare(d.name, d.type, val);
            }
            if (announce) {
                if (existed) cout << "New definition of " << d.name << " entered ...\n";
                else cout << "Definition of " << d.name << " entered ...\n";
            }
        }
    }
};
class StmtIf : public Stmt {
public:
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> thenS, elseS;
    void exec(Runtime& rt) override {
        if (Runtime::truthy(cond->eval(rt))) thenS->exec(rt);
        else if (elseS) elseS->exec(rt);
    }
};
class StmtWhile : public Stmt {
public:
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> body;
    void exec(Runtime& rt) override {
        while (Runtime::truthy(cond->eval(rt))) {
            try { body->exec(rt); }
            catch (ContinueSignal&) { continue; }
            catch (BreakSignal&) { break; }
        }
    }
};
class StmtDo : public Stmt {
public:
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> body;
    void exec(Runtime& rt) override {
        do {
            try { body->exec(rt); }
            catch (ContinueSignal&) {}
            catch (BreakSignal&) { break; }
        } while (Runtime::truthy(cond->eval(rt)));
    }
};
class StmtBreak : public Stmt {
public:
    void exec(Runtime&) override { throw BreakSignal{}; }
};
class StmtSwitch : public Stmt {
public:
    shared_ptr<Expr> selector;
    vector<shared_ptr<Expr>> tests;
    vector<vector<shared_ptr<Stmt>>> bodies;
    void exec(Runtime& rt) override {
        RVal sel = selector->eval(rt);
        int chosen = -1, def = -1;
        for (size_t i = 0; i < tests.size(); i++) {
            if (!tests[i]) { def = (int)i; continue; }
            RVal tv = tests[i]->eval(rt);
            if (chosen < 0 && Runtime::truthy(rt.applyBinary("==", sel, tv))) chosen = (int)i;
        }
        if (chosen < 0) chosen = def;
        if (chosen < 0) return;
        try {
            for (size_t i = (size_t)chosen; i < bodies.size(); i++)
                for (auto& s : bodies[i]) s->exec(rt);
        } catch (BreakSignal&) {}
    }
};
class StmtContinue : public Stmt {
public:
    void exec(Runtime&) override { throw ContinueSignal{}; }
};
class StmtFor : public Stmt {
public:
    shared_ptr<Stmt> init, step;
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> body;
    void exec(Runtime& rt) override {
        rt.scopes.push_back(make_shared<Scope>());
        try {
            if (init) init->exec(rt);
            while (!cond || Runtime::truthy(cond->eval(rt))) {
                try { body->exec(rt); }
                catch (ContinueSignal&) {}
                catch (BreakSignal&) { break; }
                if (step) step->exec(rt);
            }
        } catch (...) {
            rt.scopes.pop_back();
            throw;
        }
        rt.scopes.pop_back();
    }
};
class StmtReturn : public Stmt {
public:
    shared_ptr<Expr> e;
    void exec(Runtime& rt) override {
        RVal v = e ? e->eval(rt) : RVal::makeVoid();
        throw ReturnSignal{v};
    }
};
class StmtCout : public Stmt {
public:
    vector<shared_ptr<Expr>> items;
    void exec(Runtime& rt) override {
        for (auto& e : items) {
            RVal v = e->eval(rt);
            rt.writeValue(v);
        }
    }
};
class StmtCin : public Stmt {
public:
    vector<shared_ptr<Expr>> items;
    void exec(Runtime& rt) override {
        for (auto& e : items) {
            if (!(cin)) break;
            auto c = e->evalLValue(rt);
            if (c->type == "string") { string s; cin >> s; c->val = RVal::makeString(s); }
            else if (c->type == "float") { double d = 0; cin >> d; c->val = RVal::makeFloat(d); }
            else if (c->type == "bool") { int x = 0; cin >> x; c->val = RVal::makeBool(x != 0); }
            else if (c->type == "char") { char ch = 0; cin >> ch; c->val = RVal::makeChar(ch); }
            else { long long x = 0; cin >> x; c->val = RVal::makeInt(x); }
        }
    }
};
class StmtListAll : public Stmt {
public:
    void exec(Runtime& rt) override {
        vector<string> names;
        for (auto& kv : rt.globalScope->vars) names.push_back(kv.first);
        sort(names.begin(), names.end());
        for (auto& n : names) cout << n << "\n";
    }
};
class StmtListVar : public Stmt {
public:
    string name;
    StmtListVar(const string& n) : name(n) {}
    void exec(Runtime& rt) override {
        auto c = rt.lookup(name);
        if (c) {
            if (c->type == "array" && c->val.kind == ValKind::ARRAY && c->val.arr) {
                cout << c->val.arr->elemType << " " << name << "[ " << c->val.arr->size << " ] ;\n";
            } else {
                cout << c->type << " " << name << " ;\n";
            }
        }
    }
};

class Parser {
public:
    vector<Token> toks;
    size_t pos = 0;
    int baseLine = 0;
    int lastLine = 0;
    vector<unordered_map<string, string>> symScopes;
    set<string> keyWords = {"int","float","bool","string","char","void","if","else","while","for","return","true","false","cout","cin"};
    set<string> knownFuncs;
    Parser(vector<Token> t) : toks(std::move(t)) {
        symScopes.push_back({});
        knownFuncs.insert("ListAllVariables");
        knownFuncs.insert("ListVariable");
    }
    Token& cur() { return toks[pos]; }
    Token& look(int k) { size_t p = pos + k; if (p >= toks.size()) p = toks.size() - 1; return toks[p]; }
    bool isText(const string& s) { return cur().kind != TokKind::END && cur().text == s; }
    Token consume() { Token t = cur(); lastLine = t.line; if (pos + 1 < toks.size()) pos++; return t; }
    bool accept(const string& s) { if (isText(s)) { consume(); return true; } return false; }
    [[noreturn]] void errUnexpected() {
        Token t = cur();
        int ln = t.line - baseLine;
#if PROJECT == 2
        if (t.kind == TokKind::UNKNOWN)
            throw ParseError{"Line " + to_string(ln) + " : unrecognized token with first char : '" + t.text + "'", t.line};
        throw ParseError{"Line " + to_string(ln) + " : unexpected token : '" + (t.kind == TokKind::END ? string("EOF") : t.text) + "'", t.line};
#else
        throw ParseError{"Line " + to_string(ln) + " : unexpected token '" + (t.kind == TokKind::END ? string("EOF") : t.text) + "'", t.line};
#endif
    }
    [[noreturn]] void errUnexpected(const Token& t) {
        int ln = t.line - baseLine;
#if PROJECT == 2
        throw ParseError{"Line " + to_string(ln) + " : unexpected token : '" + (t.kind == TokKind::END ? string("EOF") : t.text) + "'", t.line};
#else
        throw ParseError{"Line " + to_string(ln) + " : unexpected token '" + (t.kind == TokKind::END ? string("EOF") : t.text) + "'", t.line};
#endif
    }
    [[noreturn]] void errUndefined(const string& name, int line) {
        int ln = line - baseLine;
#if PROJECT == 2
        throw ParseError{"Line " + to_string(ln) + " : undefined identifier : '" + name + "'", line};
#else
        throw ParseError{"Line " + to_string(ln) + " : undefined identifier '" + name + "'", line};
#endif
    }
    void expect(const string& s) { if (!accept(s)) errUnexpected(); }
    bool isTypeToken(const Token& t) {
        if (t.kind != TokKind::IDENT) return false;
        return t.text == "int" || t.text == "float" || t.text == "bool" || t.text == "string" || t.text == "char" || t.text == "void";
    }
    bool isKeywordName(const Token& t) {
        if (t.kind != TokKind::IDENT) return false;
        static const set<string> kw = {"int","float","bool","string","char","void","if","else","while","for",
            "do","switch","case","default","break","continue","return","true","false","cout","cin"};
        return kw.count(t.text) > 0;
    }
    void expectName(Token& out) {
        if (cur().kind != TokKind::IDENT || isKeywordName(cur())) errUnexpected();
        out = consume();
    }
    string parseType() {
        if (!isTypeToken(cur())) errUnexpected();
        return consume().text;
    }
    bool lookupSym(const string& name, string* typeOut = nullptr) {
        for (int i = (int)symScopes.size() - 1; i >= 0; i--) {
            auto it = symScopes[i].find(name);
            if (it != symScopes[i].end()) {
                if (typeOut) *typeOut = it->second;
                return true;
            }
        }
        return false;
    }
    void addSym(const string& name, const string& type) {
        symScopes.back()[name] = type;
    }
    bool isFunctionStart() {
        return isTypeToken(cur()) && look(1).kind == TokKind::IDENT && look(2).text == "(";
    }
    shared_ptr<Stmt> parseTopLevelItem(bool& isFunc, shared_ptr<Function>& outFunc, bool& isDone, bool& isListCommand, string& listVarName, bool& listAll) {
        isFunc = false; isDone = false; isListCommand = false; listAll = false;
        if (isFunctionStart()) {
            outFunc = parseFunction();
            isFunc = true;
            return nullptr;
        }
        if (isTypeToken(cur())) {
            return parseDecl(true);
        }
        if (cur().kind == TokKind::IDENT && cur().text == "Done" && look(1).text == "(") {
            consume(); expect("("); expect(")"); expect(";");
            isDone = true;
            return nullptr;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "ListAllVariables" && look(1).text == "(") {
            consume(); expect("("); expect(")"); expect(";");
            isListCommand = true; listAll = true;
            return nullptr;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "ListVariable" && look(1).text == "(") {
            consume(); expect("(");
            if (cur().kind != TokKind::STRING) errUnexpected();
            listVarName = consume().sval;
            expect(")"); expect(";");
            isListCommand = true; listAll = false;
            return nullptr;
        }
        return parseStatement();
    }
    shared_ptr<Function> parseFunction() {
        shared_ptr<Function> fn = make_shared<Function>();
        fn->retType = parseType();
        if (cur().kind != TokKind::IDENT || isKeywordName(cur())) errUnexpected();
        fn->name = consume().text;
        expect("(");
        if (!isText(")")) {
            while (true) {
                Param p;
                p.type = parseType();
                if (accept("&")) p.byRef = true;
                Token nm;
                expectName(nm);
                p.name = nm.text;
                if (accept("[")) {
                    p.isArray = true;
                    if (!isText("]")) {
                        parseExpr();
                    }
                    expect("]");
                }
                fn->params.push_back(p);
                if (accept(",")) continue;
                break;
            }
        }
        expect(")");
        knownFuncs.insert(fn->name);
        symScopes.push_back({});
        for (auto& p : fn->params) addSym(p.name, p.isArray ? "array" : p.type);
        try {
            auto body = parseBlock(false);
            fn->body = body;
            collectLocals(body, fn->localDecls);
        } catch (...) {
            symScopes.pop_back();
            knownFuncs.erase(fn->name);
            throw;
        }
        symScopes.pop_back();
        return fn;
    }
    void collectLocals(shared_ptr<Stmt> s, vector<pair<string,string>>& out) {
        if (!s) return;
        if (auto d = dynamic_pointer_cast<StmtDecl>(s)) {
            for (auto& dec : d->decls) out.push_back({dec.name, dec.isArray ? string("array") : dec.type});
        } else if (auto b = dynamic_pointer_cast<StmtBlock>(s)) {
            for (auto& x : b->stmts) collectLocals(x, out);
        } else if (auto i = dynamic_pointer_cast<StmtIf>(s)) {
            collectLocals(i->thenS, out);
            collectLocals(i->elseS, out);
        } else if (auto w = dynamic_pointer_cast<StmtWhile>(s)) {
            collectLocals(w->body, out);
        } else if (auto f = dynamic_pointer_cast<StmtFor>(s)) {
            collectLocals(f->init, out);
            collectLocals(f->body, out);
        }
    }
    shared_ptr<Stmt> parseBlock(bool pushScope) {
        expect("{");
        if (pushScope) symScopes.push_back({});
        auto blk = make_shared<StmtBlock>();
        try {
            while (!isText("}") && cur().kind != TokKind::END) {
                blk->stmts.push_back(parseStatement());
            }
        } catch (...) {
            if (pushScope) symScopes.pop_back();
            throw;
        }
        expect("}");
        if (pushScope) symScopes.pop_back();
        return blk;
    }
    shared_ptr<Stmt> parseDecl(bool announce, bool consumeSemi = true) {
        auto st = make_shared<StmtDecl>();
        st->announce = announce;
        string type = parseType();
        while (true) {
            Declarator d;
            d.type = type;
            Token nm;
            expectName(nm);
            d.name = nm.text;
            if (accept("[")) {
                d.isArray = true;
                if (!isText("]")) d.sizeExpr = parseExpr();
                expect("]");
            }
            if (accept("=")) {
                d.init = parseExpr();
            }
            addSym(d.name, d.isArray ? "array" : type);
            st->decls.push_back(d);
            if (accept(",")) continue;
            break;
        }
        if (consumeSemi) expect(";");
        return st;
    }
    shared_ptr<Stmt> parseStatement() {
        if (isText("{")) return parseBlock(true);
        if (isTypeToken(cur())) return parseDecl(false);
        if (accept(";")) return make_shared<StmtEmpty>();
        if (cur().kind == TokKind::IDENT && cur().text == "if") {
            consume(); expect("(");
            auto cond = parseCommaExpr();
            expect(")");
            auto st = make_shared<StmtIf>();
            st->cond = cond;
            st->thenS = parseStatement();
            if (cur().kind == TokKind::IDENT && cur().text == "else") {
                consume();
                st->elseS = parseStatement();
            }
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "while") {
            consume(); expect("(");
            auto cond = parseCommaExpr();
            expect(")");
            auto st = make_shared<StmtWhile>();
            st->cond = cond;
            st->body = parseStatement();
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "switch") {
            consume(); expect("(");
            auto st = make_shared<StmtSwitch>();
            st->selector = parseCommaExpr();
            expect(")");
            expect("{");
            while (!isText("}") && cur().kind != TokKind::END) {
                shared_ptr<Expr> test;
                if (cur().kind == TokKind::IDENT && cur().text == "case") {
                    consume();
                    test = parseExpr();
                    expect(":");
                } else if (cur().kind == TokKind::IDENT && cur().text == "default") {
                    consume();
                    expect(":");
                } else {
                    if (st->bodies.empty()) errUnexpected();
                    st->bodies.back().push_back(parseStatement());
                    continue;
                }
                st->tests.push_back(test);
                st->bodies.push_back({});
            }
            expect("}");
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "do") {
            consume();
            auto st = make_shared<StmtDo>();
            st->body = parseStatement();
            if (!(cur().kind == TokKind::IDENT && cur().text == "while")) errUnexpected();
            consume(); expect("(");
            st->cond = parseCommaExpr();
            expect(")");
            expect(";");
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "break") {
            consume(); expect(";");
            return make_shared<StmtBreak>();
        }
        if (cur().kind == TokKind::IDENT && cur().text == "continue") {
            consume(); expect(";");
            return make_shared<StmtContinue>();
        }
        if (cur().kind == TokKind::IDENT && cur().text == "for") {
            consume(); expect("(");
            symScopes.push_back({});
            auto st = make_shared<StmtFor>();
            try {
                if (!accept(";")) {
                    if (isTypeToken(cur())) { st->init = parseDeclNoSemi(); expect(";"); }
                    else { auto e = parseCommaExpr(); expect(";"); auto es = make_shared<StmtExpr>(e); st->init = es; }
                }
                if (!accept(";")) {
                    st->cond = parseCommaExpr();
                    expect(";");
                }
                if (!accept(")")) {
                    st->step = make_shared<StmtExpr>(parseCommaExpr());
                    expect(")");
                }
                st->body = parseStatement();
            } catch (...) {
                symScopes.pop_back();
                throw;
            }
            symScopes.pop_back();
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "return") {
            consume();
            auto st = make_shared<StmtReturn>();
            if (!accept(";")) {
                st->e = parseCommaExpr();
                expect(";");
            }
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "cout" && look(1).text == "<<") {
            consume();
            auto st = make_shared<StmtCout>();
            while (accept("<<")) {
                if (cur().kind == TokKind::IDENT && cur().text == "endl") {
                    consume();
                    st->items.push_back(make_shared<ExprString>("\n"));
                } else {
                    bool saved = stopAtShift;
                    stopAtShift = true;
                    auto e = parseExpr();
                    stopAtShift = saved;
                    st->items.push_back(e);
                }
            }
            expect(";");
            return st;
        }
        if (cur().kind == TokKind::IDENT && cur().text == "cin" && look(1).text == ">>") {
            consume();
            auto st = make_shared<StmtCin>();
            while (accept(">>")) {
                auto e = parseUnary();
                st->items.push_back(e);
            }
            expect(";");
            return st;
        }
        auto e = parseCommaExpr();
        expect(";");
        return make_shared<StmtExpr>(e);
    }
    shared_ptr<Stmt> parseDeclNoSemi() {
        return parseDecl(false, false);
    }
    bool stopAtShift = false;
    shared_ptr<Expr> parseExpr() { return parseAssign(); }
    shared_ptr<Expr> parseCommaExpr() {
        auto l = parseAssign();
        while (isText(",")) {
            consume();
            auto r = parseAssign();
            l = make_shared<ExprComma>(l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseAssign() {
        auto lhs = parseTernary();
        if (isText("=") || isText("+=") || isText("-=") || isText("*=") || isText("/=") || isText("%=")) {
            string op = consume().text;
            auto rhs = parseAssign();
            auto e = make_shared<ExprAssign>(op, lhs, rhs);
            e->line = lhs->line;
            return e;
        }
        return lhs;
    }
    shared_ptr<Expr> parseTernary() {
        auto c = parseOr();
        if (accept("?")) {
            auto t = parseCommaExpr();
            expect(":");
            auto f = parseAssign();
            return make_shared<ExprTernary>(c, t, f);
        }
        return c;
    }
    shared_ptr<Expr> parseOr() {
        auto l = parseAnd();
        while (isText("||")) {
            consume();
            auto r = parseAnd();
            l = make_shared<ExprBinary>("||", l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseAnd() {
        auto l = parseBitOr();
        while (isText("&&")) {
            consume();
            auto r = parseBitOr();
            l = make_shared<ExprBinary>("&&", l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseBitOr() {
        auto l = parseBitXor();
        while (isText("|")) {
            consume();
            auto r = parseBitXor();
            l = make_shared<ExprBinary>("|", l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseBitXor() {
        auto l = parseBitAnd();
        while (isText("^")) {
            consume();
            auto r = parseBitAnd();
            l = make_shared<ExprBinary>("^", l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseBitAnd() {
        auto l = parseEquality();
        while (isText("&")) {
            consume();
            auto r = parseEquality();
            l = make_shared<ExprBinary>("&", l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseEquality() {
        auto l = parseRel();
        while (isText("==") || isText("!=")) {
            string op = consume().text;
            auto r = parseRel();
            l = make_shared<ExprBinary>(op, l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseRel() {
        auto l = parseShift();
        while (isText("<") || isText("<=") || isText(">") || isText(">=")) {
            string op = consume().text;
            auto r = parseShift();
            l = make_shared<ExprBinary>(op, l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseShift() {
        auto l = parseAdd();
        while ((isText("<<") || isText(">>")) && !stopAtShift) {
            string op = consume().text;
            auto r = parseAdd();
            l = make_shared<ExprBinary>(op, l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseAdd() {
        auto l = parseMul();
        while (isText("+") || isText("-")) {
            string op = consume().text;
            auto r = parseMul();
            l = make_shared<ExprBinary>(op, l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseMul() {
        auto l = parseUnary();
        while (isText("*") || isText("/") || isText("%")) {
            string op = consume().text;
            auto r = parseUnary();
            l = make_shared<ExprBinary>(op, l, r);
        }
        return l;
    }
    shared_ptr<Expr> parseUnary() {
        if (isText("!") || isText("-") || isText("+") || isText("~") || isText("++") || isText("--")) {
            string op = consume().text;
            auto e = parseUnary();
            return make_shared<ExprUnary>(op, e);
        }
        return parsePostfix();
    }
    shared_ptr<Expr> parsePostfix() {
        auto e = parsePrimary();
        while (true) {
            if (accept("[")) {
                bool saved = stopAtShift;
                stopAtShift = false;
                auto idx = parseExpr();
                stopAtShift = saved;
                expect("]");
                e = make_shared<ExprIndex>(e, idx);
            } else if (isText("++") || isText("--")) {
                string op = consume().text;
                e = make_shared<ExprPostfix>(op, e);
            } else {
                break;
            }
        }
        return e;
    }
    shared_ptr<Expr> parsePrimary() {
        Token t = cur();
        if (t.kind == TokKind::INT) { consume(); return make_shared<ExprInt>(t.ival); }
        if (t.kind == TokKind::FLOAT) { consume(); return make_shared<ExprFloat>(t.fval); }
        if (t.kind == TokKind::STRING) { consume(); return make_shared<ExprString>(t.sval); }
        if (t.kind == TokKind::CHAR) { consume(); return make_shared<ExprChar>(t.cval); }
        if (isText("(")) {
            consume();
            bool saved = stopAtShift;
            stopAtShift = false;
            auto e = parseCommaExpr();
            stopAtShift = saved;
            expect(")");
            return e;
        }
        if (t.kind == TokKind::IDENT) {
            if (t.text == "true") { consume(); return make_shared<ExprBool>(true); }
            if (t.text == "false") { consume(); return make_shared<ExprBool>(false); }
            if (t.text == "cout" || t.text == "cin" || t.text == "else" || t.text == "if" ||
                t.text == "while" || t.text == "for" || t.text == "return" || t.text == "do" ||
                t.text == "break" || t.text == "continue" || t.text == "switch" ||
                t.text == "case" || t.text == "default" || isTypeToken(t)) errUnexpected();
            string name = t.text;
            int line = t.line;
            if (look(1).text == "(") {
                consume(); consume();
                vector<shared_ptr<Expr>> args;
                if (!isText(")")) {
                    while (true) {
                        bool saved = stopAtShift; stopAtShift = false;
                        args.push_back(parseExpr());
                        stopAtShift = saved;
                        if (accept(",")) continue;
                        break;
                    }
                }
                expect(")");
                if (!knownFuncs.count(name) && !lookupSym(name)) errUndefined(name, line);
                return make_shared<ExprCall>(name, args);
            }
            consume();
            if (!lookupSym(name)) errUndefined(name, line);
            return make_shared<ExprVar>(name);
        }
        errUnexpected();
    }
};

struct P1Error {
    string msg;
    int line;
    P1Error(const string& m, int l) : msg(m), line(l) {}
};

class Calculator;

struct P1Node {
    virtual ~P1Node() {}
    virtual RVal eval(Calculator& c) = 0;
};

struct P1Lit : P1Node {
    RVal val;
    P1Lit(const RVal& v) : val(v) {}
    RVal eval(Calculator& c) override;
};

struct P1Var : P1Node {
    string name;
    int line;
    P1Var(const string& n, int l) : name(n), line(l) {}
    RVal eval(Calculator& c) override;
};

struct P1Assign : P1Node {
    string name;
    unique_ptr<P1Node> rhs;
    P1Assign(const string& n, unique_ptr<P1Node> r) : name(n), rhs(std::move(r)) {}
    RVal eval(Calculator& c) override;
};

struct P1AssignOp : P1Node {
    string name, op;
    int line;
    unique_ptr<P1Node> rhs;
    P1AssignOp(const string& n, const string& o, int l, unique_ptr<P1Node> r)
        : name(n), op(o), line(l), rhs(std::move(r)) {}
    RVal eval(Calculator& c) override;
};

struct P1Inc : P1Node {
    string op;
    bool prefix;
    unique_ptr<P1Node> child;
    P1Inc(const string& o, bool pre, unique_ptr<P1Node> ch)
        : op(o), prefix(pre), child(std::move(ch)) {}
    RVal eval(Calculator& c) override;
};

struct P1Unary : P1Node {
    string op;
    unique_ptr<P1Node> child;
    P1Unary(const string& o, unique_ptr<P1Node> ch) : op(o), child(std::move(ch)) {}
    RVal eval(Calculator& c) override;
};

struct P1Binary : P1Node {
    string op;
    unique_ptr<P1Node> l, r;
    P1Binary(const string& o, unique_ptr<P1Node> a, unique_ptr<P1Node> b)
        : op(o), l(std::move(a)), r(std::move(b)) {}
    RVal eval(Calculator& c) override;
};

struct P1Ternary : P1Node {
    unique_ptr<P1Node> cond, t, f;
    P1Ternary(unique_ptr<P1Node> a, unique_ptr<P1Node> b, unique_ptr<P1Node> d)
        : cond(std::move(a)), t(std::move(b)), f(std::move(d)) {}
    RVal eval(Calculator& c) override;
};

class Calculator {
public:
    vector<Token> toks;
    size_t pos = 0;
    unordered_map<string, RVal> vars;
    Runtime rt;
    Calculator(vector<Token> t) : toks(std::move(t)) {}
    Token& cur() { return toks[pos]; }
    bool atEnd() { return cur().kind == TokKind::END; }
    Token consume() { Token t = cur(); if (pos + 1 < toks.size()) pos++; return t; }
    bool isSym(const string& s) { return cur().kind == TokKind::SYMBOL && cur().text == s; }
    bool accept(const string& s) { if (isSym(s)) { consume(); return true; } return false; }
    [[noreturn]] void unexpected() {
        Token t = cur();
        static const set<string> allowed = {
            "+","-","*","/","(",")","<","<=",">",">=","==","!=","&&","||","!",
            "=",":=",":",":",";","?","++","--"
        };
        if (t.kind == TokKind::UNKNOWN) throw P1Error("Unrecognized token with first char : '" + t.text + "'", t.line);
        if (t.kind == TokKind::SYMBOL && !allowed.count(t.text))
            throw P1Error("Unrecognized token with first char : '" + t.text + "'", t.line);
        throw P1Error("Unexpected token : '" + (t.kind == TokKind::END ? string("EOF") : t.text) + "'", t.line);
    }
    void expect(const string& s) { if (!accept(s)) unexpected(); }
    string fmt(const RVal& v) {
        if (v.kind == ValKind::INT) return to_string(v.i);
        if (v.kind == ValKind::FLOAT) {
            char buf[64];
            snprintf(buf, sizeof(buf), "%.3f", v.f);
            return string(buf);
        }
        if (v.kind == ValKind::BOOL) return v.b ? "true" : "false";
        if (v.kind == ValKind::CHAR) return string(1, v.c);
        if (v.kind == ValKind::STRING) return v.s;
        return "";
    }
    void handleError(const string& msg, int line) {
        cout << msg << "\n";
        while (!atEnd() && cur().line <= line) consume();
    }
    void run() {
        cout << "Program starts...\n";
        while (!atEnd()) {
            cout << "> ";
            if (cur().kind == TokKind::IDENT && cur().text == "quit") {
                cout << "Program exits...\n";
                return;
            }
            int stmtLine = cur().line;
            try {
                unique_ptr<P1Node> node = parseAssign();
                if (!isSym(";")) unexpected();
                RVal v = node->eval(*this);
                consume();
                cout << fmt(v) << "\n";
            } catch (P1Error& e) {
                handleError(e.msg, e.line);
            } catch (RuntimeError& re) {
                cout << re.msg << "\n";
                while (!atEnd() && cur().line <= stmtLine) consume();
            }
        }
    }
    unique_ptr<P1Node> parseAssign() {
        if (cur().kind == TokKind::IDENT && toks.size() > pos + 1) {
            const string& nx = toks[pos+1].text;
            if (nx == ":=" || nx == "+=" || nx == "-=" || nx == "*=" || nx == "/=" || nx == "%=") {
                Token nt = cur();
                string name = consume().text;
                string op = consume().text;
                unique_ptr<P1Node> v = parseAssign();
                if (op == ":=") return make_unique<P1Assign>(name, std::move(v));
                return make_unique<P1AssignOp>(name, op.substr(0, 1), nt.line, std::move(v));
            }
        }
        return parseTernary();
    }
    unique_ptr<P1Node> parseTernary() {
        unique_ptr<P1Node> c = parseOr();
        if (accept("?")) {
            unique_ptr<P1Node> t = parseAssign();
            expect(":");
            unique_ptr<P1Node> f = parseAssign();
            return make_unique<P1Ternary>(std::move(c), std::move(t), std::move(f));
        }
        return c;
    }
    unique_ptr<P1Node> parseOr() {
        unique_ptr<P1Node> l = parseAnd();
        while (isSym("||")) {
            consume();
            unique_ptr<P1Node> r = parseAnd();
            l = make_unique<P1Binary>("||", std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseAnd() {
        unique_ptr<P1Node> l = parseEq();
        while (isSym("&&")) {
            consume();
            unique_ptr<P1Node> r = parseEq();
            l = make_unique<P1Binary>("&&", std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseEq() {
        unique_ptr<P1Node> l = parseRel();
        while (isSym("==") || isSym("!=") || isSym("=")) {
            string op = consume().text;
            if (op == "=") op = "==";
            unique_ptr<P1Node> r = parseRel();
            l = make_unique<P1Binary>(op, std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseRel() {
        unique_ptr<P1Node> l = parseAdd();
        while (isSym("<") || isSym("<=") || isSym(">") || isSym(">=")) {
            string op = consume().text;
            unique_ptr<P1Node> r = parseAdd();
            l = make_unique<P1Binary>(op, std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseAdd() {
        unique_ptr<P1Node> l = parseMul();
        while (isSym("+") || isSym("-")) {
            string op = consume().text;
            unique_ptr<P1Node> r = parseMul();
            l = make_unique<P1Binary>(op, std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseMul() {
        unique_ptr<P1Node> l = parseUnary();
        while (isSym("*") || isSym("/")) {
            string op = consume().text;
            unique_ptr<P1Node> r = parseUnary();
            l = make_unique<P1Binary>(op, std::move(l), std::move(r));
        }
        return l;
    }
    unique_ptr<P1Node> parseUnary() {
        if (isSym("!") || isSym("-") || isSym("+")) {
            string op = consume().text;
            unique_ptr<P1Node> v = parseUnary();
            return make_unique<P1Unary>(op, std::move(v));
        }
        if (isSym("++") || isSym("--")) {
            string op = consume().text;
            unique_ptr<P1Node> v = parseUnary();
            return make_unique<P1Inc>(op, true, std::move(v));
        }
        unique_ptr<P1Node> v = parsePrimary();
        while (isSym("++") || isSym("--")) {
            string op = consume().text;
            v = make_unique<P1Inc>(op, false, std::move(v));
        }
        return v;
    }
    unique_ptr<P1Node> parsePrimary() {
        Token t = cur();
        if (t.kind == TokKind::INT) { consume(); return make_unique<P1Lit>(RVal::makeInt(t.ival)); }
        if (t.kind == TokKind::FLOAT) { consume(); return make_unique<P1Lit>(RVal::makeFloat(t.fval)); }
        if (t.kind == TokKind::STRING) { consume(); return make_unique<P1Lit>(RVal::makeString(t.sval)); }
        if (t.kind == TokKind::CHAR) { consume(); return make_unique<P1Lit>(RVal::makeChar(t.cval)); }
        if (isSym("(")) {
            consume();
            unique_ptr<P1Node> v = parseAssign();
            expect(")");
            return v;
        }
        if (t.kind == TokKind::IDENT) {
            if (t.text == "true" || t.text == "false") {
                bool b = t.text == "true";
                consume();
                return make_unique<P1Lit>(RVal::makeBool(b));
            }
            string name = t.text;
            int line = t.line;
            consume();
            return make_unique<P1Var>(name, line);
        }
        unexpected();
    }
};

RVal P1Lit::eval(Calculator& c) { return val; }
RVal P1Var::eval(Calculator& c) {
    auto it = c.vars.find(name);
    if (it == c.vars.end()) throw P1Error("Undefined identifier : '" + name + "'", line);
    return it->second;
}
RVal P1Assign::eval(Calculator& c) {
    RVal v = rhs->eval(c);
    c.vars[name] = v;
    return v;
}
RVal P1AssignOp::eval(Calculator& c) {
    auto it = c.vars.find(name);
    if (it == c.vars.end()) throw P1Error("Undefined identifier : '" + name + "'", line);
    RVal r = rhs->eval(c);
    RVal res = c.rt.applyBinary(op, it->second, r);
    c.vars[name] = res;
    return res;
}
RVal P1Inc::eval(Calculator& c) {
    P1Var* var = dynamic_cast<P1Var*>(child.get());
    if (!var) return child->eval(c);
    auto it = c.vars.find(var->name);
    if (it == c.vars.end()) throw P1Error("Undefined identifier : '" + var->name + "'", var->line);
    RVal old = it->second;
    RVal nv = c.rt.applyBinary(op == "++" ? "+" : "-", old, RVal::makeInt(1));
    c.vars[var->name] = nv;
    return prefix ? nv : old;
}
RVal P1Unary::eval(Calculator& c) {
    RVal v = child->eval(c);
    if (op == "!") return RVal::makeBool(!Runtime::truthy(v));
    if (op == "-") {
        if (v.kind == ValKind::FLOAT) return RVal::makeFloat(-v.f);
        return RVal::makeInt(-Runtime::asInt(v));
    }
    return v;
}
RVal P1Binary::eval(Calculator& c) {
    if (op == "&&") {
        RVal a = l->eval(c);
        if (!Runtime::truthy(a)) return RVal::makeBool(false);
        RVal b = r->eval(c);
        return RVal::makeBool(Runtime::truthy(b));
    }
    if (op == "||") {
        RVal a = l->eval(c);
        if (Runtime::truthy(a)) return RVal::makeBool(true);
        RVal b = r->eval(c);
        return RVal::makeBool(Runtime::truthy(b));
    }
    RVal a = l->eval(c);
    RVal b = r->eval(c);
    return c.rt.applyBinary(op, a, b);
}
RVal P1Ternary::eval(Calculator& c) {
    if (Runtime::truthy(cond->eval(c))) return t->eval(c);
    return f->eval(c);
}

class Interpreter {
public:
    Parser parser;
    Runtime rt;
    bool done = false;
    Interpreter(vector<Token> toks) : parser(std::move(toks)) {}
    void recoverError(int errLine) {
        while (parser.cur().kind != TokKind::END && parser.cur().line <= errLine) parser.consume();
        parser.baseLine = parser.lastLine;
    }
    bool isText(const string& s) { return parser.isText(s); }
    void run() {
#if PROJECT == 1
        runProject1();
        return;
#else
        cout << "Our-C running ...\n";
        while (parser.cur().kind != TokKind::END && !done) {
            cout << "> ";
            try {
                bool isFunc = false, isDone = false, isList = false, listAll = false;
                string listVar;
                shared_ptr<Function> fn;
                shared_ptr<Stmt> st = parser.parseTopLevelItem(isFunc, fn, isDone, isList, listVar, listAll);
                if (isDone) {
#if PROJECT == 2
                    cout << "Our-C exited ...\n";
#else
                    cout << "Our-C exited ...\n";
#endif
                    done = true;
                    break;
                }
                if (isList) {
                    if (listAll) StmtListAll().exec(rt);
                    else StmtListVar(listVar).exec(rt);
                    cout << "Statement executed ...\n";
                    parser.baseLine = parser.lastLine;
                    continue;
                }
                if (isFunc) {
                    rt.funcs[fn->name] = fn;
                    cout << "Definition of " << fn->name << "() entered ...\n";
                    parser.baseLine = parser.lastLine;
                    continue;
                }
                if (auto d = dynamic_pointer_cast<StmtDecl>(st)) {
                    d->exec(rt);
                    parser.baseLine = parser.lastLine;
                    continue;
                }
                if (PROJECT == 2) {
                    cout << "Statement executed ...\n";
                } else {
                    try {
                        st->exec(rt);
                        cout << "Statement executed ...\n";
                    } catch (RuntimeError& re) {
                        cout << re.msg << "\n";
                        cout << "Statement executed ...\n";
                    }
                }
                parser.baseLine = parser.lastLine;
            } catch (ParseError& pe) {
                int errLine = pe.line;
                cout << pe.msg << "\n";
                recoverError(errLine);
            } catch (RuntimeError& re) {
                cout << re.msg << "\n";
                cout << "Statement executed ...\n";
                parser.baseLine = parser.lastLine;
            } catch (DoneSignal&) {
                done = true;
            }
        }
#endif
    }
    void runProject1() {
        Calculator calc(std::move(parser.toks));
        calc.run();
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    cout << unitbuf;
    string first;
    getline(cin, first);
    string rest((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    Lexer lex;
    vector<Token> toks = lex.tokenize(rest);
    Interpreter interp(std::move(toks));
    interp.run();
    return 0;
}








