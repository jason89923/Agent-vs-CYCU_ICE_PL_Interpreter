#define PROJECT 2

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <set>
#include <memory>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

using namespace std;

#if PROJECT == 1

class CError : public exception {
public:
    string msg;
    explicit CError(const string& m) : msg(m) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

enum class CTokenType {
    END, INT_NUM, FLOAT_NUM, IDENT,
    PLUS, MINUS, MUL, DIV,
    LPAREN, RPAREN, SEMI, ASSIGN,
    EQ, NEQ, LT, GT, LE, GE
};

struct CToken {
    CTokenType type = CTokenType::END;
    string text;
    bool isFloat = false;
    long long intVal = 0;
    double floatVal = 0;
};

class C1Lexer {
public:
    string src;
    size_t pos = 0;
    bool hasPeek = false;
    CToken peekTok;
    CTokenType peekType = CTokenType::END;

    explicit C1Lexer(string s) : src(std::move(s)) {}

    void skipSpaceAndComments() {
        while (pos < src.size()) {
            char c = src[pos];
            if (isspace((unsigned char)c)) { ++pos; continue; }
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                pos += 2;
                while (pos < src.size() && src[pos] != '\n') ++pos;
                continue;
            }
            break;
        }
    }

    void skipRestOfLine() {
        hasPeek = false;
        while (pos < src.size() && src[pos] != '\n') ++pos;
        if (pos < src.size() && src[pos] == '\n') ++pos;
    }

private:
    CToken readToken() {
        skipSpaceAndComments();
        if (pos >= src.size()) return CToken{CTokenType::END, ""};
        char c = src[pos];
        if (isalpha((unsigned char)c)) {
            size_t st = pos;
            while (pos < src.size() && (isalnum((unsigned char)src[pos]) || src[pos] == '_')) ++pos;
            return CToken{CTokenType::IDENT, src.substr(st, pos - st)};
        }
        if (isdigit((unsigned char)c) || (c == '.' && pos + 1 < src.size() && isdigit((unsigned char)src[pos + 1]))) {
            size_t st = pos;
            bool dot = false;
            if (src[pos] == '.') {
                dot = true; ++pos;
                while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
            } else {
                while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
                if (pos < src.size() && src[pos] == '.') {
                    dot = true; ++pos;
                    while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
                }
            }
            string txt = src.substr(st, pos - st);
            if (dot) {
                double d = strtod(txt.c_str(), nullptr);
                return CToken{CTokenType::FLOAT_NUM, txt, true, 0, d};
            }
            long long v = strtoll(txt.c_str(), nullptr, 10);
            return CToken{CTokenType::INT_NUM, txt, false, v, 0};
        }
        if (c == '+') { ++pos; return CToken{CTokenType::PLUS, "+"}; }
        if (c == '-') { ++pos; return CToken{CTokenType::MINUS, "-"}; }
        if (c == '*') { ++pos; return CToken{CTokenType::MUL, "*"}; }
        if (c == '/') { ++pos; return CToken{CTokenType::DIV, "/"}; }
        if (c == '(') { ++pos; return CToken{CTokenType::LPAREN, "("}; }
        if (c == ')') { ++pos; return CToken{CTokenType::RPAREN, ")"}; }
        if (c == ';') { ++pos; return CToken{CTokenType::SEMI, ";"}; }
        if (c == ':') {
            if (pos + 1 < src.size() && src[pos + 1] == '=') {
                pos += 2;
                return CToken{CTokenType::ASSIGN, ":="};
            }
            throw CError(string("Unrecognized token with first char : '") + c + "'");
        }
        if (c == '=') { ++pos; return CToken{CTokenType::EQ, "="}; }
        if (c == '<') {
            if (pos + 1 < src.size() && src[pos + 1] == '>') { pos += 2; return CToken{CTokenType::NEQ, "<>"}; }
            if (pos + 1 < src.size() && src[pos + 1] == '=') { pos += 2; return CToken{CTokenType::LE, "<="}; }
            ++pos; return CToken{CTokenType::LT, "<"};
        }
        if (c == '>') {
            if (pos + 1 < src.size() && src[pos + 1] == '=') { pos += 2; return CToken{CTokenType::GE, ">="}; }
            ++pos; return CToken{CTokenType::GT, ">"};
        }
        throw CError(string("Unrecognized token with first char : '") + c + "'");
    }

public:
    CToken peek() {
        if (!hasPeek) {
            peekTok = readToken();
            peekType = peekTok.type;
            hasPeek = true;
        }
        return peekTok;
    }
    CToken next() {
        if (hasPeek) { hasPeek = false; return peekTok; }
        return readToken();
    }
};

class C1Value {
public:
    bool isFloat = false;
    bool isBool = false;
    bool boolVal = false;
    long long intVal = 0;
    double floatVal = 0;

    static C1Value makeInt(long long v) { C1Value x; x.intVal = v; return x; }
    static C1Value makeFloat(double v) { C1Value x; x.isFloat = true; x.floatVal = v; return x; }
    static C1Value makeBool(bool v) { C1Value x; x.isBool = true; x.boolVal = v; return x; }

    double asDouble() const { return isFloat ? floatVal : (double)intVal; }
    string toString() const {
        if (isBool) return boolVal ? "true" : "false";
        if (isFloat) {
            char buf[128];
            snprintf(buf, sizeof(buf), "%.3f", floatVal);
            return string(buf);
        }
        return to_string(intVal);
    }
};

class C1Expr {
public:
    virtual ~C1Expr() {}
    virtual C1Value eval(map<string, C1Value>& vars) = 0;
};

class C1NumberExpr : public C1Expr {
public:
    C1Value val;
    explicit C1NumberExpr(C1Value v) : val(std::move(v)) {}
    C1Value eval(map<string, C1Value>&) override { return val; }
};

class C1VarExpr : public C1Expr {
public:
    string name;
    explicit C1VarExpr(string n) : name(std::move(n)) {}
    C1Value eval(map<string, C1Value>& vars) override {
        auto it = vars.find(name);
        if (it == vars.end()) throw CError("Undefined identifier : '" + name + "'");
        return it->second;
    }
};

class C1UnaryExpr : public C1Expr {
public:
    char op;
    shared_ptr<C1Expr> operand;
    C1UnaryExpr(char o, shared_ptr<C1Expr> e) : op(o), operand(std::move(e)) {}
    C1Value eval(map<string, C1Value>& vars) override {
        C1Value v = operand->eval(vars);
        if (op == '+') return v;
        if (op == '-') {
            if (v.isFloat) return C1Value::makeFloat(-v.floatVal);
            return C1Value::makeInt(-v.intVal);
        }
        throw CError("Error");
    }
};

class C1BinaryExpr : public C1Expr {
public:
    CTokenType op;
    shared_ptr<C1Expr> lhs, rhs;
    C1BinaryExpr(CTokenType o, shared_ptr<C1Expr> l, shared_ptr<C1Expr> r)
        : op(o), lhs(std::move(l)), rhs(std::move(r)) {}
    C1Value eval(map<string, C1Value>& vars) override {
        if (op == CTokenType::EQ || op == CTokenType::NEQ || op == CTokenType::LT ||
            op == CTokenType::GT || op == CTokenType::LE || op == CTokenType::GE) {
            C1Value a = lhs->eval(vars);
            C1Value b = rhs->eval(vars);
            bool useTol = a.isFloat || b.isFloat;
            double x = a.asDouble(), y = b.asDouble();
            const double eps = 0.0001;
            bool equal = useTol ? (fabs(x - y) <= eps) : (x == y);
            bool res = false;
            switch (op) {
                case CTokenType::EQ: res = equal; break;
                case CTokenType::NEQ: res = !equal; break;
                case CTokenType::LT: res = useTol ? (y - x > eps) : (x < y); break;
                case CTokenType::GT: res = useTol ? (x - y > eps) : (x > y); break;
                case CTokenType::LE: res = equal || (useTol ? (y - x > eps) : (x < y)); break;
                case CTokenType::GE: res = equal || (useTol ? (x - y > eps) : (x > y)); break;
                default: break;
            }
            return C1Value::makeBool(res);
        }
        C1Value a = lhs->eval(vars);
        C1Value b = rhs->eval(vars);
        bool fl = a.isFloat || b.isFloat;
        double x = a.asDouble(), y = b.asDouble();
        if (op == CTokenType::PLUS) {
            if (fl) return C1Value::makeFloat(x + y);
            return C1Value::makeInt(a.intVal + b.intVal);
        }
        if (op == CTokenType::MINUS) {
            if (fl) return C1Value::makeFloat(x - y);
            return C1Value::makeInt(a.intVal - b.intVal);
        }
        if (op == CTokenType::MUL) {
            if (fl) return C1Value::makeFloat(x * y);
            return C1Value::makeInt(a.intVal * b.intVal);
        }
        if (op == CTokenType::DIV) {
            if (y == 0.0) throw CError("Error");
            if (!fl) {
                if (b.intVal != 0 && a.intVal % b.intVal == 0)
                    return C1Value::makeInt(a.intVal / b.intVal);
                return C1Value::makeFloat((double)a.intVal / (double)b.intVal);
            }
            return C1Value::makeFloat(x / y);
        }
        throw CError("Error");
    }
};

class C1AssignExpr : public C1Expr {
public:
    string name;
    shared_ptr<C1Expr> rhs;
    C1AssignExpr(string n, shared_ptr<C1Expr> r) : name(std::move(n)), rhs(std::move(r)) {}
    C1Value eval(map<string, C1Value>& vars) override {
        C1Value v = rhs->eval(vars);
        vars[name] = v;
        return v;
    }
};

class C1Parser {
public:
    C1Lexer& lex;
    map<string, C1Value>& vars;

    C1Parser(C1Lexer& l, map<string, C1Value>& v) : lex(l), vars(v) {}

    bool isBoolOp(CTokenType t) const {
        return t == CTokenType::EQ || t == CTokenType::NEQ || t == CTokenType::LT ||
               t == CTokenType::GT || t == CTokenType::LE || t == CTokenType::GE;
    }

    CToken expectToken(CTokenType tp) {
        CToken t = lex.next();
        if (t.type != tp) throw CError("Unexpected token : '" + t.text + "'");
        return t;
    }

    shared_ptr<C1Expr> parseFactor() {
        CToken t = lex.next();
        if (t.type == CTokenType::PLUS || t.type == CTokenType::MINUS) {
            char sign = t.text[0];
            CToken num = lex.next();
            if (num.type != CTokenType::INT_NUM && num.type != CTokenType::FLOAT_NUM)
                throw CError("Unexpected token : '" + num.text + "'");
            C1Value v = num.type == CTokenType::INT_NUM ? C1Value::makeInt(num.intVal)
                                                        : C1Value::makeFloat(num.floatVal);
            if (sign == '-') {
                if (v.isFloat) v.floatVal = -v.floatVal;
                else v.intVal = -v.intVal;
            }
            return make_shared<C1NumberExpr>(v);
        }
        if (t.type == CTokenType::INT_NUM) return make_shared<C1NumberExpr>(C1Value::makeInt(t.intVal));
        if (t.type == CTokenType::FLOAT_NUM) return make_shared<C1NumberExpr>(C1Value::makeFloat(t.floatVal));
        if (t.type == CTokenType::IDENT) {
            if (vars.find(t.text) == vars.end())
                throw CError("Undefined identifier : '" + t.text + "'");
            return make_shared<C1VarExpr>(t.text);
        }
        if (t.type == CTokenType::LPAREN) {
            auto e = parseArith();
            expectToken(CTokenType::RPAREN);
            return e;
        }
        throw CError("Unexpected token : '" + t.text + "'");
    }

    shared_ptr<C1Expr> parseTerm() {
        auto e = parseFactor();
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::MUL || p.type == CTokenType::DIV) {
                lex.next();
                auto r = parseFactor();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        return e;
    }

    shared_ptr<C1Expr> parseArith() {
        auto e = parseTerm();
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::PLUS || p.type == CTokenType::MINUS) {
                lex.next();
                auto r = parseTerm();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        return e;
    }

    shared_ptr<C1Expr> parseRestFromIdStart(const string& id) {
        if (vars.find(id) == vars.end())
            throw CError("Undefined identifier : '" + id + "'");
        shared_ptr<C1Expr> e = make_shared<C1VarExpr>(id);
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::MUL || p.type == CTokenType::DIV) {
                lex.next();
                auto r = parseFactor();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::PLUS || p.type == CTokenType::MINUS) {
                lex.next();
                auto r = parseTerm();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        CToken p = lex.peek();
        if (isBoolOp(p.type)) {
            lex.next();
            auto r = parseArith();
            e = make_shared<C1BinaryExpr>(p.type, e, r);
        }
        return e;
    }

    shared_ptr<C1Expr> parseNotIdStart() {
        auto e = parseTerm();
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::PLUS || p.type == CTokenType::MINUS) {
                lex.next();
                auto r = parseTerm();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        CToken p = lex.peek();
        if (isBoolOp(p.type)) {
            lex.next();
            auto r = parseArith();
            e = make_shared<C1BinaryExpr>(p.type, e, r);
        }
        return e;
    }

    // returns nullptr for quit
    shared_ptr<C1Expr> parseCommand(bool& isQuit) {
        isQuit = false;
        CToken t = lex.next();
        if (t.type == CTokenType::END) { isQuit = true; return nullptr; }
        if (t.type == CTokenType::IDENT && t.text == "quit") {
            isQuit = true;
            return nullptr;
        }
        shared_ptr<C1Expr> e;
        if (t.type == CTokenType::IDENT) {
            CToken p = lex.peek();
            if (p.type == CTokenType::ASSIGN) {
                lex.next();
                auto rhs = parseArith();
                e = make_shared<C1AssignExpr>(t.text, rhs);
            } else {
                bool validCont = p.type == CTokenType::PLUS || p.type == CTokenType::MINUS ||
                                 p.type == CTokenType::MUL || p.type == CTokenType::DIV ||
                                 p.type == CTokenType::SEMI || isBoolOp(p.type);
                if (!validCont)
                    throw CError("Unexpected token : '" + p.text + "'");
                e = parseRestFromIdStart(t.text);
            }
        } else if (t.type == CTokenType::INT_NUM) {
            auto first = make_shared<C1NumberExpr>(C1Value::makeInt(t.intVal));
            e = finishNotIdStart(first);
        } else if (t.type == CTokenType::FLOAT_NUM) {
            auto first = make_shared<C1NumberExpr>(C1Value::makeFloat(t.floatVal));
            e = finishNotIdStart(first);
        } else if (t.type == CTokenType::PLUS || t.type == CTokenType::MINUS) {
            char sign = t.text[0];
            CToken num = lex.next();
            if (num.type != CTokenType::INT_NUM && num.type != CTokenType::FLOAT_NUM)
                throw CError("Unexpected token : '" + num.text + "'");
            C1Value v = num.type == CTokenType::INT_NUM ? C1Value::makeInt(num.intVal)
                                                        : C1Value::makeFloat(num.floatVal);
            if (sign == '-') {
                if (v.isFloat) v.floatVal = -v.floatVal;
                else v.intVal = -v.intVal;
            }
            e = finishNotIdStart(make_shared<C1NumberExpr>(v));
        } else if (t.type == CTokenType::LPAREN) {
            auto first = parseArith();
            expectToken(CTokenType::RPAREN);
            e = finishNotIdStart(first);
        } else {
            throw CError("Unexpected token : '" + t.text + "'");
        }
        expectToken(CTokenType::SEMI);
        return e;
    }

    shared_ptr<C1Expr> finishNotIdStart(shared_ptr<C1Expr> first) {
        auto e = first;
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::MUL || p.type == CTokenType::DIV) {
                lex.next();
                auto r = parseFactor();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        while (true) {
            CToken p = lex.peek();
            if (p.type == CTokenType::PLUS || p.type == CTokenType::MINUS) {
                lex.next();
                auto r = parseTerm();
                e = make_shared<C1BinaryExpr>(p.type, e, r);
            } else break;
        }
        CToken p = lex.peek();
        if (isBoolOp(p.type)) {
            lex.next();
            auto r = parseArith();
            e = make_shared<C1BinaryExpr>(p.type, e, r);
        }
        return e;
    }
};

class C1App {
public:
    void run() {
        string data((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
        size_t nl = data.find('\n');
        if (nl != string::npos) data = data.substr(nl + 1);
        else data.clear();
        C1Lexer lex(data);
        map<string, C1Value> vars;
        C1Parser parser(lex, vars);
        cout << "Program starts...\n";
        while (true) {
            cout << "> ";
            try {
                bool quit = false;
                auto expr = parser.parseCommand(quit);
                if (quit) {
                    cout << "Program exits...\n";
                    break;
                }
                C1Value v = expr->eval(vars);
                cout << v.toString() << "\n";
            } catch (const CError& e) {
                cout << e.msg << "\n";
                lex.skipRestOfLine();
            } catch (const exception&) {
                cout << "Error\n";
                lex.skipRestOfLine();
            }
        }
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    C1App app;
    app.run();
    return 0;
}
#else

class C2Error : public exception {
public:
    string msg;
    int physLine = 0;
    explicit C2Error(const string& m, int pl = 0) : msg(m), physLine(pl) {}
    const char* what() const noexcept override { return msg.c_str(); }
    static C2Error lex(int line, char ch, int pl = 0) {
#if PROJECT == 2
        return C2Error("Line " + to_string(line) + " : unrecognized token with first char : '" + string(1, ch) + "'", pl);
#else
        return C2Error("Line " + to_string(line) + " : unrecognized token with first char '" + string(1, ch) + "'", pl);
#endif
    }
    static C2Error parseTok(int line, const string& tok, int pl = 0) {
#if PROJECT == 2
        return C2Error("Line " + to_string(line) + " : unexpected token : '" + tok + "'", pl);
#else
        return C2Error("Line " + to_string(line) + " : unexpected token '" + tok + "'", pl);
#endif
    }
    static C2Error undef(int line, const string& name, int pl = 0) {
#if PROJECT == 2
        return C2Error("Line " + to_string(line) + " : undefined identifier : '" + name + "'", pl);
#else
        return C2Error("Line " + to_string(line) + " : undefined identifier '" + name + "'", pl);
#endif
    }
};

class RuntimeErr : public exception {
public:
    string msg;
    explicit RuntimeErr(const string& m) : msg(m) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

enum class DType { INT, FLOAT, CHAR, BOOL, STRING, VOID };

struct Value;
struct ArrayData {
    DType elemType = DType::INT;
    int size = 0;
    vector<shared_ptr<Value>> elems;
};

struct Value {
    enum Kind { INT, FLOAT, CHAR, BOOL, STRING, ARRAY, VOIDV, COUT, CIN };
    Kind kind = INT;
    long long i = 0;
    double f = 0;
    char c = 0;
    bool b = false;
    string s;
    shared_ptr<ArrayData> arr;
};

class ReturnSignal {
public:
    Value val;
    bool hasVal = false;
};

struct Variable {
    string name;
    DType type = DType::INT;
    bool isArray = false;
    int arraySize = 0;
    shared_ptr<Value> slot;
};

struct Param {
    DType type = DType::INT;
    bool isRef = false;
    string name;
    bool isArray = false;
    int arraySize = 0;
};

class Expr;
class Stmt;
class FunctionDef;

struct Scope {
    unordered_map<string, Variable> vars;
};

class Interp {
public:
    map<string, Variable> globals;
    map<string, shared_ptr<FunctionDef>> functions;
    vector<shared_ptr<Scope>> scopes;
    bool done = false;

    Interp() {}

    string typeName(DType t) const;
    Variable* lookupVar(const string& name);
    void pushScope();
    void popScope();
    Value makeDefault(DType t);
    Value makeArrayValue(DType t, int n);
    void declareLocal(DType t, const string& name, bool isArray, int size);
    void declareGlobal(DType t, const string& name, bool isArray, int size);
    Value callFunction(const string& name, const vector<shared_ptr<Expr>>& args);
    Value systemCall(const string& name, const vector<shared_ptr<Expr>>& args);
    Value applyCommon(const string& op, const Value& a, const Value& b);
    bool truthy(const Value& v) const;
    long long toInt(const Value& v) const;
    double toFloat(const Value& v) const;
    string valueToOutput(const Value& v) const;
    string valueToConcat(const Value& v) const;
    void printValue(const Value& v) const;
    void exec(Stmt* s);
};

class Expr {
public:
    virtual ~Expr() {}
    virtual Value eval(Interp& in) = 0;
    virtual shared_ptr<Value> lvalue(Interp& in) { throw RuntimeErr("Error"); }
    virtual bool isLvalue() const { return false; }
    virtual bool isCoutExpr() const { return false; }
    virtual bool isCinExpr() const { return false; }
    virtual string pretty() const = 0;
};

class LiteralExpr : public Expr {
public:
    Value val;
    string raw;
    LiteralExpr(Value v, string r) : val(std::move(v)), raw(std::move(r)) {}
    Value eval(Interp&) override { return val; }
    string pretty() const override { return raw; }
};

class VarExpr : public Expr {
public:
    string name;
    explicit VarExpr(string n) : name(std::move(n)) {}
    Value eval(Interp& in) override {
        if (name == "cout") { Value v; v.kind = Value::COUT; return v; }
        if (name == "cin") { Value v; v.kind = Value::CIN; return v; }
        Variable* var = in.lookupVar(name);
        if (!var) throw RuntimeErr("Undefined identifier : '" + name + "'");
        return *var->slot;
    }
    shared_ptr<Value> lvalue(Interp& in) override {
        if (name == "cout" || name == "cin") throw RuntimeErr("Error");
        Variable* var = in.lookupVar(name);
        if (!var) throw RuntimeErr("Undefined identifier : '" + name + "'");
        return var->slot;
    }
    bool isLvalue() const override { return true; }
    bool isCoutExpr() const override { return name == "cout"; }
    bool isCinExpr() const override { return name == "cin"; }
    string pretty() const override { return name; }
};

class ArrayExpr : public Expr {
public:
    string base;
    shared_ptr<Expr> idx;
    ArrayExpr(string b, shared_ptr<Expr> i) : base(std::move(b)), idx(std::move(i)) {}
    shared_ptr<Value> elementSlot(Interp& in) {
        Variable* var = in.lookupVar(base);
        if (!var || !var->slot || var->slot->kind != Value::ARRAY || !var->slot->arr)
            throw RuntimeErr("Error");
        Value iv = idx->eval(in);
        long long k = in.toInt(iv);
        if (k < 0 || k >= (long long)var->slot->arr->size) {
            throw RuntimeErr("Runtime error : array '" + base + "' index '" + idx->pretty() + "' = " +
                             to_string(k) + " out of range!");
        }
        return var->slot->arr->elems[(size_t)k];
    }
    Value eval(Interp& in) override { return *elementSlot(in); }
    shared_ptr<Value> lvalue(Interp& in) override { return elementSlot(in); }
    bool isLvalue() const override { return true; }
    string pretty() const override { return base + "[ " + idx->pretty() + " ]"; }
};

class CallExpr : public Expr {
public:
    string name;
    vector<shared_ptr<Expr>> args;
    CallExpr(string n, vector<shared_ptr<Expr>> a) : name(std::move(n)), args(std::move(a)) {}
    Value eval(Interp& in) override { return in.callFunction(name, args); }
    string pretty() const override {
        if (args.empty()) return name + "()";
        string out = name + "( ";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i) out += ", ";
            out += args[i]->pretty();
        }
        out += " )";
        return out;
    }
};

class UnaryExpr : public Expr {
public:
    string op;
    shared_ptr<Expr> operand;
    UnaryExpr(string o, shared_ptr<Expr> e) : op(std::move(o)), operand(std::move(e)) {}
    Value eval(Interp& in) override {
        Value v = operand->eval(in);
        if (op == "+") return v;
        if (op == "-") {
            if (v.kind == Value::FLOAT) { v.f = -v.f; return v; }
            if (v.kind == Value::CHAR) { v.i = -(long long)(unsigned char)v.c; v.kind = Value::INT; return v; }
            if (v.kind == Value::BOOL) { v.kind = Value::INT; v.i = v.b ? -1 : 0; return v; }
            v.i = -v.i;
            return v;
        }
        if (op == "!") {
            bool b = in.truthy(v);
            Value r; r.kind = Value::BOOL; r.b = !b;
            return r;
        }
        throw RuntimeErr("Error");
    }
    string pretty() const override { return op + " " + operand->pretty(); }
};

class BinaryExpr : public Expr {
public:
    string op;
    shared_ptr<Expr> lhs, rhs;
    BinaryExpr(string o, shared_ptr<Expr> l, shared_ptr<Expr> r)
        : op(std::move(o)), lhs(std::move(l)), rhs(std::move(r)) {}
    bool isCoutExpr() const override {
        return op == "<<" && lhs && lhs->isCoutExpr();
    }
    bool isCinExpr() const override {
        return op == ">>" && lhs && lhs->isCinExpr();
    }
    Value eval(Interp& in) override {
        if (op == "<<" && lhs->isCoutExpr()) {
            lhs->eval(in);
            Value rv = rhs->eval(in);
            in.printValue(rv);
            return rv;
        }
        if (op == ">>" && lhs->isCinExpr()) {
            lhs->eval(in);
            rhs->lvalue(in);
            Value rv; rv.kind = Value::CIN;
            return rv;
        }
        if (op == "&&") {
            Value a = lhs->eval(in);
            if (!in.truthy(a)) { Value r; r.kind = Value::BOOL; r.b = false; return r; }
            Value b = rhs->eval(in);
            Value r; r.kind = Value::BOOL; r.b = in.truthy(b);
            return r;
        }
        if (op == "||") {
            Value a = lhs->eval(in);
            if (in.truthy(a)) { Value r; r.kind = Value::BOOL; r.b = true; return r; }
            Value b = rhs->eval(in);
            Value r; r.kind = Value::BOOL; r.b = in.truthy(b);
            return r;
        }
        Value a = lhs->eval(in);
        Value b = rhs->eval(in);
        return in.applyCommon(op, a, b);
    }
    string pretty() const override { return lhs->pretty() + " " + op + " " + rhs->pretty(); }
};

class AssignExpr : public Expr {
public:
    string op;
    shared_ptr<Expr> lhs, rhs;
    AssignExpr(string o, shared_ptr<Expr> l, shared_ptr<Expr> r)
        : op(std::move(o)), lhs(std::move(l)), rhs(std::move(r)) {}
    Value eval(Interp& in) override {
        shared_ptr<Value> slot = lhs->lvalue(in);
        if (op == "=") {
            Value v = rhs->eval(in);
            *slot = v;
            return v;
        }
        Value b = rhs->eval(in);
        Value old = *slot;
        string bop = op.substr(0, 1);
        Value nv = in.applyCommon(bop, old, b);
        *slot = nv;
        return nv;
    }
    string pretty() const override { return lhs->pretty() + " " + op + " " + rhs->pretty(); }
};

class IncExpr : public Expr {
public:
    bool prefix;
    bool inc;
    shared_ptr<Expr> target;
    IncExpr(bool p, bool i, shared_ptr<Expr> t) : prefix(p), inc(i), target(std::move(t)) {}
    Value eval(Interp& in) override {
        shared_ptr<Value> slot = target->lvalue(in);
        Value old = *slot;
        Value nv = old;
        if (nv.kind == Value::FLOAT) nv.f += inc ? 1.0 : -1.0;
        else if (nv.kind == Value::CHAR) nv.c = (char)(nv.c + (inc ? 1 : -1));
        else nv.i += inc ? 1 : -1;
        *slot = nv;
        return prefix ? nv : old;
    }
    string pretty() const override {
        return prefix ? ((inc ? "++" : "--") + target->pretty())
                      : (target->pretty() + (inc ? "++" : "--"));
    }
};

class ConditionalExpr : public Expr {
public:
    shared_ptr<Expr> cond, t, f;
    ConditionalExpr(shared_ptr<Expr> c, shared_ptr<Expr> tt, shared_ptr<Expr> ff)
        : cond(std::move(c)), t(std::move(tt)), f(std::move(ff)) {}
    Value eval(Interp& in) override {
        Value c = cond->eval(in);
        return in.truthy(c) ? t->eval(in) : f->eval(in);
    }
    string pretty() const override {
        return cond->pretty() + " ? " + t->pretty() + " : " + f->pretty();
    }
};

class CommaExpr : public Expr {
public:
    vector<shared_ptr<Expr>> items;
    explicit CommaExpr(vector<shared_ptr<Expr>> v) : items(std::move(v)) {}
    Value eval(Interp& in) override {
        Value last;
        for (auto& e : items) last = e->eval(in);
        return last;
    }
    string pretty() const override {
        string out;
        for (size_t i = 0; i < items.size(); ++i) {
            if (i) out += ", ";
            out += items[i]->pretty();
        }
        return out;
    }
};

class ParenExpr : public Expr {
public:
    shared_ptr<Expr> inner;
    explicit ParenExpr(shared_ptr<Expr> e) : inner(std::move(e)) {}
    Value eval(Interp& in) override { return inner->eval(in); }
    string pretty() const override { return "( " + inner->pretty() + " )"; }
};

class DeclItem {
public:
    DType type = DType::INT;
    string name;
    bool isArray = false;
    int size = 0;
    DeclItem() {}
    DeclItem(DType t, string n, bool arr, int sz) : type(t), name(std::move(n)), isArray(arr), size(sz) {}
    string typeName() const {
        switch (type) {
            case DType::INT: return "int";
            case DType::FLOAT: return "float";
            case DType::CHAR: return "char";
            case DType::BOOL: return "bool";
            case DType::STRING: return "string";
            case DType::VOID: return "void";
        }
        return "int";
    }
    string declaratorPretty() const {
        string out = name;
        if (isArray) out += "[ " + to_string(size) + " ]";
        return out;
    }
    string pretty() const { return typeName() + " " + declaratorPretty(); }
};

class Stmt {
public:
    virtual ~Stmt() {}
    virtual void exec(Interp& in) = 0;
    virtual string pretty(int indent) const = 0;
};

class NullStmt : public Stmt {
public:
    void exec(Interp&) override {}
    string pretty(int indent) const override { return string(indent, ' ') + ";"; }
};

class ExprStmt : public Stmt {
public:
    shared_ptr<Expr> expr;
    explicit ExprStmt(shared_ptr<Expr> e) : expr(std::move(e)) {}
    void exec(Interp& in) override { expr->eval(in); }
    string pretty(int indent) const override { return string(indent, ' ') + expr->pretty() + " ;"; }
};

class DeclStmt : public Stmt {
public:
    vector<DeclItem> items;
    explicit DeclStmt(vector<DeclItem> its) : items(std::move(its)) {}
    void exec(Interp& in) override {
        for (auto& d : items) in.declareLocal(d.type, d.name, d.isArray, d.size);
    }
    string pretty(int indent) const override {
        string out = string(indent, ' ') + items[0].typeName();
        for (size_t i = 0; i < items.size(); ++i) {
            if (i) out += ", ";
            else out += " ";
            out += items[i].declaratorPretty();
        }
        out += " ;";
        return out;
    }
};

class BlockStmt : public Stmt {
public:
    vector<shared_ptr<Stmt>> stmts;
    explicit BlockStmt(vector<shared_ptr<Stmt>> v) : stmts(std::move(v)) {}
    void exec(Interp& in) override {
        in.pushScope();
        try {
            for (auto& s : stmts) s->exec(in);
        } catch (...) {
            in.popScope();
            throw;
        }
        in.popScope();
    }
    string pretty(int indent) const override {
        string out = "{\n";
        for (auto& s : stmts) {
            if (dynamic_pointer_cast<BlockStmt>(s) != nullptr)
                out += string(indent + 2, ' ') + s->pretty(indent + 2) + "\n";
            else
                out += s->pretty(indent + 2) + "\n";
        }
        out += string(indent, ' ') + "}";
        return out;
    }
};

class IfStmt : public Stmt {
public:
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> thenS, elseS;
    IfStmt(shared_ptr<Expr> c, shared_ptr<Stmt> t, shared_ptr<Stmt> e)
        : cond(std::move(c)), thenS(std::move(t)), elseS(std::move(e)) {}
    void exec(Interp& in) override {
        Value c = cond->eval(in);
        if (in.truthy(c)) thenS->exec(in);
        else if (elseS) elseS->exec(in);
    }
    string pretty(int indent) const override {
        string ind(indent, ' ');
        string out;
        string condStr = cond->pretty();
        out += ind + "if ( " + condStr + " )";
        bool thenBlock = dynamic_pointer_cast<BlockStmt>(thenS) != nullptr;
        if (thenBlock) out += " " + thenS->pretty(indent);
        else out += "\n" + thenS->pretty(indent + 2);
        if (elseS) {
            bool elseIf = dynamic_pointer_cast<IfStmt>(elseS) != nullptr;
            bool elseBlock = dynamic_pointer_cast<BlockStmt>(elseS) != nullptr;
            if (thenBlock) out += " ";
            else out += "\n" + ind;
            if (elseIf) {
                out += "else ";
                string es = elseS->pretty(indent);
                size_t p = es.find("if (");
                if (p != string::npos) out += es.substr(p);
                else out += es;
            } else if (elseBlock) {
                out += "else " + elseS->pretty(indent);
            } else {
                out += "else\n" + elseS->pretty(indent + 2);
            }
        }
        return out;
    }
};

class WhileStmt : public Stmt {
public:
    shared_ptr<Expr> cond;
    shared_ptr<Stmt> body;
    WhileStmt(shared_ptr<Expr> c, shared_ptr<Stmt> b) : cond(std::move(c)), body(std::move(b)) {}
    void exec(Interp& in) override {
        while (in.truthy(cond->eval(in))) body->exec(in);
    }
    string pretty(int indent) const override {
        string ind(indent, ' ');
        bool isBlock = dynamic_pointer_cast<BlockStmt>(body) != nullptr;
        if (isBlock) return ind + "while ( " + cond->pretty() + " ) " + body->pretty(indent);
        return ind + "while ( " + cond->pretty() + " )\n" + body->pretty(indent + 2);
    }
};

class DoWhileStmt : public Stmt {
public:
    shared_ptr<Stmt> body;
    shared_ptr<Expr> cond;
    DoWhileStmt(shared_ptr<Stmt> b, shared_ptr<Expr> c) : body(std::move(b)), cond(std::move(c)) {}
    void exec(Interp& in) override {
        do { body->exec(in); } while (in.truthy(cond->eval(in)));
    }
    string pretty(int indent) const override {
        string ind(indent, ' ');
        bool isBlock = dynamic_pointer_cast<BlockStmt>(body) != nullptr;
        if (isBlock) return ind + "do " + body->pretty(indent) + " while ( " + cond->pretty() + " ) ;";
        return ind + "do\n" + body->pretty(indent + 2) + "\n" + ind + "while ( " + cond->pretty() + " ) ;";
    }
};

class ReturnStmt : public Stmt {
public:
    bool hasVal = false;
    shared_ptr<Expr> expr;
    ReturnStmt(bool h, shared_ptr<Expr> e) : hasVal(h), expr(std::move(e)) {}
    void exec(Interp& in) override {
        ReturnSignal rs;
        if (hasVal) { rs.hasVal = true; rs.val = expr->eval(in); }
        else { rs.hasVal = false; rs.val.kind = Value::VOIDV; }
        throw rs;
    }
    string pretty(int indent) const override {
        if (!hasVal) return string(indent, ' ') + "return ;";
        return string(indent, ' ') + "return " + expr->pretty() + " ;";
    }
};

class FunctionDef {
public:
    DType returnType = DType::INT;
    string name;
    vector<Param> params;
    shared_ptr<Stmt> body;
    string pretty(int indent) const {
        string tn;
        switch (returnType) {
            case DType::INT: tn = "int"; break;
            case DType::FLOAT: tn = "float"; break;
            case DType::CHAR: tn = "char"; break;
            case DType::BOOL: tn = "bool"; break;
            case DType::STRING: tn = "string"; break;
            case DType::VOID: tn = "void"; break;
        }
        string out = tn + " " + name + "(";
        if (!params.empty()) {
            out += " ";
            for (size_t i = 0; i < params.size(); ++i) {
                if (i) out += ", ";
                const Param& p = params[i];
                string ptn;
                switch (p.type) {
                    case DType::INT: ptn = "int"; break;
                    case DType::FLOAT: ptn = "float"; break;
                    case DType::CHAR: ptn = "char"; break;
                    case DType::BOOL: ptn = "bool"; break;
                    case DType::STRING: ptn = "string"; break;
                    case DType::VOID: ptn = "void"; break;
                }
                out += ptn;
                if (p.isRef) out += " &";
                out += " " + p.name;
                if (p.isArray) out += "[ " + to_string(p.arraySize) + " ]";
            }
            out += " ";
        }
        out += ") ";
        out += body ? body->pretty(indent) : "{}";
        return out;
    }
};

enum class C2TokType {
    END, IDENT, INT_CONST, FLOAT_CONST, CHAR_CONST, STRING_CONST,
    TRUE, FALSE,
    KW_INT, KW_FLOAT, KW_CHAR, KW_BOOL, KW_STRING, KW_VOID,
    KW_IF, KW_ELSE, KW_WHILE, KW_DO, KW_RETURN,
    LPAREN, RPAREN, LBRACK, RBRACK, LBRACE, RBRACE,
    PLUS, MINUS, STAR, SLASH, PERCENT, CARET,
    GT, LT, GE, LE, EQ, NEQ, AMP, PIPE, ASSIGN, BANG,
    AND, OR, PE, ME, TE, DE, RE, PP, MM, RS, LS,
    SEMI, COMMA, QUESTION, COLON
};

struct C2Token {
    C2TokType type = C2TokType::END;
    string text;
    string raw;
    long long intVal = 0;
    double floatVal = 0;
    char charVal = 0;
    string stringVal;
    int line = 1;
};

struct LexErr {
    int line = 1;
    char ch = 0;
};

class C2Lexer {
public:
    string src;
    size_t pos = 0;
    int line = 1;
    int lastConsumedLine = 0;
    bool hasPeek = false;
    C2Token peekTok;

    explicit C2Lexer(string s) : src(std::move(s)) {}

    void skipRestOfLine() {
        hasPeek = false;
        while (pos < src.size() && src[pos] != '\n') ++pos;
        if (pos < src.size() && src[pos] == '\n') { ++pos; ++line; }
    }

    void recoverAfterLine(int errLine) {
        if (hasPeek && peekTok.line > errLine) return;
        hasPeek = false;
        while (pos < src.size() && src[pos] != '\n') ++pos;
        if (pos < src.size() && src[pos] == '\n') { ++pos; ++line; }
    }

private:
    void skipSpaceAndComments() {
        while (pos < src.size()) {
            char c = src[pos];
            if (c == '\r') { ++pos; continue; }
            if (c == '\n') { ++pos; ++line; continue; }
            if (isspace((unsigned char)c)) { ++pos; continue; }
            if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                pos += 2;
                while (pos < src.size() && src[pos] != '\n') ++pos;
                continue;
            }
            break;
        }
    }

    char decodeEscape() {
        char e = src[pos++];
        switch (e) {
            case 'n': return '\n';
            case 't': return '\t';
            case 'r': return '\r';
            case '\\': return '\\';
            case '\'': return '\'';
            case '"': return '"';
            case '0': return '\0';
            case 'a': return '\a';
            case 'b': return '\b';
            case 'f': return '\f';
            case 'v': return '\v';
            default: return e;
        }
    }

    C2Token readToken() {
        skipSpaceAndComments();
        C2Token t;
        t.line = line;
        if (pos >= src.size()) { t.type = C2TokType::END; return t; }
        char c = src[pos];
        if (isalpha((unsigned char)c) || c == '_') {
            size_t st = pos;
            while (pos < src.size() && (isalnum((unsigned char)src[pos]) || src[pos] == '_')) ++pos;
            string id = src.substr(st, pos - st);
            t.text = id; t.raw = id;
            if (id == "int") t.type = C2TokType::KW_INT;
            else if (id == "float") t.type = C2TokType::KW_FLOAT;
            else if (id == "char") t.type = C2TokType::KW_CHAR;
            else if (id == "bool") t.type = C2TokType::KW_BOOL;
            else if (id == "string") t.type = C2TokType::KW_STRING;
            else if (id == "void") t.type = C2TokType::KW_VOID;
            else if (id == "if") t.type = C2TokType::KW_IF;
            else if (id == "else") t.type = C2TokType::KW_ELSE;
            else if (id == "while") t.type = C2TokType::KW_WHILE;
            else if (id == "do") t.type = C2TokType::KW_DO;
            else if (id == "return") t.type = C2TokType::KW_RETURN;
            else if (id == "true") t.type = C2TokType::TRUE;
            else if (id == "false") t.type = C2TokType::FALSE;
            else t.type = C2TokType::IDENT;
            return t;
        }
        if (isdigit((unsigned char)c) || (c == '.' && pos + 1 < src.size() && isdigit((unsigned char)src[pos + 1]))) {
            size_t st = pos;
            bool dot = false;
            if (src[pos] == '.') {
                dot = true; ++pos;
                while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
            } else {
                while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
                if (pos < src.size() && src[pos] == '.') {
                    dot = true; ++pos;
                    while (pos < src.size() && isdigit((unsigned char)src[pos])) ++pos;
                }
            }
            string txt = src.substr(st, pos - st);
            t.text = txt; t.raw = txt;
            if (dot) {
                t.type = C2TokType::FLOAT_CONST;
                t.floatVal = strtod(txt.c_str(), nullptr);
            } else {
                t.type = C2TokType::INT_CONST;
                t.intVal = strtoll(txt.c_str(), nullptr, 10);
            }
            return t;
        }
        if (c == '\'') {
            size_t st = pos;
            ++pos;
            char val = 0;
            if (pos >= src.size() || src[pos] == '\n') throw LexErr{line, '\''};
            if (src[pos] == '\\') { ++pos; if (pos >= src.size()) throw LexErr{line, '\''}; val = decodeEscape(); }
            else { val = src[pos++]; }
            if (pos >= src.size() || src[pos] != '\'') throw LexErr{t.line, '\''};
            ++pos;
            t.type = C2TokType::CHAR_CONST;
            t.charVal = val;
            t.raw = src.substr(st, pos - st);
            t.text = t.raw;
            return t;
        }
        if (c == '"') {
            size_t st = pos;
            ++pos;
            string val;
            while (true) {
                if (pos >= src.size() || src[pos] == '\n') throw LexErr{t.line, '"'};
                char cc = src[pos++];
                if (cc == '"') break;
                if (cc == '\\') {
                    if (pos >= src.size()) throw LexErr{t.line, '"'};
                    val.push_back(decodeEscape());
                } else val.push_back(cc);
            }
            t.type = C2TokType::STRING_CONST;
            t.stringVal = val;
            t.raw = src.substr(st, pos - st);
            t.text = t.raw;
            return t;
        }
        auto single = [&](C2TokType tp, const string& s) {
            ++pos; C2Token x; x.type = tp; x.text = s; x.raw = s; x.line = t.line; return x;
        };
        char nxt = pos + 1 < src.size() ? src[pos + 1] : '\0';
        if (c == '>' && nxt == '=') { pos += 2; t.type = C2TokType::GE; t.text = ">="; t.raw = ">="; return t; }
        if (c == '<' && nxt == '=') { pos += 2; t.type = C2TokType::LE; t.text = "<="; t.raw = "<="; return t; }
        if (c == '=' && nxt == '=') { pos += 2; t.type = C2TokType::EQ; t.text = "=="; t.raw = "=="; return t; }
        if (c == '!' && nxt == '=') { pos += 2; t.type = C2TokType::NEQ; t.text = "!="; t.raw = "!="; return t; }
        if (c == '&' && nxt == '&') { pos += 2; t.type = C2TokType::AND; t.text = "&&"; t.raw = "&&"; return t; }
        if (c == '|' && nxt == '|') { pos += 2; t.type = C2TokType::OR; t.text = "||"; t.raw = "||"; return t; }
        if (c == '+' && nxt == '=') { pos += 2; t.type = C2TokType::PE; t.text = "+="; t.raw = "+="; return t; }
        if (c == '-' && nxt == '=') { pos += 2; t.type = C2TokType::ME; t.text = "-="; t.raw = "-="; return t; }
        if (c == '*' && nxt == '=') { pos += 2; t.type = C2TokType::TE; t.text = "*="; t.raw = "*="; return t; }
        if (c == '/' && nxt == '=') { pos += 2; t.type = C2TokType::DE; t.text = "/="; t.raw = "/="; return t; }
        if (c == '%' && nxt == '=') { pos += 2; t.type = C2TokType::RE; t.text = "%="; t.raw = "%="; return t; }
        if (c == '+' && nxt == '+') { pos += 2; t.type = C2TokType::PP; t.text = "++"; t.raw = "++"; return t; }
        if (c == '-' && nxt == '-') { pos += 2; t.type = C2TokType::MM; t.text = "--"; t.raw = "--"; return t; }
        if (c == '>' && nxt == '>') { pos += 2; t.type = C2TokType::RS; t.text = ">>"; t.raw = ">>"; return t; }
        if (c == '<' && nxt == '<') { pos += 2; t.type = C2TokType::LS; t.text = "<<"; t.raw = "<<"; return t; }
        switch (c) {
            case '(': return single(C2TokType::LPAREN, "(");
            case ')': return single(C2TokType::RPAREN, ")");
            case '[': return single(C2TokType::LBRACK, "[");
            case ']': return single(C2TokType::RBRACK, "]");
            case '{': return single(C2TokType::LBRACE, "{");
            case '}': return single(C2TokType::RBRACE, "}");
            case '+': return single(C2TokType::PLUS, "+");
            case '-': return single(C2TokType::MINUS, "-");
            case '*': return single(C2TokType::STAR, "*");
            case '/': return single(C2TokType::SLASH, "/");
            case '%': return single(C2TokType::PERCENT, "%");
            case '^': return single(C2TokType::CARET, "^");
            case '>': return single(C2TokType::GT, ">");
            case '<': return single(C2TokType::LT, "<");
            case '&': return single(C2TokType::AMP, "&");
            case '|': return single(C2TokType::PIPE, "|");
            case '=': return single(C2TokType::ASSIGN, "=");
            case '!': return single(C2TokType::BANG, "!");
            case ';': return single(C2TokType::SEMI, ";");
            case ',': return single(C2TokType::COMMA, ",");
            case '?': return single(C2TokType::QUESTION, "?");
            case ':': return single(C2TokType::COLON, ":");
            default: break;
        }
        throw LexErr{t.line, c};
    }

public:
    C2Token peek() {
        if (!hasPeek) { peekTok = readToken(); hasPeek = true; }
        return peekTok;
    }
    C2Token next() {
        C2Token t;
        if (hasPeek) { hasPeek = false; t = peekTok; }
        else t = readToken();
        lastConsumedLine = t.line;
        return t;
    }
};

struct TopItem {
    enum Kind { VARDEF, FUNCDEF, STMT } kind = STMT;
    vector<DeclItem> decls;
    shared_ptr<FunctionDef> func;
    shared_ptr<Stmt> stmt;
};

class Parser {
public:
    C2Lexer& lex;
    Interp& interp;
    vector<map<string, bool>> scopes;
    string currentFunction;
    int entryStartLine = 1;

    Parser(C2Lexer& l, Interp& in) : lex(l), interp(in) {}

    void resetState() {
        scopes.clear();
        currentFunction.clear();
    }

    int relLine(int physicalLine) const { return physicalLine - entryStartLine + 1; }

    [[noreturn]] void errTok(const C2Token& t) {
        if (t.type == C2TokType::END) throw C2Error::parseTok(relLine(t.line), "", t.line);
        throw C2Error::parseTok(relLine(t.line), t.raw.empty() ? t.text : t.raw, t.line);
    }
    [[noreturn]] void errUndef(const C2Token& t) {
        throw C2Error::undef(relLine(t.line), t.text, t.line);
    }

    bool isTypeTok(C2TokType tp) const {
        return tp == C2TokType::KW_INT || tp == C2TokType::KW_FLOAT || tp == C2TokType::KW_CHAR ||
               tp == C2TokType::KW_BOOL || tp == C2TokType::KW_STRING;
    }
    DType typeFromTok(C2TokType tp) const {
        if (tp == C2TokType::KW_INT) return DType::INT;
        if (tp == C2TokType::KW_FLOAT) return DType::FLOAT;
        if (tp == C2TokType::KW_CHAR) return DType::CHAR;
        if (tp == C2TokType::KW_BOOL) return DType::BOOL;
        if (tp == C2TokType::KW_STRING) return DType::STRING;
        return DType::VOID;
    }

    bool isSystemName(const string& s) const {
        return s == "ListAllVariables" || s == "ListAllFunctions" || s == "ListVariable" ||
               s == "ListFunction" || s == "Done";
    }

    bool varDeclared(const string& name) const {
        if (name == "cout" || name == "cin") return true;
        for (int i = (int)scopes.size() - 1; i >= 0; --i) {
            if (scopes[i].count(name)) return true;
        }
        return interp.globals.count(name) > 0;
    }
    bool funcDeclared(const string& name) const {
        if (isSystemName(name)) return true;
        if (name == currentFunction) return true;
        return interp.functions.count(name) > 0;
    }
    void addParseVar(const string& name) {
        if (!scopes.empty()) scopes.back()[name] = true;
    }

    C2Token expect(C2TokType tp) {
        C2Token t = lex.next();
        if (t.type != tp) errTok(t);
        return t;
    }

    int parseArraySize() {
        expect(C2TokType::LBRACK);
        C2Token sz = lex.next();
        if (sz.type != C2TokType::INT_CONST) errTok(sz);
        expect(C2TokType::RBRACK);
        return (int)sz.intVal;
    }

    shared_ptr<Expr> makeLiteral(const C2Token& t) {
        Value v;
        if (t.type == C2TokType::INT_CONST) { v.kind = Value::INT; v.i = t.intVal; }
        else if (t.type == C2TokType::FLOAT_CONST) { v.kind = Value::FLOAT; v.f = t.floatVal; }
        else if (t.type == C2TokType::CHAR_CONST) { v.kind = Value::CHAR; v.c = t.charVal; }
        else if (t.type == C2TokType::STRING_CONST) { v.kind = Value::STRING; v.s = t.stringVal; }
        else if (t.type == C2TokType::TRUE) { v.kind = Value::BOOL; v.b = true; }
        else if (t.type == C2TokType::FALSE) { v.kind = Value::BOOL; v.b = false; }
        return make_shared<LiteralExpr>(v, t.raw);
    }

    vector<shared_ptr<Expr>> parseCallArgs() {
        vector<shared_ptr<Expr>> args;
        expect(C2TokType::LPAREN);
        if (lex.peek().type == C2TokType::RPAREN) {
            lex.next();
            return args;
        }
        while (true) {
            args.push_back(parseAssignment());
            C2Token p = lex.peek();
            if (p.type == C2TokType::COMMA) {
                lex.next();
                continue;
            }
            if (p.type == C2TokType::RPAREN) {
                lex.next();
                break;
            }
            errTok(p);
        }
        return args;
    }

    shared_ptr<Expr> parseSignedCore() {
        C2Token t = lex.next();
        if (t.type == C2TokType::IDENT) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::LPAREN) {
                if (!funcDeclared(t.text)) errUndef(t);
                auto args = parseCallArgs();
                return make_shared<CallExpr>(t.text, args);
            }
            if (p.type == C2TokType::LBRACK) {
                if (!varDeclared(t.text)) errUndef(t);
                lex.next();
                auto idx = parseExpression();
                expect(C2TokType::RBRACK);
                return make_shared<ArrayExpr>(t.text, idx);
            }
            if (!varDeclared(t.text)) errUndef(t);
            return make_shared<VarExpr>(t.text);
        }
        if (t.type == C2TokType::INT_CONST || t.type == C2TokType::FLOAT_CONST ||
            t.type == C2TokType::CHAR_CONST || t.type == C2TokType::STRING_CONST ||
            t.type == C2TokType::TRUE || t.type == C2TokType::FALSE) {
            return makeLiteral(t);
        }
        if (t.type == C2TokType::LPAREN) {
            auto e = parseExpression();
            expect(C2TokType::RPAREN);
            return make_shared<ParenExpr>(e);
        }
        errTok(t);
    }

    shared_ptr<Expr> parsePostfixPrimary() {
        C2Token p = lex.peek();
        if (p.type == C2TokType::IDENT) {
            C2Token t = lex.next();
            C2Token q = lex.peek();
            if (q.type == C2TokType::LPAREN) {
                if (!funcDeclared(t.text)) errUndef(t);
                auto args = parseCallArgs();
                return make_shared<CallExpr>(t.text, args);
            }
            if (!varDeclared(t.text)) errUndef(t);
            shared_ptr<Expr> e;
            if (q.type == C2TokType::LBRACK) {
                lex.next();
                auto idx = parseExpression();
                expect(C2TokType::RBRACK);
                e = make_shared<ArrayExpr>(t.text, idx);
            } else {
                e = make_shared<VarExpr>(t.text);
            }
            C2Token r = lex.peek();
            if (r.type == C2TokType::PP || r.type == C2TokType::MM) {
                lex.next();
                e = make_shared<IncExpr>(false, r.type == C2TokType::PP, e);
            }
            return e;
        }
        if (p.type == C2TokType::INT_CONST || p.type == C2TokType::FLOAT_CONST ||
            p.type == C2TokType::CHAR_CONST || p.type == C2TokType::STRING_CONST ||
            p.type == C2TokType::TRUE || p.type == C2TokType::FALSE) {
            C2Token t = lex.next();
            return makeLiteral(t);
        }
        if (p.type == C2TokType::LPAREN) {
            lex.next();
            auto e = parseExpression();
            expect(C2TokType::RPAREN);
            return make_shared<ParenExpr>(e);
        }
        errTok(p);
    }

    shared_ptr<Expr> parseUnary() {
        C2Token p = lex.peek();
        if (p.type == C2TokType::PLUS || p.type == C2TokType::MINUS || p.type == C2TokType::BANG) {
            string op;
            while (true) {
                C2Token q = lex.peek();
                if (q.type == C2TokType::PLUS || q.type == C2TokType::MINUS || q.type == C2TokType::BANG) {
                    lex.next();
                    op += q.text;
                } else break;
            }
            auto core = parseSignedCore();
            for (int i = (int)op.size() - 1; i >= 0; --i) {
                core = make_shared<UnaryExpr>(string(1, op[i]), core);
            }
            return core;
        }
        if (p.type == C2TokType::PP || p.type == C2TokType::MM) {
            C2Token op = lex.next();
            C2Token id = lex.next();
            if (id.type != C2TokType::IDENT) errTok(id);
            if (!varDeclared(id.text)) errUndef(id);
            shared_ptr<Expr> e;
            if (lex.peek().type == C2TokType::LBRACK) {
                lex.next();
                auto idx = parseExpression();
                expect(C2TokType::RBRACK);
                e = make_shared<ArrayExpr>(id.text, idx);
            } else {
                e = make_shared<VarExpr>(id.text);
            }
            return make_shared<IncExpr>(true, op.type == C2TokType::PP, e);
        }
        return parsePostfixPrimary();
    }

    shared_ptr<Expr> parseMultiplicative() {
        auto e = parseUnary();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::STAR || p.type == C2TokType::SLASH || p.type == C2TokType::PERCENT) {
                lex.next();
                auto r = parseUnary();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseAdditive() {
        auto e = parseMultiplicative();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::PLUS || p.type == C2TokType::MINUS) {
                lex.next();
                auto r = parseMultiplicative();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseShift() {
        auto e = parseAdditive();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::LS || p.type == C2TokType::RS) {
                lex.next();
                auto r = parseAdditive();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseRelational() {
        auto e = parseShift();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::LT || p.type == C2TokType::GT ||
                p.type == C2TokType::LE || p.type == C2TokType::GE) {
                lex.next();
                auto r = parseShift();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseEquality() {
        auto e = parseRelational();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::EQ || p.type == C2TokType::NEQ) {
                lex.next();
                auto r = parseRelational();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseBitAnd() {
        auto e = parseEquality();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::AMP) {
                lex.next();
                auto r = parseEquality();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseBitXor() {
        auto e = parseBitAnd();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::CARET) {
                lex.next();
                auto r = parseBitAnd();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseBitOr() {
        auto e = parseBitXor();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::PIPE) {
                lex.next();
                auto r = parseBitXor();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseLogAnd() {
        auto e = parseBitOr();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::AND) {
                lex.next();
                auto r = parseBitOr();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseLogOr() {
        auto e = parseLogAnd();
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::OR) {
                lex.next();
                auto r = parseLogAnd();
                e = make_shared<BinaryExpr>(p.text, e, r);
            } else break;
        }
        return e;
    }
    shared_ptr<Expr> parseConditional() {
        auto e = parseLogOr();
        C2Token p = lex.peek();
        if (p.type == C2TokType::QUESTION) {
            lex.next();
            auto t = parseAssignment();
            expect(C2TokType::COLON);
            auto f = parseAssignment();
            return make_shared<ConditionalExpr>(e, t, f);
        }
        return e;
    }
    shared_ptr<Expr> parseAssignment() {
        auto e = parseConditional();
        C2Token p = lex.peek();
        if (p.type == C2TokType::ASSIGN || p.type == C2TokType::PE || p.type == C2TokType::ME ||
            p.type == C2TokType::TE || p.type == C2TokType::DE || p.type == C2TokType::RE) {
            if (!e->isLvalue()) errTok(p);
            lex.next();
            auto r = parseAssignment();
            return make_shared<AssignExpr>(p.text, e, r);
        }
        return e;
    }
    shared_ptr<Expr> parseExpression() {
        auto e = parseAssignment();
        C2Token p = lex.peek();
        if (p.type != C2TokType::COMMA) return e;
        vector<shared_ptr<Expr>> items;
        items.push_back(e);
        while (lex.peek().type == C2TokType::COMMA) {
            lex.next();
            items.push_back(parseAssignment());
        }
        return make_shared<CommaExpr>(items);
    }

    shared_ptr<Stmt> parseBlock() {
        expect(C2TokType::LBRACE);
        scopes.push_back({});
        vector<shared_ptr<Stmt>> stmts;
        while (true) {
            C2Token p = lex.peek();
            if (p.type == C2TokType::RBRACE) {
                lex.next();
                break;
            }
            if (p.type == C2TokType::END) errTok(p);
            if (isTypeTok(p.type)) {
                C2Token tp = lex.next();
                C2Token id = lex.next();
                if (id.type != C2TokType::IDENT) errTok(id);
                auto items = parseDeclaratorsAfterFirstName(typeFromTok(tp.type), id.text);
                stmts.push_back(make_shared<DeclStmt>(items));
            } else {
                stmts.push_back(parseStatement());
            }
        }
        scopes.pop_back();
        return make_shared<BlockStmt>(stmts);
    }

    vector<DeclItem> parseDeclaratorsAfterFirstName(DType tp, const string& firstName) {
        vector<DeclItem> items;
        string name = firstName;
        while (true) {
            bool isArr = false;
            int sz = 0;
            if (lex.peek().type == C2TokType::LBRACK) {
                isArr = true;
                sz = parseArraySize();
            }
            items.push_back(DeclItem(tp, name, isArr, sz));
            addParseVar(name);
            C2Token p = lex.peek();
            if (p.type == C2TokType::COMMA) {
                lex.next();
                C2Token id = lex.next();
                if (id.type != C2TokType::IDENT) errTok(id);
                name = id.text;
                continue;
            }
            break;
        }
        expect(C2TokType::SEMI);
        return items;
    }

    shared_ptr<Stmt> parseStatement() {
        C2Token p = lex.peek();
        if (p.type == C2TokType::SEMI) {
            lex.next();
            return make_shared<NullStmt>();
        }
        if (p.type == C2TokType::LBRACE) return parseBlock();
        if (p.type == C2TokType::KW_IF) {
            lex.next();
            expect(C2TokType::LPAREN);
            auto cond = parseExpression();
            expect(C2TokType::RPAREN);
            auto thenS = parseStatement();
            shared_ptr<Stmt> elseS;
            C2Token e = lex.peek();
            if (e.type == C2TokType::KW_ELSE) {
                lex.next();
                elseS = parseStatement();
            }
            return make_shared<IfStmt>(cond, thenS, elseS);
        }
        if (p.type == C2TokType::KW_WHILE) {
            lex.next();
            expect(C2TokType::LPAREN);
            auto cond = parseExpression();
            expect(C2TokType::RPAREN);
            auto body = parseStatement();
            return make_shared<WhileStmt>(cond, body);
        }
        if (p.type == C2TokType::KW_DO) {
            lex.next();
            auto body = parseStatement();
            expect(C2TokType::KW_WHILE);
            expect(C2TokType::LPAREN);
            auto cond = parseExpression();
            expect(C2TokType::RPAREN);
            expect(C2TokType::SEMI);
            return make_shared<DoWhileStmt>(body, cond);
        }
        if (p.type == C2TokType::KW_RETURN) {
            C2Token r = lex.next();
            (void)r;
            if (lex.peek().type == C2TokType::SEMI) {
                lex.next();
                return make_shared<ReturnStmt>(false, nullptr);
            }
            auto e = parseExpression();
            expect(C2TokType::SEMI);
            return make_shared<ReturnStmt>(true, e);
        }
        auto e = parseExpression();
        expect(C2TokType::SEMI);
        return make_shared<ExprStmt>(e);
    }

    vector<Param> parseParams() {
        vector<Param> params;
        expect(C2TokType::LPAREN);
        if (lex.peek().type == C2TokType::RPAREN) {
            lex.next();
            return params;
        }
        if (lex.peek().type == C2TokType::KW_VOID) {
            C2Token v = lex.next();
            (void)v;
            expect(C2TokType::RPAREN);
            return params;
        }
        while (true) {
            C2Token tp = lex.next();
            if (!isTypeTok(tp.type)) errTok(tp);
            Param pr;
            pr.type = typeFromTok(tp.type);
            if (lex.peek().type == C2TokType::AMP) {
                lex.next();
                pr.isRef = true;
            }
            C2Token id = lex.next();
            if (id.type != C2TokType::IDENT) errTok(id);
            pr.name = id.text;
            if (lex.peek().type == C2TokType::LBRACK) {
                pr.isArray = true;
                pr.arraySize = parseArraySize();
            }
            params.push_back(pr);
            if (!scopes.empty()) scopes.back()[pr.name] = true;
            C2Token p = lex.peek();
            if (p.type == C2TokType::COMMA) { lex.next(); continue; }
            if (p.type == C2TokType::RPAREN) { lex.next(); break; }
            errTok(p);
        }
        return params;
    }

    shared_ptr<TopItem> parseNext() {
        resetState();
        C2Token first;
        try {
            first = lex.peek();
        } catch (const LexErr& e) {
            int start = (lex.lastConsumedLine > 0 ? lex.lastConsumedLine + 1 : 1);
            lex.lastConsumedLine = e.line;
            throw C2Error::lex(e.line - start + 1, e.ch, e.line);
        }
        if (first.type == C2TokType::END) return nullptr;
        entryStartLine = (lex.lastConsumedLine > 0 ? lex.lastConsumedLine + 1 : 1);
        try {
            C2Token p = lex.peek();
            if (p.type == C2TokType::KW_VOID) {
                lex.next();
                C2Token id = lex.next();
                if (id.type != C2TokType::IDENT) errTok(id);
                currentFunction = id.text;
                scopes.push_back({});
                auto params = parseParams();
                auto body = parseBlock();
                scopes.clear();
                currentFunction.clear();
                auto fn = make_shared<FunctionDef>();
                fn->returnType = DType::VOID;
                fn->name = id.text;
                fn->params = params;
                fn->body = body;
                auto item = make_shared<TopItem>();
                item->kind = TopItem::FUNCDEF;
                item->func = fn;
                return item;
            }
            if (isTypeTok(p.type)) {
                C2Token tp = lex.next();
                C2Token id = lex.next();
                if (id.type != C2TokType::IDENT) errTok(id);
                C2Token after = lex.peek();
                if (after.type == C2TokType::LPAREN) {
                    currentFunction = id.text;
                    scopes.push_back({});
                    auto params = parseParams();
                    auto body = parseBlock();
                    scopes.clear();
                    currentFunction.clear();
                    auto fn = make_shared<FunctionDef>();
                    fn->returnType = typeFromTok(tp.type);
                    fn->name = id.text;
                    fn->params = params;
                    fn->body = body;
                    auto item = make_shared<TopItem>();
                    item->kind = TopItem::FUNCDEF;
                    item->func = fn;
                    return item;
                }
                auto items = parseDeclaratorsAfterFirstName(typeFromTok(tp.type), id.text);
                auto item = make_shared<TopItem>();
                item->kind = TopItem::VARDEF;
                item->decls = items;
                return item;
            }
            auto stmt = parseStatement();
            auto item = make_shared<TopItem>();
            item->kind = TopItem::STMT;
            item->stmt = stmt;
            return item;
        } catch (const LexErr& e) {
            lex.lastConsumedLine = e.line;
            throw C2Error::lex(relLine(e.line), e.ch, e.line);
        }
    }
};

string Interp::typeName(DType t) const {
    switch (t) {
        case DType::INT: return "int";
        case DType::FLOAT: return "float";
        case DType::CHAR: return "char";
        case DType::BOOL: return "bool";
        case DType::STRING: return "string";
        case DType::VOID: return "void";
    }
    return "";
}

Variable* Interp::lookupVar(const string& name) {
    for (int i = (int)scopes.size() - 1; i >= 0; --i) {
        auto it = scopes[i]->vars.find(name);
        if (it != scopes[i]->vars.end()) return &it->second;
    }
    auto g = globals.find(name);
    if (g != globals.end()) return &g->second;
    return nullptr;
}

void Interp::pushScope() { scopes.push_back(make_shared<Scope>()); }
void Interp::popScope() { if (!scopes.empty()) scopes.pop_back(); }

Value Interp::makeDefault(DType t) {
    Value v;
    if (t == DType::INT) { v.kind = Value::INT; v.i = 0; }
    else if (t == DType::FLOAT) { v.kind = Value::FLOAT; v.f = 0.0; }
    else if (t == DType::CHAR) { v.kind = Value::CHAR; v.c = '\0'; }
    else if (t == DType::BOOL) { v.kind = Value::BOOL; v.b = false; }
    else if (t == DType::STRING) { v.kind = Value::STRING; v.s = ""; }
    else { v.kind = Value::VOIDV; }
    return v;
}

Value Interp::makeArrayValue(DType t, int n) {
    Value v;
    v.kind = Value::ARRAY;
    v.arr = make_shared<ArrayData>();
    v.arr->elemType = t;
    v.arr->size = n;
    for (int i = 0; i < n; ++i) v.arr->elems.push_back(make_shared<Value>(makeDefault(t)));
    return v;
}

void Interp::declareLocal(DType t, const string& name, bool isArray, int size) {
    Variable v;
    v.name = name;
    v.type = t;
    v.isArray = isArray;
    v.arraySize = size;
    Value val = isArray ? makeArrayValue(t, size) : makeDefault(t);
    v.slot = make_shared<Value>(val);
    if (scopes.empty()) pushScope();
    scopes.back()->vars[name] = v;
}

void Interp::declareGlobal(DType t, const string& name, bool isArray, int size) {
    Variable v;
    v.name = name;
    v.type = t;
    v.isArray = isArray;
    v.arraySize = size;
    Value val = isArray ? makeArrayValue(t, size) : makeDefault(t);
    v.slot = make_shared<Value>(val);
    globals[name] = v;
}

bool Interp::truthy(const Value& v) const {
    if (v.kind == Value::BOOL) return v.b;
    if (v.kind == Value::INT) return v.i != 0;
    if (v.kind == Value::FLOAT) return v.f != 0.0;
    if (v.kind == Value::CHAR) return v.c != 0;
    return false;
}

long long Interp::toInt(const Value& v) const {
    if (v.kind == Value::INT) return v.i;
    if (v.kind == Value::FLOAT) return (long long)v.f;
    if (v.kind == Value::CHAR) return (long long)(unsigned char)v.c;
    if (v.kind == Value::BOOL) return v.b ? 1 : 0;
    return 0;
}

double Interp::toFloat(const Value& v) const {
    if (v.kind == Value::INT) return (double)v.i;
    if (v.kind == Value::FLOAT) return v.f;
    if (v.kind == Value::CHAR) return (double)(unsigned char)v.c;
    if (v.kind == Value::BOOL) return v.b ? 1.0 : 0.0;
    return 0.0;
}

string Interp::valueToOutput(const Value& v) const {
    if (v.kind == Value::STRING) return v.s;
    if (v.kind == Value::CHAR) return string(1, v.c);
    if (v.kind == Value::BOOL) return v.b ? "true" : "false";
    if (v.kind == Value::INT) return to_string(v.i);
    if (v.kind == Value::FLOAT) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%.3f", v.f);
        return string(buf);
    }
    return "";
}

string Interp::valueToConcat(const Value& v) const {
    return valueToOutput(v);
}

void Interp::printValue(const Value& v) const {
    cout << valueToOutput(v);
}

Value Interp::applyCommon(const string& op, const Value& a, const Value& b) {
    if (op == "+" && (a.kind == Value::STRING || b.kind == Value::STRING)) {
        Value r; r.kind = Value::STRING;
        r.s = valueToConcat(a) + valueToConcat(b);
        return r;
    }
    if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
        bool res = false;
        if (a.kind == Value::STRING && b.kind == Value::STRING) {
            if (op == "==") res = a.s == b.s;
            else if (op == "!=") res = a.s != b.s;
            else if (op == "<") res = a.s < b.s;
            else if (op == ">") res = a.s > b.s;
            else if (op == "<=") res = a.s <= b.s;
            else res = a.s >= b.s;
        } else if (a.kind == Value::BOOL || b.kind == Value::BOOL) {
            bool x = a.kind == Value::BOOL ? a.b : truthy(a);
            bool y = b.kind == Value::BOOL ? b.b : truthy(b);
            if (op == "==") res = x == y;
            else if (op == "!=") res = x != y;
            else res = false;
        } else {
            double x = toFloat(a), y = toFloat(b);
            const double eps = 0.0001;
            if (op == "==") res = fabs(x - y) <= eps;
            else if (op == "!=") res = fabs(x - y) > eps;
            else if (op == "<") res = x < y - eps;
            else if (op == ">") res = x > y + eps;
            else if (op == "<=") res = x <= y + eps;
            else if (op == ">=") res = x >= y - eps;
        }
        Value r; r.kind = Value::BOOL; r.b = res;
        return r;
    }
    if (op == "&" || op == "|" || op == "^") {
        long long x = toInt(a), y = toInt(b);
        Value r; r.kind = Value::INT;
        if (op == "&") r.i = x & y;
        else if (op == "|") r.i = x | y;
        else r.i = x ^ y;
        return r;
    }
    if (op == "<<" || op == ">>") {
        long long x = toInt(a), y = toInt(b);
        Value r; r.kind = Value::INT;
        if (op == "<<") r.i = x << y;
        else r.i = x >> y;
        return r;
    }
    bool useFloat = a.kind == Value::FLOAT || b.kind == Value::FLOAT;
    if (useFloat) {
        double x = toFloat(a), y = toFloat(b);
        Value r; r.kind = Value::FLOAT;
        if (op == "+") r.f = x + y;
        else if (op == "-") r.f = x - y;
        else if (op == "*") r.f = x * y;
        else if (op == "/") {
            if (y == 0.0) throw RuntimeErr("Error");
            r.f = x / y;
        } else if (op == "%") {
            long long xi = toInt(a), yi = toInt(b);
            if (yi == 0) throw RuntimeErr("Error");
            r.kind = Value::INT;
            r.i = xi % yi;
        } else throw RuntimeErr("Error");
        return r;
    }
    long long x = toInt(a), y = toInt(b);
    Value r; r.kind = Value::INT;
    if (op == "+") r.i = x + y;
    else if (op == "-") r.i = x - y;
    else if (op == "*") r.i = x * y;
    else if (op == "/") {
        if (y == 0) throw RuntimeErr("Error");
        r.i = x / y;
    } else if (op == "%") {
        if (y == 0) throw RuntimeErr("Error");
        r.i = x % y;
    } else throw RuntimeErr("Error");
    return r;
}

Value Interp::systemCall(const string& name, const vector<shared_ptr<Expr>>& args) {
    if (name == "Done") { done = true; Value v; v.kind = Value::VOIDV; return v; }
    if (name == "ListAllVariables") {
        for (auto& pr : globals) cout << pr.first << "\n";
        Value v; v.kind = Value::VOIDV; return v;
    }
    if (name == "ListAllFunctions") {
        for (auto& pr : functions) cout << pr.first << "()\n";
        Value v; v.kind = Value::VOIDV; return v;
    }
    if (name == "ListVariable" || name == "ListFunction") {
        if (args.empty()) { Value v; v.kind = Value::VOIDV; return v; }
        Value av = args[0]->eval(*this);
        if (av.kind != Value::STRING) { Value v; v.kind = Value::VOIDV; return v; }
        if (name == "ListVariable") {
            auto it = globals.find(av.s);
            if (it != globals.end()) {
                Variable& var = it->second;
                cout << typeName(var.type) << " " << var.name;
                if (var.isArray) cout << "[ " << var.arraySize << " ]";
                cout << " ;\n";
            }
        } else {
            auto it = functions.find(av.s);
            if (it != functions.end()) {
                cout << it->second->pretty(0) << "\n";
            }
        }
        Value v; v.kind = Value::VOIDV; return v;
    }
    Value v; v.kind = Value::VOIDV; return v;
}

Value Interp::callFunction(const string& name, const vector<shared_ptr<Expr>>& args) {
    if (name == "ListAllVariables" || name == "ListAllFunctions" ||
        name == "ListVariable" || name == "ListFunction" || name == "Done") {
        return systemCall(name, args);
    }
    auto it = functions.find(name);
    if (it == functions.end()) throw RuntimeErr("Undefined identifier : '" + name + "'");
    shared_ptr<FunctionDef> fn = it->second;
    vector<Value> argVals(fn->params.size());
    vector<shared_ptr<Value>> argSlots(fn->params.size());
    for (size_t i = 0; i < fn->params.size(); ++i) {
        const Param& pr = fn->params[i];
        if (i >= args.size()) continue;
        if (pr.isArray) argVals[i] = args[i]->eval(*this);
        else if (pr.isRef) argSlots[i] = args[i]->lvalue(*this);
        else argVals[i] = args[i]->eval(*this);
    }
    vector<shared_ptr<Scope>> savedScopes = scopes;
    scopes.clear();
    pushScope();
    for (size_t i = 0; i < fn->params.size(); ++i) {
        const Param& pr = fn->params[i];
        Variable pv;
        pv.name = pr.name;
        pv.type = pr.type;
        pv.isArray = pr.isArray;
        pv.arraySize = pr.arraySize;
        if (pr.isArray) {
            Value av;
            if (i < args.size()) av = argVals[i];
            else av = makeArrayValue(pr.type, pr.arraySize);
            pv.slot = make_shared<Value>(av);
        } else if (pr.isRef) {
            if (i < args.size()) pv.slot = argSlots[i];
            else pv.slot = make_shared<Value>(makeDefault(pr.type));
        } else {
            Value av;
            if (i < args.size()) av = argVals[i];
            else av = makeDefault(pr.type);
            pv.slot = make_shared<Value>(av);
        }
        scopes.back()->vars[pv.name] = pv;
    }
    Value ret;
    ret.kind = Value::VOIDV;
    try {
        fn->body->exec(*this);
    } catch (const ReturnSignal& rs) {
        if (rs.hasVal) ret = rs.val;
        else { ret.kind = Value::VOIDV; }
    } catch (...) {
        scopes = std::move(savedScopes);
        throw;
    }
    scopes = std::move(savedScopes);
    return ret;
}

void Interp::exec(Stmt* s) { s->exec(*this); }

class C234App {
public:
    Interp interp;
    C2Lexer lex;
    Parser parser;

    explicit C234App(string src) : lex(std::move(src)), parser(lex, interp) {}

    void run() {
        cout << "Our-C running ...\n";
        while (true) {
            cout << "> ";
            try {
                auto item = parser.parseNext();
                if (!item) {
                    cout << "Our-C exited ...\n";
                    break;
                }
                if (item->kind == TopItem::VARDEF) {
                    for (auto& d : item->decls) {
                        bool exists = interp.globals.count(d.name) > 0;
                        if (exists) cout << "New definition of " << d.name << " entered ...\n";
                        else cout << "Definition of " << d.name << " entered ...\n";
                        interp.declareGlobal(d.type, d.name, d.isArray, d.size);
                    }
                } else if (item->kind == TopItem::FUNCDEF) {
                    auto fn = item->func;
                    bool exists = interp.functions.count(fn->name) > 0;
                    if (exists) cout << "New definition of " << fn->name << "() entered ...\n";
                    else cout << "Definition of " << fn->name << "() entered ...\n";
                    interp.functions[fn->name] = fn;
                } else {
                    bool isSystem = false;
                    if (auto es = dynamic_pointer_cast<ExprStmt>(item->stmt)) {
                        if (auto ce = dynamic_pointer_cast<CallExpr>(es->expr)) {
                            if (ce->name == "ListAllVariables" || ce->name == "ListAllFunctions" ||
                                ce->name == "ListVariable" || ce->name == "ListFunction" || ce->name == "Done") {
                                isSystem = true;
                                interp.callFunction(ce->name, ce->args);
                            }
                        }
                    }
#if PROJECT >= 3
                    if (!isSystem) interp.exec(item->stmt.get());
#else
                    (void)isSystem;
#endif
                    if (interp.done) {
                        cout << "Our-C exited ...\n";
                        break;
                    }
                    cout << "Statement executed ...\n";
                }
            } catch (const C2Error& e) {
                cout << e.msg << "\n";
                if (e.physLine > 0) {
                    lex.lastConsumedLine = e.physLine;
                    lex.recoverAfterLine(e.physLine);
                } else lex.skipRestOfLine();
                parser.resetState();
            } catch (const RuntimeErr& e) {
                cout << e.msg << "\n";
                cout << "Statement executed ...\n";
                lex.skipRestOfLine();
                parser.resetState();
            } catch (const ReturnSignal&) {
                lex.skipRestOfLine();
                parser.resetState();
            }
        }
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    string data((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    size_t nl = data.find('\n');
    if (nl != string::npos) data = data.substr(nl + 1);
    else data.clear();
    C234App app(data);
    app.run();
    return 0;
}

#endif
