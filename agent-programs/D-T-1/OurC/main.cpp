#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <cctype>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <iomanip>

#ifndef PROJECT
#define PROJECT 2
#endif
#ifndef P2_A
#define P2_A 0
#endif
#ifndef P2_F
#define P2_F 27
#endif
#ifndef P2_D
#define P2_D 0
#endif
#ifndef P2_X
#define P2_X 0
#endif
#ifndef P2_U
#define P2_U 0
#endif

enum class VType { INT, FLOAT, BOOL, STRING, CHAR, VOID };

class Value;
using ValPtr = std::shared_ptr<Value>;

class Value {
public:
    VType type;
    explicit Value(VType t) : type(t) {}
    virtual ~Value() {}
    virtual std::string display() const = 0;
};

class IntValue : public Value {
public:
    long long v;
    explicit IntValue(long long x = 0) : Value(VType::INT), v(x) {}
    std::string display() const override { return std::to_string(v); }
};
class FloatValue : public Value {
public:
    double v;
    explicit FloatValue(double x = 0.0) : Value(VType::FLOAT), v(x) {}
    std::string display() const override {
        std::ostringstream os;
        os << std::fixed << std::setprecision(3) << v;
        return os.str();
    }
};
class BoolValue : public Value {
public:
    bool v;
    explicit BoolValue(bool x = false) : Value(VType::BOOL), v(x) {}
    std::string display() const override { return v ? "true" : "false"; }
};
class StringValue : public Value {
public:
    std::string v;
    explicit StringValue(std::string x = std::string()) : Value(VType::STRING), v(std::move(x)) {}
    std::string display() const override { return v; }
};
class CharValue : public Value {
public:
    char v;
    explicit CharValue(char x = '\0') : Value(VType::CHAR), v(x) {}
    std::string display() const override { return std::string(1, v); }
};
class VoidValue : public Value {
public:
    VoidValue() : Value(VType::VOID) {}
    std::string display() const override { return ""; }
};
class ArrayValue : public Value {
public:
    VType elemType;
    std::vector<ValPtr> elems;
    ArrayValue(VType et, long long n);
    std::string display() const override { return "<array>"; }
};

ArrayValue::ArrayValue(VType et, long long n) : Value(VType::INT), elemType(et) {
    if (n < 0) n = 0;
    elems.reserve((size_t)n);
    for (long long i = 0; i < n; ++i) {
        switch (et) {
            case VType::INT: elems.push_back(std::make_shared<IntValue>(0)); break;
            case VType::FLOAT: elems.push_back(std::make_shared<FloatValue>(0.0)); break;
            case VType::BOOL: elems.push_back(std::make_shared<BoolValue>(false)); break;
            case VType::STRING: elems.push_back(std::make_shared<StringValue>("")); break;
            case VType::CHAR: elems.push_back(std::make_shared<CharValue>('\0')); break;
            default: elems.push_back(std::make_shared<VoidValue>()); break;
        }
    }
}

class CError : public std::exception {
public:
    std::string msg;
    int line;
    explicit CError(std::string m, int ln = 0) : msg(std::move(m)), line(ln) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

class ReturnSignal : public std::exception {
public:
    ValPtr value;
    explicit ReturnSignal(ValPtr v) : value(std::move(v)) {}
};
class BreakSignal : public std::exception {};
class ContinueSignal : public std::exception {};

enum class TokKind { IDENT, INT_LIT, FLOAT_LIT, STRING_LIT, CHAR_LIT, OP, ERROR, END };
struct Token {
    TokKind kind = TokKind::END;
    std::string text;
    long long ival = 0;
    double fval = 0.0;
    char cval = '\0';
    std::string sval;
    int line = 1;
};

class Scanner {
public:
    std::string src;
    size_t pos = 0;
    int line = 1;
    explicit Scanner(std::string s) : src(std::move(s)) {}

    std::vector<Token> scanAll() {
        std::vector<Token> out;
        while (true) {
            Token t = nextToken();
            out.push_back(t);
            if (t.kind == TokKind::END) break;
        }
        return out;
    }
private:
    bool isIdentStart(char c) const { return std::isalpha((unsigned char)c) || c == '_'; }
    bool isIdentChar(char c) const { return std::isalnum((unsigned char)c) || c == '_'; }
    char peek(size_t off = 0) const { return pos + off < src.size() ? src[pos + off] : '\0'; }
    char get() {
        char c = pos < src.size() ? src[pos++] : '\0';
        if (c == '\n') line++;
        return c;
    }
    void skipSpaceComments() {
        while (pos < src.size()) {
            char c = peek();
            if (std::isspace((unsigned char)c)) { get(); continue; }
            if (c == '/' && peek(1) == '/') {
                while (pos < src.size() && peek() != '\n') get();
                continue;
            }
            if (c == '/' && peek(1) == '*') {
                get(); get();
                while (pos < src.size()) {
                    if (peek() == '*' && peek(1) == '/') { get(); get(); break; }
                    get();
                }
                continue;
            }
            break;
        }
    }
    std::string readEscape() {
        char c = get();
        switch (c) {
            case 'n': return "\n";
            case 't': return "\t";
            case 'r': return "\r";
            case '\\': return "\\";
            case '"': return "\"";
            case '\'': return "'";
            case '0': return std::string(1, '\0');
            default: return std::string(1, c);
        }
    }
    Token nextToken() {
        skipSpaceComments();
        Token t;
        t.line = line;
        if (pos >= src.size()) { t.kind = TokKind::END; return t; }
        char c = peek();
        if (isIdentStart(c)) {
            std::string id;
            while (pos < src.size() && isIdentChar(peek())) id += get();
            t.kind = TokKind::IDENT;
            t.text = id;
            return t;
        }
        if (std::isdigit((unsigned char)c)) {
            std::string num;
            bool isFloat = false;
            while (pos < src.size() && std::isdigit((unsigned char)peek())) num += get();
            if (peek() == '.' && std::isdigit((unsigned char)peek(1))) {
                isFloat = true;
                num += get();
                while (pos < src.size() && std::isdigit((unsigned char)peek())) num += get();
            }
            if (isFloat) {
                t.kind = TokKind::FLOAT_LIT;
                t.text = num;
                t.fval = std::strtod(num.c_str(), nullptr);
            } else {
                t.kind = TokKind::INT_LIT;
                t.text = num;
                t.ival = std::strtoll(num.c_str(), nullptr, 10);
            }
            return t;
        }
        if (c == '"') {
            get();
            std::string s;
            while (pos < src.size() && peek() != '"') {
                char ch = get();
                if (ch == '\\') s += readEscape();
                else s += ch;
            }
            if (pos < src.size() && peek() == '"') get();
            t.kind = TokKind::STRING_LIT;
            t.text = "\"" + s + "\"";
            t.sval = s;
            return t;
        }
        if (c == '\'') {
            get();
            std::string s;
            while (pos < src.size() && peek() != '\'') {
                char ch = get();
                if (ch == '\\') s += readEscape();
                else s += ch;
            }
            if (pos < src.size() && peek() == '\'') get();
            t.kind = TokKind::CHAR_LIT;
            t.sval = s;
            t.cval = s.empty() ? '\0' : s[0];
            t.text = "'" + s + "'";
            return t;
        }
        std::string two;
        two += c;
        if (pos + 1 < src.size()) two += peek(1);
        static const std::vector<std::string> multi = {
            "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ":="
        };
        for (auto& m : multi) {
            if (two == m) {
                get(); get();
                t.kind = TokKind::OP;
                t.text = m;
                return t;
            }
        }
        if (c == '.' && std::isdigit((unsigned char)peek(1))) {
            std::string num;
            num += get();
            while (pos < src.size() && std::isdigit((unsigned char)peek())) num += get();
            t.kind = TokKind::FLOAT_LIT;
            t.text = num;
            t.fval = std::strtod(num.c_str(), nullptr);
            return t;
        }
        std::string singles = "+-*/%=<>!(){}[],;?:&|^~";
#if PROJECT == 1
        singles = "+-*/=<>!();";
#endif
        get();
        if (singles.find(c) != std::string::npos) {
            t.kind = TokKind::OP;
            t.text = std::string(1, c);
        } else {
            t.kind = TokKind::ERROR;
            t.text = std::string(1, c);
        }
        return t;
    }
};

class Expr;
class Stmt;
class Interpreter;
using ExprPtr = std::shared_ptr<Expr>;
using StmtPtr = std::shared_ptr<Stmt>;

enum class OpKind {
    ADD, SUB, MUL, DIV, MOD, SHL, SHR,
    LT, LE, GT, GE, EQ, NE, AND, OR,
    BAND, BOR, BXOR,
    NEG, NOT, POS, BNOT
};

class Expr {
public:
    virtual ~Expr() {}
    virtual ValPtr eval(Interpreter& in) = 0;
};

class IntExpr : public Expr {
public:
    long long v;
    explicit IntExpr(long long x) : v(x) {}
    ValPtr eval(Interpreter&) override { return std::make_shared<IntValue>(v); }
};
class FloatExpr : public Expr {
public:
    double v;
    explicit FloatExpr(double x) : v(x) {}
    ValPtr eval(Interpreter&) override { return std::make_shared<FloatValue>(v); }
};
class BoolExpr : public Expr {
public:
    bool v;
    explicit BoolExpr(bool x) : v(x) {}
    ValPtr eval(Interpreter&) override { return std::make_shared<BoolValue>(v); }
};
class StringExpr : public Expr {
public:
    std::string v;
    explicit StringExpr(std::string x) : v(std::move(x)) {}
    ValPtr eval(Interpreter&) override { return std::make_shared<StringValue>(v); }
};
class CharExpr : public Expr {
public:
    char v;
    explicit CharExpr(char x) : v(x) {}
    ValPtr eval(Interpreter&) override { return std::make_shared<CharValue>(v); }
};

class VarExpr : public Expr {
public:
    std::string name;
    int line = 0;
    explicit VarExpr(std::string n, int ln = 0) : name(std::move(n)), line(ln) {}
    ValPtr eval(Interpreter& in) override;
};

class DynAssignExpr : public Expr {
public:
    std::string name;
    std::string op;
    ExprPtr rhs;
    int line = 0;
    DynAssignExpr(std::string n, std::string o, ExprPtr r, int ln = 0)
        : name(std::move(n)), op(std::move(o)), rhs(std::move(r)), line(ln) {}
    ValPtr eval(Interpreter& in) override;
};

class ArrayAccessExpr : public Expr {
public:
    std::string name;
    ExprPtr index;
    ArrayAccessExpr(std::string n, ExprPtr idx) : name(std::move(n)), index(std::move(idx)) {}
    ValPtr eval(Interpreter& in) override;
};

class AssignExpr : public Expr {
public:
    ExprPtr target;
    std::string op;
    ExprPtr rhs;
    AssignExpr(ExprPtr t, std::string o, ExprPtr r) : target(std::move(t)), op(std::move(o)), rhs(std::move(r)) {}
    ValPtr eval(Interpreter& in) override;
};

class BinaryExpr : public Expr {
public:
    OpKind op;
    ExprPtr lhs, rhs;
    BinaryExpr(OpKind o, ExprPtr l, ExprPtr r) : op(o), lhs(std::move(l)), rhs(std::move(r)) {}
    ValPtr eval(Interpreter& in) override;
};

class UnaryExpr : public Expr {
public:
    OpKind op;
    ExprPtr operand;
    UnaryExpr(OpKind o, ExprPtr e) : op(o), operand(std::move(e)) {}
    ValPtr eval(Interpreter& in) override;
};

class ConditionalExpr : public Expr {
public:
    ExprPtr cond, thenE, elseE;
    ConditionalExpr(ExprPtr c, ExprPtr t, ExprPtr e)
        : cond(std::move(c)), thenE(std::move(t)), elseE(std::move(e)) {}
    ValPtr eval(Interpreter& in) override;
};

class CommaExpr : public Expr {
public:
    ExprPtr lhs, rhs;
    CommaExpr(ExprPtr l, ExprPtr r) : lhs(std::move(l)), rhs(std::move(r)) {}
    ValPtr eval(Interpreter& in) override;
};

class CallExpr : public Expr {
public:
    std::string name;
    std::vector<ExprPtr> args;
    CallExpr(std::string n, std::vector<ExprPtr> a) : name(std::move(n)), args(std::move(a)) {}
    ValPtr eval(Interpreter& in) override;
};

class IncDecExpr : public Expr {
public:
    ExprPtr target;
    bool inc = true;
    bool prefix = false;
    IncDecExpr(ExprPtr t, bool i, bool p) : target(std::move(t)), inc(i), prefix(p) {}
    ValPtr eval(Interpreter& in) override;
};

struct Declarator {
    std::string name;
    bool isArray = false;
    int arraySize = 0;
    ExprPtr init;
};

class Stmt {
public:
    virtual ~Stmt() {}
    virtual void exec(Interpreter& in) = 0;
};

class DeclStmt : public Stmt {
public:
    VType baseType;
    std::vector<Declarator> decls;
    explicit DeclStmt(VType t) : baseType(t) {}
    void exec(Interpreter& in) override;
};

class ExprStmt : public Stmt {
public:
    ExprPtr expr;
    explicit ExprStmt(ExprPtr e) : expr(std::move(e)) {}
    void exec(Interpreter& in) override;
};

class CoutStmt : public Stmt {
public:
    std::vector<ExprPtr> parts;
    void exec(Interpreter& in) override;
};

class CinStmt : public Stmt {
public:
    std::vector<ExprPtr> targets;
    void exec(Interpreter& in) override;
};

class BlockStmt : public Stmt {
public:
    std::vector<StmtPtr> stmts;
    void exec(Interpreter& in) override;
};

class IfStmt : public Stmt {
public:
    ExprPtr cond;
    StmtPtr thenS, elseS;
    void exec(Interpreter& in) override;
};

class WhileStmt : public Stmt {
public:
    ExprPtr cond;
    StmtPtr body;
    void exec(Interpreter& in) override;
};

class DoWhileStmt : public Stmt {
public:
    StmtPtr body;
    ExprPtr cond;
    void exec(Interpreter& in) override;
};

class ForStmt : public Stmt {
public:
    StmtPtr init;
    ExprPtr cond;
    ExprPtr step;
    StmtPtr body;
    void exec(Interpreter& in) override;
};

class ReturnStmt : public Stmt {
public:
    ExprPtr expr;
    explicit ReturnStmt(ExprPtr e) : expr(std::move(e)) {}
    void exec(Interpreter& in) override;
};

class BreakStmt : public Stmt {
public:
    void exec(Interpreter& in) override;
};
class ContinueStmt : public Stmt {
public:
    void exec(Interpreter& in) override;
};
class EmptyStmt : public Stmt {
public:
    void exec(Interpreter& in) override;
};

class VarValue {
public:
    std::shared_ptr<ValPtr> cell;
    VarValue() : cell(std::make_shared<ValPtr>()) {}
    VarValue(const ValPtr& v) : cell(std::make_shared<ValPtr>(v)) {}
    void bind(ValPtr* p) { cell = std::shared_ptr<ValPtr>(p, [](ValPtr*) {}); }
    VarValue& operator=(const ValPtr& v) { *cell = v; return *this; }
    operator ValPtr() const { return *cell; }
    ValPtr get() const { return *cell; }
};

struct Variable {
    VType type = VType::INT;
    bool isArray = false;
    int arraySize = 0;
    VarValue value;
};

class Environment {
public:
    std::shared_ptr<Environment> parent;
    std::unordered_map<std::string, Variable> vars;
    std::unordered_map<std::string, Variable*> aliases;
    explicit Environment(std::shared_ptr<Environment> p = nullptr) : parent(std::move(p)) {}
    Variable* find(const std::string& n) {
        auto it = vars.find(n);
        if (it != vars.end()) return &it->second;
        auto ai = aliases.find(n);
        if (ai != aliases.end()) return ai->second;
        return parent ? parent->find(n) : nullptr;
    }
};

struct FunctionParam {
    VType type;
    std::string name;
    bool isArray = false;
    bool isRef = false;
    int arraySize = 0;
};

class FunctionDef {
public:
    std::string name;
    VType returnType = VType::VOID;
    std::vector<FunctionParam> params;
    std::shared_ptr<BlockStmt> body;
};

class Interpreter {
public:
    std::shared_ptr<Environment> global;
    std::shared_ptr<Environment> current;
    std::unordered_map<std::string, std::shared_ptr<FunctionDef>> functions;
    int callDepth = 0;
    bool p1Mode = false;
    int p1ExprLine = 1;
    std::vector<Token>* tokenStream = nullptr;
    size_t* tokenPos = nullptr;
    bool readInputToken(Token& out) {
        if (!tokenStream || !tokenPos) return false;
        if (*tokenPos >= tokenStream->size()) return false;
        out = (*tokenStream)[*tokenPos];
        if (out.kind == TokKind::END) return false;
        (*tokenPos)++;
        return true;
    }
    static std::string vtypeStr(VType t) {
        switch (t) {
            case VType::INT: return "int";
            case VType::FLOAT: return "float";
            case VType::BOOL: return "bool";
            case VType::STRING: return "string";
            case VType::CHAR: return "char";
            default: return "void";
        }
    }

    Interpreter() {
        global = std::make_shared<Environment>();
        current = global;
    }

    static ValPtr defaultValue(VType t) {
        switch (t) {
            case VType::INT: return std::make_shared<IntValue>(0);
            case VType::FLOAT: return std::make_shared<FloatValue>(0.0);
            case VType::BOOL: return std::make_shared<BoolValue>(false);
            case VType::STRING: return std::make_shared<StringValue>("");
            case VType::CHAR: return std::make_shared<CharValue>('\0');
            default: return std::make_shared<VoidValue>();
        }
    }

    ValPtr coerceAssign(VType target, ValPtr val) {
        if (!val) return defaultValue(target);
        if (target == val->type) return val;
        if ((target == VType::INT || target == VType::FLOAT) &&
            (val->type == VType::INT || val->type == VType::FLOAT || val->type == VType::CHAR)) {
            if (target == VType::INT) {
                if (val->type == VType::FLOAT) return std::make_shared<IntValue>((long long)std::static_pointer_cast<FloatValue>(val)->v);
                if (val->type == VType::CHAR) return std::make_shared<IntValue>((long long)(unsigned char)std::static_pointer_cast<CharValue>(val)->v);
                return std::make_shared<IntValue>(std::static_pointer_cast<IntValue>(val)->v);
            }
            if (val->type == VType::INT) return std::make_shared<FloatValue>((double)std::static_pointer_cast<IntValue>(val)->v);
            if (val->type == VType::CHAR) return std::make_shared<FloatValue>((double)(unsigned char)std::static_pointer_cast<CharValue>(val)->v);
            return std::make_shared<FloatValue>(std::static_pointer_cast<FloatValue>(val)->v);
        }
        if (target == VType::STRING && val->type == VType::CHAR)
            return std::make_shared<StringValue>(std::string(1, std::static_pointer_cast<CharValue>(val)->v));
        if (target == VType::CHAR && val->type == VType::STRING) {
            auto sv = std::static_pointer_cast<StringValue>(val);
            if (sv->v.size() == 1) return std::make_shared<CharValue>(sv->v[0]);
        }
        if (target == VType::INT && val->type == VType::BOOL)
            return std::make_shared<IntValue>(std::static_pointer_cast<BoolValue>(val)->v ? 1 : 0);
        if (target == VType::BOOL && val->type == VType::INT)
            return std::make_shared<BoolValue>(std::static_pointer_cast<IntValue>(val)->v != 0);
        throw CError("Type mismatch in assignment");
    }

    static bool isNumeric(const ValPtr& v) {
        return v && (v->type == VType::INT || v->type == VType::FLOAT || v->type == VType::CHAR);
    }
    static double asDouble(const ValPtr& v) {
        if (v->type == VType::INT) return (double)std::static_pointer_cast<IntValue>(v)->v;
        if (v->type == VType::CHAR) return (double)(unsigned char)std::static_pointer_cast<CharValue>(v)->v;
        return std::static_pointer_cast<FloatValue>(v)->v;
    }
    static long long asInt(const ValPtr& v) {
        if (v->type == VType::INT) return std::static_pointer_cast<IntValue>(v)->v;
        if (v->type == VType::CHAR) return (long long)(unsigned char)std::static_pointer_cast<CharValue>(v)->v;
        return (long long)std::static_pointer_cast<FloatValue>(v)->v;
    }
    static bool isStringish(const ValPtr& v) {
        return v && (v->type == VType::STRING || v->type == VType::CHAR);
    }
    static std::string asStringish(const ValPtr& v) {
        if (v->type == VType::STRING) return std::static_pointer_cast<StringValue>(v)->v;
        if (v->type == VType::CHAR) return std::string(1, std::static_pointer_cast<CharValue>(v)->v);
        throw CError("Type mismatch in string operation");
    }

    ValPtr binary(OpKind op, ValPtr a, ValPtr b) {
        switch (op) {
            case OpKind::AND:
                if (a->type != VType::BOOL || b->type != VType::BOOL) throw CError("Type mismatch in &&");
                return std::make_shared<BoolValue>(std::static_pointer_cast<BoolValue>(a)->v && std::static_pointer_cast<BoolValue>(b)->v);
            case OpKind::OR:
                if (a->type != VType::BOOL || b->type != VType::BOOL) throw CError("Type mismatch in ||");
                return std::make_shared<BoolValue>(std::static_pointer_cast<BoolValue>(a)->v || std::static_pointer_cast<BoolValue>(b)->v);
            case OpKind::ADD: {
                bool aStr = a->type == VType::STRING;
                bool bStr = b->type == VType::STRING;
                if (aStr || bStr) {
                    if (aStr && bStr) return std::make_shared<StringValue>(asStringish(a) + asStringish(b));
                    if (aStr && b->type == VType::CHAR) return std::make_shared<StringValue>(asStringish(a) + asStringish(b));
                    if (bStr && a->type == VType::CHAR) return std::make_shared<StringValue>(asStringish(a) + asStringish(b));
                    throw CError("Type mismatch in +");
                }
                if (!isNumeric(a) || !isNumeric(b)) throw CError("Type mismatch in +");
                if (a->type == VType::FLOAT || b->type == VType::FLOAT)
                    return std::make_shared<FloatValue>(p1Mode ? (double)(float)(asDouble(a) + asDouble(b)) : asDouble(a) + asDouble(b));
                return std::make_shared<IntValue>(asInt(a) + asInt(b));
            }
            case OpKind::SUB: case OpKind::MUL: {
                if (!isNumeric(a) || !isNumeric(b)) throw CError("Type mismatch in arithmetic");
                if (a->type == VType::FLOAT || b->type == VType::FLOAT) {
                    double x = asDouble(a), y = asDouble(b);
                    double fr = op == OpKind::SUB ? x - y : x * y; if (p1Mode) fr = (float)fr; return std::make_shared<FloatValue>(fr);
                }
                long long x = asInt(a), y = asInt(b);
                return std::make_shared<IntValue>(op == OpKind::SUB ? x - y : x * y);
            }
            case OpKind::DIV: {
                if (!isNumeric(a) || !isNumeric(b)) throw CError("Type mismatch in /");
                if (a->type == VType::FLOAT || b->type == VType::FLOAT) {
                    double y = asDouble(b);
                    if (y == 0.0) throw CError("Division by zero");
                    double fr = asDouble(a) / y; if (p1Mode) fr = (float)fr; return std::make_shared<FloatValue>(fr);
                }
                long long y = asInt(b);
                if (y == 0) throw CError("Division by zero");
                return std::make_shared<IntValue>(asInt(a) / y);
            }
            case OpKind::MOD: {
                if (!isNumeric(a) || !isNumeric(b)) throw CError("Type mismatch in %");
                if (a->type == VType::FLOAT || b->type == VType::FLOAT) throw CError("Type mismatch in %");
                long long y = asInt(b);
                if (y == 0) throw CError("Division by zero");
                return std::make_shared<IntValue>(asInt(a) % y);
            }
            case OpKind::SHL: case OpKind::SHR: {
                if (a->type != VType::INT || b->type != VType::INT) throw CError("Type mismatch in shift");
                long long x = std::static_pointer_cast<IntValue>(a)->v;
                long long y = std::static_pointer_cast<IntValue>(b)->v;
                return std::make_shared<IntValue>(op == OpKind::SHL ? (x << y) : (x >> y));
            }
            case OpKind::LT: case OpKind::LE: case OpKind::GT: case OpKind::GE: {
                bool aStr = a->type == VType::STRING;
                bool bStr = b->type == VType::STRING;
                if (aStr || bStr) {
                    if (!(isStringish(a) && isStringish(b))) throw CError("Type mismatch in comparison");
                    std::string x = asStringish(a), y = asStringish(b);
                    bool r = (op == OpKind::LT) ? (x < y) : (op == OpKind::LE) ? (x <= y) :
                             (op == OpKind::GT) ? (x > y) : (x >= y);
                    return std::make_shared<BoolValue>(r);
                }
                if (!isNumeric(a) || !isNumeric(b)) throw CError("Type mismatch in comparison");
                double x = asDouble(a), y = asDouble(b);
                bool r = (op == OpKind::LT) ? (x < y) : (op == OpKind::LE) ? (x <= y) :
                         (op == OpKind::GT) ? (x > y) : (x >= y);
                return std::make_shared<BoolValue>(r);
            }
            case OpKind::EQ: case OpKind::NE: {
                bool eq = false;
                if (a->type == VType::BOOL && b->type == VType::BOOL)
                    eq = (std::static_pointer_cast<BoolValue>(a)->v == std::static_pointer_cast<BoolValue>(b)->v);
                else if (a->type == VType::BOOL || b->type == VType::BOOL) throw CError("Type mismatch in equality");
                else if (a->type == VType::STRING || b->type == VType::STRING) {
                    if (!(isStringish(a) && isStringish(b))) throw CError("Type mismatch in equality");
                    eq = (asStringish(a) == asStringish(b));
                }
                else if (isNumeric(a) && isNumeric(b)) eq = (asDouble(a) == asDouble(b));
                else throw CError("Type mismatch in equality");
                return std::make_shared<BoolValue>(op == OpKind::EQ ? eq : !eq);
            }
            case OpKind::BAND: case OpKind::BOR: case OpKind::BXOR: {
                if (a->type != VType::INT || b->type != VType::INT) throw CError("Type mismatch in bitwise operation");
                long long x = std::static_pointer_cast<IntValue>(a)->v;
                long long y = std::static_pointer_cast<IntValue>(b)->v;
                long long r = op == OpKind::BAND ? (x & y) : op == OpKind::BOR ? (x | y) : (x ^ y);
                return std::make_shared<IntValue>(r);
            }
            default: break;
        }
        throw CError("Invalid binary operation");
    }

    Variable* lookupVar(const std::string& name) {
        Variable* v = current ? current->find(name) : nullptr;
        if (!v) throw CError("Undeclared variable: " + name);
        return v;
    }

    ValPtr unary(OpKind op, ValPtr v) {
        if (op == OpKind::BNOT) {
            if (v->type != VType::INT) throw CError("Type mismatch in ~");
            return std::make_shared<IntValue>(~std::static_pointer_cast<IntValue>(v)->v);
        }
        if (op == OpKind::NOT) {
            if (v->type != VType::BOOL) throw CError("Type mismatch in !");
            return std::make_shared<BoolValue>(!std::static_pointer_cast<BoolValue>(v)->v);
        }
        if (!isNumeric(v)) throw CError("Type mismatch in unary -");
        if (op == OpKind::POS) return v;
        if (v->type == VType::FLOAT) { double fr = -std::static_pointer_cast<FloatValue>(v)->v; if (p1Mode) fr = (float)fr; return std::make_shared<FloatValue>(fr); }
        return std::make_shared<IntValue>(-asInt(v));
    }

    void callFunction(const std::string& name, const std::vector<ExprPtr>& args, ValPtr& result) {
        auto it = functions.find(name);
        if (it == functions.end()) throw CError("Unknown function: " + name);
        auto fn = it->second;
        if (args.size() != fn->params.size()) throw CError("Wrong number of arguments to " + name);
        std::vector<ValPtr> vals;
        std::vector<Variable*> refTargets(args.size(), nullptr);
        std::vector<std::shared_ptr<ArrayValue>> refArrs(args.size());
        std::vector<int> refIdxs(args.size(), -1);
        vals.reserve(args.size());
        for (size_t i = 0; i < args.size(); ++i) {
            if (i < fn->params.size() && fn->params[i].isRef) {
                if (auto ve = std::dynamic_pointer_cast<VarExpr>(args[i])) {
                    Variable* tv = current ? current->find(ve->name) : nullptr;
                    if (tv) { refTargets[i] = tv; vals.push_back(tv->value.get()); continue; }
                    throw CError("Invalid reference argument");
                }
                if (auto ae = std::dynamic_pointer_cast<ArrayAccessExpr>(args[i])) {
                    Variable* var = current ? current->find(ae->name) : nullptr;
                    if (!var || !var->isArray) throw CError("Invalid reference argument");
                    ValPtr idxv = ae->index->eval(*this);
                    if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
                    long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
                    auto arr = std::dynamic_pointer_cast<ArrayValue>(var->value.get());
                    if (!arr || idx < 0 || idx >= (long long)arr->elems.size()) throw CError("Array index out of bounds");
                    refArrs[i] = arr;
                    refIdxs[i] = (int)idx;
                    vals.push_back(arr->elems[(size_t)idx]);
                    continue;
                }
                throw CError("Invalid reference argument");
            }
            if (i < fn->params.size() && fn->params[i].isArray) {
                if (auto ve = std::dynamic_pointer_cast<VarExpr>(args[i])) {
                    Variable* av = current ? current->find(ve->name) : nullptr;
                    if (av && av->isArray) { vals.push_back(av->value.get()); continue; }
                }
            }
            vals.push_back(args[i]->eval(*this));
        }
        auto old = current;
        auto callEnv = std::make_shared<Environment>(global);
        for (size_t i = 0; i < fn->params.size(); ++i) {
            if (fn->params[i].isRef) {
                if (refTargets[i]) {
                    callEnv->aliases[fn->params[i].name] = refTargets[i];
                } else if (refArrs[i]) {
                    Variable v;
                    v.type = refArrs[i]->elemType;
                    v.value.bind(&refArrs[i]->elems[(size_t)refIdxs[i]]);
                    callEnv->vars[fn->params[i].name] = v;
                } else {
                    throw CError("Invalid reference argument");
                }
                continue;
            }
            Variable v;
            v.type = fn->params[i].type;
            v.isArray = fn->params[i].isArray;
            v.arraySize = fn->params[i].arraySize;
            if (v.isArray) {
                if (vals[i] && std::dynamic_pointer_cast<ArrayValue>(vals[i]))
                    v.value = vals[i];
                else
                    throw CError("Type mismatch in array parameter");
            } else {
                v.value = coerceAssign(fn->params[i].type, vals[i]);
            }
            callEnv->vars[fn->params[i].name] = v;
        }
        current = callEnv;
        callDepth++;
        ValPtr ret = defaultValue(fn->returnType);
        try {
            fn->body->exec(*this);
        } catch (ReturnSignal& rs) {
            ret = rs.value;
            if (!ret) ret = defaultValue(fn->returnType);
            ret = coerceAssign(fn->returnType, ret);
        } catch (...) {
            current = old;
            callDepth--;
            throw;
        }
        current = old;
        callDepth--;
        result = ret;
    }
};

ValPtr VarExpr::eval(Interpreter& in) {
    if (in.p1Mode) {
        Variable* var = in.current ? in.current->find(name) : nullptr;
        if (!var) throw CError("Undefined identifier : '" + name + "'", line ? line : in.p1ExprLine);
        return var->value.get();
    }
    Variable* var = in.lookupVar(name);
    if (var->isArray && var->type == VType::CHAR) {
        auto arr = std::dynamic_pointer_cast<ArrayValue>(var->value.get());
        std::string str;
        if (arr) {
            for (auto& e : arr->elems) {
                char ch = e ? std::static_pointer_cast<CharValue>(e)->v : '\0';
                if (ch == '\0') break;
                str += ch;
            }
        }
        return std::make_shared<StringValue>(str);
    }
    return var->value.get();
}

ValPtr DynAssignExpr::eval(Interpreter& in) {
    ValPtr rv = rhs->eval(in);
    Variable* var = in.current ? in.current->find(name) : nullptr;
    if (var) {
        if (op == ":=") {
            var->type = rv->type;
            var->value = rv;
        } else {
            std::string bop = op.substr(0, op.size() - 1);
            OpKind k = bop == "+" ? OpKind::ADD : bop == "-" ? OpKind::SUB :
                       bop == "*" ? OpKind::MUL : bop == "/" ? OpKind::DIV : OpKind::MOD;
            rv = in.binary(k, var->value.get(), rv);
            var->type = rv->type;
            var->value = rv;
        }
    } else {
        Variable nv;
        nv.type = rv->type;
        nv.value = rv;
        in.global->vars[name] = nv;
    }
    return rv;
}

ValPtr ArrayAccessExpr::eval(Interpreter& in) {
    Variable* var = in.lookupVar(name);
    ValPtr idxv = index->eval(in);
    if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
    long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
    if (!var->isArray) {
        if (var->type == VType::STRING) {
            auto sv = std::dynamic_pointer_cast<StringValue>(var->value.get());
            if (idx < 0 || idx >= (long long)sv->v.size()) throw CError("String index out of bounds");
            return std::make_shared<CharValue>(sv->v[(size_t)idx]);
        }
        throw CError("Not an array: " + name);
    }
    auto arr = std::static_pointer_cast<ArrayValue>(var->value.get());
    if (idx < 0 || idx >= (long long)arr->elems.size()) throw CError("Array index out of bounds");
    return arr->elems[(size_t)idx];
}

ValPtr AssignExpr::eval(Interpreter& in) {
    if (auto varE = std::dynamic_pointer_cast<VarExpr>(target)) {
        Variable* var = in.lookupVar(varE->name);
        if (op == "=") {
            ValPtr rhsV = rhs->eval(in);
            ValPtr nv = in.coerceAssign(var->type, rhsV);
            var->value = nv;
            return nv;
        }
        ValPtr rhsV = rhs->eval(in);
        ValPtr lhsV = var->value.get();
        std::string bop = op.substr(0, op.size() - 1);
        OpKind k;
        if (bop == "+") k = OpKind::ADD;
        else if (bop == "-") k = OpKind::SUB;
        else if (bop == "*") k = OpKind::MUL;
        else if (bop == "/") k = OpKind::DIV;
        else k = OpKind::MOD;
        ValPtr res = in.binary(k, lhsV, rhsV);
        ValPtr nv = in.coerceAssign(var->type, res);
        var->value = nv;
        return nv;
    }
    if (auto arrE = std::dynamic_pointer_cast<ArrayAccessExpr>(target)) {
        Variable* var = in.lookupVar(arrE->name);
        if (!var->isArray) {
            if (var->type == VType::STRING) {
                ValPtr idxv = arrE->index->eval(in);
                if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
                long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
                auto sv = std::dynamic_pointer_cast<StringValue>(var->value.get());
                if (idx < 0 || idx >= (long long)sv->v.size()) throw CError("String index out of bounds");
                ValPtr rhsV = rhs->eval(in);
                ValPtr res = rhsV;
                if (op != "=") {
                    std::string bop = op.substr(0, op.size() - 1);
                    OpKind k = bop == "+" ? OpKind::ADD : bop == "-" ? OpKind::SUB : bop == "*" ? OpKind::MUL : bop == "/" ? OpKind::DIV : OpKind::MOD;
                    res = in.binary(k, std::make_shared<CharValue>(sv->v[(size_t)idx]), rhsV);
                }
                ValPtr nv = in.coerceAssign(VType::CHAR, res);
                sv->v[(size_t)idx] = std::static_pointer_cast<CharValue>(nv)->v;
                return nv;
            }
            throw CError("Not an array: " + arrE->name);
        }
        ValPtr idxv = arrE->index->eval(in);
        if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
        long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
        auto arr = std::static_pointer_cast<ArrayValue>(var->value.get());
        if (idx < 0 || idx >= (long long)arr->elems.size()) throw CError("Array index out of bounds");
        ValPtr cur = arr->elems[(size_t)idx];
        ValPtr rhsV = rhs->eval(in);
        ValPtr res = rhsV;
        if (op != "=") {
            std::string bop = op.substr(0, op.size() - 1);
            OpKind k;
            if (bop == "+") k = OpKind::ADD;
            else if (bop == "-") k = OpKind::SUB;
            else if (bop == "*") k = OpKind::MUL;
            else if (bop == "/") k = OpKind::DIV;
            else k = OpKind::MOD;
            res = in.binary(k, cur, rhsV);
        }
        ValPtr nv = in.coerceAssign(arr->elemType, res);
        arr->elems[(size_t)idx] = nv;
        return nv;
    }
    throw CError("Invalid assignment target");
}

ValPtr BinaryExpr::eval(Interpreter& in) {
    if (op == OpKind::AND) {
        ValPtr l = lhs->eval(in);
        if (!l || l->type != VType::BOOL) throw CError("Type mismatch in &&");
        if (!std::static_pointer_cast<BoolValue>(l)->v) return std::make_shared<BoolValue>(false);
        ValPtr r = rhs->eval(in);
        if (!r || r->type != VType::BOOL) throw CError("Type mismatch in &&");
        return std::make_shared<BoolValue>(std::static_pointer_cast<BoolValue>(r)->v);
    }
    if (op == OpKind::OR) {
        ValPtr l = lhs->eval(in);
        if (!l || l->type != VType::BOOL) throw CError("Type mismatch in ||");
        if (std::static_pointer_cast<BoolValue>(l)->v) return std::make_shared<BoolValue>(true);
        ValPtr r = rhs->eval(in);
        if (!r || r->type != VType::BOOL) throw CError("Type mismatch in ||");
        return std::make_shared<BoolValue>(std::static_pointer_cast<BoolValue>(r)->v);
    }
    ValPtr l = lhs->eval(in);
    ValPtr r = rhs->eval(in);
    return in.binary(op, l, r);
}

ValPtr UnaryExpr::eval(Interpreter& in) {
    ValPtr v = operand->eval(in);
    return in.unary(op, v);
}

ValPtr CommaExpr::eval(Interpreter& in) {
    lhs->eval(in);
    return rhs->eval(in);
}

ValPtr ConditionalExpr::eval(Interpreter& in) {
    ValPtr c = cond->eval(in);
    if (!c || c->type != VType::BOOL) throw CError("Condition must be boolean");
    if (std::static_pointer_cast<BoolValue>(c)->v) return thenE->eval(in);
    return elseE->eval(in);
}

ValPtr CallExpr::eval(Interpreter& in) {
    if (name == "ListAllVariables") {
        for (auto& a : args) a->eval(in);
        std::vector<std::string> names;
        for (auto& kv : in.global->vars) names.push_back(kv.first);
        std::sort(names.begin(), names.end());
        for (auto& n : names) std::cout << n << "\n";
        return std::make_shared<VoidValue>();
    }
    if (name == "ListVariable") {
        if (args.size() != 1) throw CError("Wrong number of arguments to ListVariable");
        ValPtr av = args[0]->eval(in);
        auto sv = std::dynamic_pointer_cast<StringValue>(av);
        if (!sv) throw CError("Type mismatch in ListVariable");
        auto it = in.global->vars.find(sv->v);
        if (it != in.global->vars.end()) {
            auto& var = it->second;
            std::cout << Interpreter::vtypeStr(var.type) << " " << sv->v;
            if (var.isArray) std::cout << "[ " << var.arraySize << " ]";
            std::cout << " ;\n";
        }
        return std::make_shared<VoidValue>();
    }
    ValPtr res;
    in.callFunction(name, args, res);
    return res;
}

void CinStmt::exec(Interpreter& in) {
    for (auto& t : targets) {
        Token tok;
        if (!in.readInputToken(tok)) throw CError("No input token for cin");
        bool neg = false;
        if (tok.kind == TokKind::OP && (tok.text == "-" || tok.text == "+")) {
            neg = (tok.text == "-");
            if (!in.readInputToken(tok)) throw CError("No input token for cin");
        }
        ValPtr val;
        if (tok.kind == TokKind::INT_LIT) val = std::make_shared<IntValue>(neg ? -tok.ival : tok.ival);
        else if (tok.kind == TokKind::FLOAT_LIT) val = std::make_shared<FloatValue>(neg ? -tok.fval : tok.fval);
        else if (tok.kind == TokKind::STRING_LIT) val = std::make_shared<StringValue>(tok.sval);
        else if (tok.kind == TokKind::CHAR_LIT) val = std::make_shared<CharValue>(tok.cval);
        else if (tok.kind == TokKind::IDENT && tok.text == "true") val = std::make_shared<BoolValue>(true);
        else if (tok.kind == TokKind::IDENT && tok.text == "false") val = std::make_shared<BoolValue>(false);
        else val = std::make_shared<StringValue>(tok.text);
        if (auto ve = std::dynamic_pointer_cast<VarExpr>(t)) {
            Variable* var = in.lookupVar(ve->name);
            if (var->isArray && var->type == VType::CHAR) {
                std::string str = (val->type == VType::STRING) ? std::static_pointer_cast<StringValue>(val)->v : val->display();
                auto arr = std::static_pointer_cast<ArrayValue>(var->value.get());
                for (size_t i = 0; i < arr->elems.size(); ++i) {
                    char ch = (i < str.size()) ? str[i] : '\0';
                    arr->elems[i] = std::make_shared<CharValue>(ch);
                }
            } else {
                var->value = in.coerceAssign(var->type, val);
            }
        } else if (auto ae = std::dynamic_pointer_cast<ArrayAccessExpr>(t)) {
            Variable* var = in.lookupVar(ae->name);
            if (!var->isArray) throw CError("Not an array: " + ae->name);
            ValPtr idxv = ae->index->eval(in);
            if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
            long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
            auto arr = std::static_pointer_cast<ArrayValue>(var->value.get());
            if (idx < 0 || idx >= (long long)arr->elems.size()) throw CError("Array index out of bounds");
            arr->elems[(size_t)idx] = in.coerceAssign(arr->elemType, val);
        } else throw CError("Invalid cin target");
    }
}

ValPtr IncDecExpr::eval(Interpreter& in) {
    auto makeNew = [&](const ValPtr& oldv) -> ValPtr {
        if (!oldv || (oldv->type != VType::INT && oldv->type != VType::FLOAT && oldv->type != VType::CHAR))
            throw CError("Type mismatch in increment/decrement");
        if (oldv->type == VType::CHAR) {
            long long x = (long long)(unsigned char)std::static_pointer_cast<CharValue>(oldv)->v + (inc ? 1 : -1);
            return std::make_shared<IntValue>(x);
        }
        if (oldv->type == VType::INT) {
            long long x = std::static_pointer_cast<IntValue>(oldv)->v + (inc ? 1 : -1);
            return std::make_shared<IntValue>(x);
        }
        double x = std::static_pointer_cast<FloatValue>(oldv)->v + (inc ? 1.0 : -1.0);
        return std::make_shared<FloatValue>(x);
    };
    if (auto varE = std::dynamic_pointer_cast<VarExpr>(target)) {
        Variable* var = in.lookupVar(varE->name);
        ValPtr oldv = var->value.get();
        ValPtr nv = in.coerceAssign(var->type, makeNew(oldv));
        var->value = nv;
        return prefix ? nv : oldv;
    }
    if (auto arrE = std::dynamic_pointer_cast<ArrayAccessExpr>(target)) {
        Variable* var = in.lookupVar(arrE->name);
        if (!var->isArray) {
            if (var->type == VType::STRING) {
                ValPtr idxv = arrE->index->eval(in);
                if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
                long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
                auto sv = std::dynamic_pointer_cast<StringValue>(var->value.get());
                if (idx < 0 || idx >= (long long)sv->v.size()) throw CError("String index out of bounds");
                ValPtr oldv = std::make_shared<CharValue>(sv->v[(size_t)idx]);
                ValPtr nv = makeNew(oldv);
                char nch = std::static_pointer_cast<CharValue>(in.coerceAssign(VType::CHAR, nv))->v;
                sv->v[(size_t)idx] = nch;
                return prefix ? std::make_shared<CharValue>(nch) : oldv;
            }
            throw CError("Not an array: " + arrE->name);
        }
        ValPtr idxv = arrE->index->eval(in);
        if (!idxv || idxv->type != VType::INT) throw CError("Array index must be integer");
        long long idx = std::static_pointer_cast<IntValue>(idxv)->v;
        auto arr = std::static_pointer_cast<ArrayValue>(var->value.get());
        if (idx < 0 || idx >= (long long)arr->elems.size()) throw CError("Array index out of bounds");
        ValPtr oldv = arr->elems[(size_t)idx];
        ValPtr nv = in.coerceAssign(arr->elemType, makeNew(oldv));
        arr->elems[(size_t)idx] = nv;
        return prefix ? nv : oldv;
    }
    throw CError("Invalid increment/decrement target");
}

void DeclStmt::exec(Interpreter& in) {
    for (auto& d : decls) {
        Variable var;
        var.type = baseType;
        var.isArray = d.isArray;
        var.arraySize = d.arraySize;
        if (d.isArray) {
            var.value = std::make_shared<ArrayValue>(baseType, d.arraySize);
        } else if (d.init) {
            ValPtr v = d.init->eval(in);
            var.value = in.coerceAssign(baseType, v);
        } else {
            var.value = Interpreter::defaultValue(baseType);
        }
        in.current->vars[d.name] = var;
    }
}

void ExprStmt::exec(Interpreter& in) { expr->eval(in); }
void CoutStmt::exec(Interpreter& in) {
    for (auto& p : parts) {
        ValPtr v = p->eval(in);
        if (v) std::cout << v->display();
    }
}

void BlockStmt::exec(Interpreter& in) {
    auto old = in.current;
    auto scoped = std::make_shared<Environment>(in.current);
    in.current = scoped;
    try {
        for (auto& s : stmts) s->exec(in);
    } catch (...) {
        in.current = old;
        throw;
    }
    in.current = old;
}

void IfStmt::exec(Interpreter& in) {
    ValPtr c = cond->eval(in);
    if (!c || c->type != VType::BOOL) throw CError("Condition must be boolean");
    if (std::static_pointer_cast<BoolValue>(c)->v) {
        if (thenS) thenS->exec(in);
    } else {
        if (elseS) elseS->exec(in);
    }
}

void WhileStmt::exec(Interpreter& in) {
    while (true) {
        ValPtr c = cond->eval(in);
        if (!c || c->type != VType::BOOL) throw CError("Condition must be boolean");
        if (!std::static_pointer_cast<BoolValue>(c)->v) break;
        try { body->exec(in); }
        catch (BreakSignal&) { break; }
        catch (ContinueSignal&) { continue; }
    }
}

void DoWhileStmt::exec(Interpreter& in) {
    while (true) {
        try { body->exec(in); }
        catch (BreakSignal&) { break; }
        catch (ContinueSignal&) { }
        ValPtr c = cond->eval(in);
        if (!c || c->type != VType::BOOL) throw CError("Condition must be boolean");
        if (!std::static_pointer_cast<BoolValue>(c)->v) break;
    }
}

void ForStmt::exec(Interpreter& in) {
    auto old = in.current;
    auto scoped = std::make_shared<Environment>(in.current);
    in.current = scoped;
    try {
        if (init) init->exec(in);
        while (true) {
            if (cond) {
                ValPtr c = cond->eval(in);
                if (!c || c->type != VType::BOOL) throw CError("Condition must be boolean");
                if (!std::static_pointer_cast<BoolValue>(c)->v) break;
            }
            try { body->exec(in); }
            catch (BreakSignal&) { break; }
            catch (ContinueSignal&) { }
            if (step) step->eval(in);
        }
    } catch (...) {
        in.current = old;
        throw;
    }
    in.current = old;
}

void ReturnStmt::exec(Interpreter& in) {
    ValPtr v = expr ? expr->eval(in) : std::make_shared<VoidValue>();
    throw ReturnSignal(v);
}
void BreakStmt::exec(Interpreter&) { throw BreakSignal(); }
void ContinueStmt::exec(Interpreter&) { throw ContinueSignal(); }
void EmptyStmt::exec(Interpreter&) {}

struct TopItem {
    enum Kind { END, DONE, DECL, FUNC, STMT, ERR } kind = END;
    std::shared_ptr<DeclStmt> decl;
    std::shared_ptr<FunctionDef> func;
    StmtPtr stmt;
};

class Parser {
public:
    struct P3Err : public std::exception {
        std::string full;
        int physLine;
        P3Err(std::string f, int l) : full(std::move(f)), physLine(l) {}
    };
    std::vector<Token> toks;
    size_t pos = 0;
    std::vector<std::unordered_map<std::string, bool>> scopes;
    std::set<std::string> functionNames;
    int lastLine = 0;
    explicit Parser(std::vector<Token> t) : toks(std::move(t)) { scopes.push_back({}); }

    const Token& pe() const { return toks[pos]; }
    const Token& pe(size_t off) const { return pos + off < toks.size() ? toks[pos + off] : toks.back(); }
    bool atEnd() const { return pe().kind == TokKind::END; }
    Token advance() { return toks[pos < toks.size() - 1 ? pos++ : pos]; }
    bool match(const std::string& s) {
        if (pe().text == s) { advance(); return true; }
        return false;
    }
    bool check(const std::string& s) const { return pe().text == s; }
    int relLine(int phys) const { int r = phys - lastLine; return r > 0 ? r : 1; }
    [[noreturn]] void errUnexpectedTok(const std::string& tok, int line) {
        throw P3Err("Line " + std::to_string(relLine(line)) + " : unexpected token '" + tok + "'", line);
    }
    [[noreturn]] void errUnexpectedHere() { errUnexpectedTok(pe().text, pe().line); }
    [[noreturn]] void errUndefined(const std::string& name, int line) {
        throw P3Err("Line " + std::to_string(relLine(line)) + " : undefined identifier '" + name + "'", line);
    }
    bool varDefined(const std::string& n) const {
        for (int i = (int)scopes.size() - 1; i >= 0; --i)
            if (scopes[i].count(n)) return true;
        return false;
    }
    void defineVar(const std::string& n) { scopes.back()[n] = true; }
    void expect(const std::string& s) {
        if (!check(s)) errUnexpectedHere();
        advance();
    }
    bool isTypeKeyword(const Token& t) const {
        if (t.kind != TokKind::IDENT) return false;
        return t.text == "int" || t.text == "float" || t.text == "bool" ||
               t.text == "string" || t.text == "char" || t.text == "void";
    }
    bool isReservedWord(const std::string& s) const {
        return s == "int" || s == "float" || s == "bool" || s == "string" ||
               s == "char" || s == "void" || s == "if" || s == "else" ||
               s == "while" || s == "for" || s == "do" || s == "return" ||
               s == "break" || s == "continue" || s == "cin" || s == "cout" ||
               s == "Done";
    }
    VType typeFromToken(const Token& t) {
        if (t.text == "int") return VType::INT;
        if (t.text == "float") return VType::FLOAT;
        if (t.text == "bool") return VType::BOOL;
        if (t.text == "string") return VType::STRING;
        if (t.text == "char") return VType::CHAR;
        return VType::VOID;
    }

    TopItem parseTop() {
        TopItem item;
        if (atEnd()) { item.kind = TopItem::END; return item; }
        if (pe().kind == TokKind::IDENT && pe().text == "Done" &&
            pe(1).text == "(" && pe(2).text == ")" && pe(3).text == ";") {
            advance(); advance(); advance(); advance();
            item.kind = TopItem::DONE;
            return item;
        }
        if (pe().kind == TokKind::IDENT && isTypeKeyword(pe())) {
            VType base = typeFromToken(pe());
            advance();
            Token nameTok = pe();
            if (nameTok.kind != TokKind::IDENT) errUnexpectedHere();
            advance();
            auto savedScopes = scopes;
            auto savedFuncs = functionNames;
            try {
                if (match("(")) {
                    auto fn = std::make_shared<FunctionDef>();
                    fn->name = nameTok.text;
                    fn->returnType = base;
                    functionNames.insert(nameTok.text);
                    scopes.push_back({});
                    if (!check(")")) {
                        while (true) {
                            if (pe().kind != TokKind::IDENT || !isTypeKeyword(pe())) errUnexpectedHere();
                            VType pt = typeFromToken(pe());
                            advance();
                            bool isRef = false;
                            if (match("&")) isRef = true;
                            if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                            std::string pn = pe().text;
                            advance();
                            FunctionParam fp{pt, pn, false, isRef, 0};
                            if (match("[")) {
                                fp.isArray = true;
                                if (pe().kind == TokKind::INT_LIT) { fp.arraySize = (int)pe().ival; advance(); }
                                expect("]");
                            }
                            defineVar(pn);
                            fn->params.push_back(fp);
                            if (!match(",")) break;
                        }
                    }
                    expect(")");
                    if (!check("{")) errUnexpectedHere();
                    fn->body = std::dynamic_pointer_cast<BlockStmt>(parseBlockStmt());
                    scopes.pop_back();
                    item.kind = TopItem::FUNC;
                    item.func = fn;
                    return item;
                }
                auto decl = std::make_shared<DeclStmt>(base);
                parseDeclaratorAfterName(decl, nameTok.text);
                defineVar(nameTok.text);
                while (match(",")) {
                    if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                    std::string nm = pe().text;
                    advance();
                    parseDeclaratorAfterName(decl, nm);
                    defineVar(nm);
                }
                expect(";");
                item.kind = TopItem::DECL;
                item.decl = decl;
                return item;
            } catch (...) {
                scopes = std::move(savedScopes);
                functionNames = std::move(savedFuncs);
                throw;
            }
        }
        item.kind = TopItem::STMT;
        item.stmt = parseStmt();
        return item;
    }

    void parseDeclaratorAfterName(std::shared_ptr<DeclStmt>& decl, const std::string& name) {
        Declarator d;
        d.name = name;
        if (match("[")) {
            d.isArray = true;
            if (pe().kind != TokKind::INT_LIT) errUnexpectedHere();
            d.arraySize = (int)pe().ival;
            advance();
            expect("]");
        }
        if (match("=")) d.init = parseAssign(false);
        decl->decls.push_back(d);
    }

    StmtPtr parseBlockStmt() {
        expect("{");
        scopes.push_back({});
        auto blk = std::make_shared<BlockStmt>();
        while (!check("}") && !atEnd()) {
            if (isTypeKeyword(pe())) {
                VType base = typeFromToken(pe());
                advance();
                auto decl = std::make_shared<DeclStmt>(base);
                if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                std::string nm = pe().text;
                advance();
                parseDeclaratorAfterName(decl, nm);
                defineVar(nm);
                while (match(",")) {
                    if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                    std::string nm2 = pe().text;
                    advance();
                    parseDeclaratorAfterName(decl, nm2);
                    defineVar(nm2);
                }
                expect(";");
                blk->stmts.push_back(decl);
            } else {
                blk->stmts.push_back(parseStmt());
            }
        }
        expect("}");
        scopes.pop_back();
        return blk;
    }

    StmtPtr parseDeclStmt() {
        VType base = typeFromToken(pe());
        advance();
        auto saved = scopes.back();
        try {
            auto decl = std::make_shared<DeclStmt>(base);
            if (pe().kind != TokKind::IDENT) errUnexpectedHere();
            std::string nm = pe().text;
            advance();
            parseDeclaratorAfterName(decl, nm);
            defineVar(nm);
            while (match(",")) {
                if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                std::string nm2 = pe().text;
                advance();
                parseDeclaratorAfterName(decl, nm2);
                defineVar(nm2);
            }
            expect(";");
            return decl;
        } catch (...) {
            scopes.back() = std::move(saved);
            throw;
        }
    }

    StmtPtr parseStmt() {
        if (match(";")) return std::make_shared<EmptyStmt>();
        if (check("{")) return parseBlockStmt();
        if (pe().kind == TokKind::IDENT && isTypeKeyword(pe())) return parseDeclStmt();
        if (match("if")) {
            auto s = std::make_shared<IfStmt>();
            expect("(");
            s->cond = parseExpr(false);
            expect(")");
            s->thenS = parseStmt();
            if (match("else")) s->elseS = parseStmt();
            return s;
        }
        if (match("while")) {
            auto s = std::make_shared<WhileStmt>();
            expect("(");
            s->cond = parseExpr(false);
            expect(")");
            s->body = parseStmt();
            return s;
        }
        if (match("do")) {
            auto s = std::make_shared<DoWhileStmt>();
            s->body = parseStmt();
            expect("while");
            expect("(");
            s->cond = parseExpr(false);
            expect(")");
            expect(";");
            return s;
        }
        if (match("for")) {
            auto s = std::make_shared<ForStmt>();
            expect("(");
            scopes.push_back({});
            if (!check(";")) {
                if (pe().kind == TokKind::IDENT && isTypeKeyword(pe())) s->init = parseDeclStmt();
                else {
                    ExprPtr e = parseExpr(false);
                    expect(";");
                    s->init = std::make_shared<ExprStmt>(e);
                }
            } else {
                advance();
            }
            if (!check(";")) s->cond = parseExpr(false);
            expect(";");
            if (!check(")")) s->step = parseExpr(false);
            expect(")");
            s->body = parseStmt();
            scopes.pop_back();
            return s;
        }
        if (match("return")) {
            if (match(";")) return std::make_shared<ReturnStmt>(nullptr);
            ExprPtr e = parseExpr(false);
            expect(";");
            return std::make_shared<ReturnStmt>(e);
        }
        if (match("break")) { expect(";"); return std::make_shared<BreakStmt>(); }
        if (match("continue")) { expect(";"); return std::make_shared<ContinueStmt>(); }
        if (pe().kind == TokKind::IDENT && pe().text == "cin" && pe(1).text == ">>") {
            advance();
            auto cs = std::make_shared<CinStmt>();
            while (match(">>")) {
                if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                Token idTok = pe();
                std::string nm = idTok.text;
                advance();
                if (!varDefined(nm)) errUndefined(nm, idTok.line);
                ExprPtr target = std::make_shared<VarExpr>(nm, idTok.line);
                while (match("[")) {
                    ExprPtr idx = parseExpr(false);
                    expect("]");
                    target = std::make_shared<ArrayAccessExpr>(nm, idx);
                }
                cs->targets.push_back(target);
            }
            expect(";");
            return cs;
        }
        if (pe().kind == TokKind::IDENT && pe().text == "cout" && pe(1).text == "<<") {
            advance();
            auto cs = std::make_shared<CoutStmt>();
            while (match("<<")) {
                if (pe().kind == TokKind::IDENT && pe().text == "endl") {
                    advance();
                    cs->parts.push_back(std::make_shared<StringExpr>("\n"));
                } else {
                    cs->parts.push_back(parseExpr(true));
                }
            }
            expect(";");
            return cs;
        }
        ExprPtr e = parseExpr(false);
        expect(";");
        return std::make_shared<ExprStmt>(e);
    }

    ExprPtr parseExpr(bool stopAtCoutShift) { return parseComma(stopAtCoutShift); }

    ExprPtr parseComma(bool stop) {
        ExprPtr lhs = parseAssign(stop);
        while (match(",")) {
            ExprPtr rhs = parseAssign(stop);
            lhs = std::make_shared<CommaExpr>(lhs, rhs);
        }
        return lhs;
    }

    ExprPtr parseAssign(bool stop) {
        ExprPtr lhs = parseCond(stop);
        if (check("=") || check("+=") || check("-=") || check("*=") || check("/=") || check("%=")) {
            Token opTok = pe();
            advance();
            ExprPtr rhs = parseAssign(stop);
            if (!std::dynamic_pointer_cast<VarExpr>(lhs) && !std::dynamic_pointer_cast<ArrayAccessExpr>(lhs))
                errUnexpectedTok(opTok.text, opTok.line);
            return std::make_shared<AssignExpr>(lhs, opTok.text, rhs);
        }
        return lhs;
    }
    ExprPtr parseCond(bool stop) {
        ExprPtr c = parseOr(stop);
        if (match("?")) {
            ExprPtr t = parseExpr(false);
            expect(":");
            ExprPtr e = parseAssign(false);
            return std::make_shared<ConditionalExpr>(c, t, e);
        }
        return c;
    }
    ExprPtr parseOr(bool stop) {
        ExprPtr lhs = parseAnd(stop);
        while (check("||")) {
            advance();
            ExprPtr rhs = parseAnd(stop);
            lhs = std::make_shared<BinaryExpr>(OpKind::OR, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseXor(bool stop) {
        ExprPtr lhs = parseBitAnd(stop);
        while (check("^")) {
            advance();
            ExprPtr rhs = parseBitAnd(stop);
            lhs = std::make_shared<BinaryExpr>(OpKind::BXOR, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseBitOr(bool stop) {
        ExprPtr lhs = parseXor(stop);
        while (check("|")) {
            advance();
            ExprPtr rhs = parseXor(stop);
            lhs = std::make_shared<BinaryExpr>(OpKind::BOR, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseBitAnd(bool stop) {
        ExprPtr lhs = parseEq(stop);
        while (check("&")) {
            advance();
            ExprPtr rhs = parseEq(stop);
            lhs = std::make_shared<BinaryExpr>(OpKind::BAND, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseAnd(bool stop) {
        ExprPtr lhs = parseBitOr(stop);
        while (check("&&")) {
            advance();
            ExprPtr rhs = parseBitOr(stop);
            lhs = std::make_shared<BinaryExpr>(OpKind::AND, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseEq(bool stop) {
        ExprPtr lhs = parseRel(stop);
        while (check("==") || check("!=")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseRel(stop);
            lhs = std::make_shared<BinaryExpr>(op == "==" ? OpKind::EQ : OpKind::NE, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseRel(bool stop) {
        ExprPtr lhs = parseShift(stop);
        while (check("<") || check("<=") || check(">") || check(">=")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseShift(stop);
            OpKind k = op == "<" ? OpKind::LT : op == "<=" ? OpKind::LE : op == ">" ? OpKind::GT : OpKind::GE;
            lhs = std::make_shared<BinaryExpr>(k, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseShift(bool stop) {
        ExprPtr lhs = parseAdd(stop);
        while (true) {
            if (stop && check("<<")) break;
            if (check("<<") || check(">>")) {
                std::string op = pe().text;
                advance();
                ExprPtr rhs = parseAdd(stop);
                lhs = std::make_shared<BinaryExpr>(op == "<<" ? OpKind::SHL : OpKind::SHR, lhs, rhs);
            } else break;
        }
        return lhs;
    }
    ExprPtr parseAdd(bool stop) {
        ExprPtr lhs = parseMul(stop);
        while (check("+") || check("-")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseMul(stop);
            lhs = std::make_shared<BinaryExpr>(op == "+" ? OpKind::ADD : OpKind::SUB, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseMul(bool stop) {
        ExprPtr lhs = parseUnary(stop);
        while (check("*") || check("/") || check("%")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseUnary(stop);
            OpKind k = op == "*" ? OpKind::MUL : op == "/" ? OpKind::DIV : OpKind::MOD;
            lhs = std::make_shared<BinaryExpr>(k, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseUnary(bool stop) {
        if (check("++") || check("--")) {
            bool inc = check("++");
            Token opTok = pe();
            advance();
            ExprPtr e = parseUnary(stop);
            if (!std::dynamic_pointer_cast<VarExpr>(e) && !std::dynamic_pointer_cast<ArrayAccessExpr>(e))
                errUnexpectedTok(opTok.text, opTok.line);
            return std::make_shared<IncDecExpr>(e, inc, true);
        }
        if (check("-") || check("!") || check("+") || check("~")) {
            std::string op = pe().text;
            advance();
            ExprPtr e = parseUnary(stop);
            OpKind k = op == "-" ? OpKind::NEG : op == "!" ? OpKind::NOT : op == "~" ? OpKind::BNOT : OpKind::POS;
            return std::make_shared<UnaryExpr>(k, e);
        }
        return parsePrimary(stop);
    }
    ExprPtr parsePrimary(bool) {
        if (pe().kind == TokKind::INT_LIT) { long long v = pe().ival; advance(); return std::make_shared<IntExpr>(v); }
        if (pe().kind == TokKind::FLOAT_LIT) { double v = pe().fval; advance(); return std::make_shared<FloatExpr>(v); }
        if (pe().kind == TokKind::STRING_LIT) { std::string s = pe().sval; advance(); return std::make_shared<StringExpr>(s); }
        if (pe().kind == TokKind::CHAR_LIT) { char c = pe().cval; advance(); return std::make_shared<CharExpr>(c); }
        if (pe().kind == TokKind::IDENT) {
            Token idTok = pe();
            std::string id = idTok.text;
            int idLine = idTok.line;
            advance();
            if (id == "true") return std::make_shared<BoolExpr>(true);
            if (id == "false") return std::make_shared<BoolExpr>(false);
            if (isReservedWord(id)) errUnexpectedTok(id, idLine);
            ExprPtr base;
            if (match("(")) {
                std::vector<ExprPtr> args;
                if (!check(")")) {
                    while (true) {
                        args.push_back(parseAssign(false));
                        if (!match(",")) break;
                    }
                }
                expect(")");
                bool builtin = (id == "ListAllVariables" || id == "ListVariable");
                if (!builtin && !functionNames.count(id)) errUndefined(id, idLine);
                base = std::make_shared<CallExpr>(id, args);
            } else {
                if (!varDefined(id)) errUndefined(id, idLine);
                base = std::make_shared<VarExpr>(id, idLine);
            }
            while (true) {
                if (match("[")) {
                    ExprPtr idx = parseExpr(false);
                    expect("]");
                    base = std::make_shared<ArrayAccessExpr>(id, idx);
                } else break;
            }
            while (check("++") || check("--")) {
                bool inc = check("++");
                advance();
                if (!std::dynamic_pointer_cast<VarExpr>(base) && !std::dynamic_pointer_cast<ArrayAccessExpr>(base))
                    errUnexpectedHere();
                base = std::make_shared<IncDecExpr>(base, inc, false);
            }
            return base;
        }
        if (match("(")) {
            ExprPtr e = parseExpr(false);
            expect(")");
            while (check("++") || check("--")) {
                bool inc = check("++");
                Token opTok = pe();
                advance();
                if (!std::dynamic_pointer_cast<VarExpr>(e) && !std::dynamic_pointer_cast<ArrayAccessExpr>(e))
                    errUnexpectedTok(opTok.text, opTok.line);
                e = std::make_shared<IncDecExpr>(e, inc, false);
            }
            return e;
        }
        errUnexpectedHere();
    }
};

class P1Parser {
public:
    std::vector<Token> toks;
    size_t pos = 0;
    explicit P1Parser(std::vector<Token> t) : toks(std::move(t)) {}
    const Token& pe() const { return toks[pos]; }
    const Token& pe(size_t off) const { return pos + off < toks.size() ? toks[pos + off] : toks.back(); }
    bool atEnd() const { return pe().kind == TokKind::END; }
    Token advance() { return toks[pos < toks.size() - 1 ? pos++ : pos]; }
    bool check(const std::string& s) const { return pe().text == s; }

    ExprPtr parseExpr() {
        if (pe().kind == TokKind::IDENT && pe(1).text == ":=") {
            Token nm = advance();
            advance();
            ExprPtr rhs = parseOr();
            return std::make_shared<DynAssignExpr>(nm.text, ":=", rhs, nm.line);
        }
        return parseOr();
    }
    ExprPtr parseOr() {
        ExprPtr lhs = parseAnd();
        while (check("||")) {
            advance();
            ExprPtr rhs = parseAnd();
            lhs = std::make_shared<BinaryExpr>(OpKind::OR, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseAnd() {
        ExprPtr lhs = parseEq();
        while (check("&&")) {
            advance();
            ExprPtr rhs = parseEq();
            lhs = std::make_shared<BinaryExpr>(OpKind::AND, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseEq() {
        ExprPtr lhs = parseRel();
        while (check("=") || check("==") || check("!=")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseRel();
            lhs = std::make_shared<BinaryExpr>((op == "!=") ? OpKind::NE : OpKind::EQ, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseRel() {
        ExprPtr lhs = parseShift();
        while (check("<") || check("<=") || check(">") || check(">=")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseShift();
            OpKind k = op == "<" ? OpKind::LT : op == "<=" ? OpKind::LE : op == ">" ? OpKind::GT : OpKind::GE;
            lhs = std::make_shared<BinaryExpr>(k, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseShift() {
        ExprPtr lhs = parseAdd();
        while (check("<<") || check(">>")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseAdd();
            lhs = std::make_shared<BinaryExpr>(op == "<<" ? OpKind::SHL : OpKind::SHR, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseAdd() {
        ExprPtr lhs = parseMul();
        while (check("+") || check("-")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseMul();
            lhs = std::make_shared<BinaryExpr>(op == "+" ? OpKind::ADD : OpKind::SUB, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseMul() {
        ExprPtr lhs = parseUnary();
        while (check("*") || check("/") || check("%")) {
            std::string op = pe().text;
            advance();
            ExprPtr rhs = parseUnary();
            OpKind k = op == "*" ? OpKind::MUL : op == "/" ? OpKind::DIV : OpKind::MOD;
            lhs = std::make_shared<BinaryExpr>(k, lhs, rhs);
        }
        return lhs;
    }
    ExprPtr parseUnary() {
        if (check("-") || check("!") || check("+")) {
            std::string op = pe().text;
            advance();
            ExprPtr e = parseUnary();
            OpKind k = op == "-" ? OpKind::NEG : op == "!" ? OpKind::NOT : OpKind::POS;
            return std::make_shared<UnaryExpr>(k, e);
        }
        return parsePrimary();
    }
    ExprPtr parsePrimary() {
        const Token& t = pe();
        if (t.kind == TokKind::INT_LIT) { long long v = t.ival; advance(); return std::make_shared<IntExpr>(v); }
        if (t.kind == TokKind::FLOAT_LIT) { double v = (double)(float)t.fval; advance(); return std::make_shared<FloatExpr>(v); }
        if (t.kind == TokKind::STRING_LIT) { std::string s = t.sval; advance(); return std::make_shared<StringExpr>(s); }
        if (t.kind == TokKind::CHAR_LIT) { char c = t.cval; advance(); return std::make_shared<CharExpr>(c); }
        if (t.kind == TokKind::IDENT) {
            std::string id = t.text;
            int ln = t.line;
            advance();
            if (id == "true") return std::make_shared<BoolExpr>(true);
            if (id == "false") return std::make_shared<BoolExpr>(false);
            return std::make_shared<VarExpr>(id, ln);
        }
        if (t.kind == TokKind::OP && t.text == "(") {
            advance();
            ExprPtr e = parseOr();
            if (!(pe().kind == TokKind::OP && pe().text == ")"))
                throw CError("Unexpected token : '" + pe().text + "'", pe().line);
            advance();
            return e;
        }
        if (t.kind == TokKind::ERROR)
            throw CError("Unrecognized token with first char : '" + t.text + "'", t.line);
        throw CError("Unexpected token : '" + t.text + "'", t.line);
    }
};

class P2Processor {
public:
    struct P2Err : public std::exception {
        std::string full;
        int physLine;
        P2Err(std::string f, int l) : full(std::move(f)), physLine(l) {}
    };
    struct VarInfo {
        std::string typeStr;
        bool isArray = false;
        int arraySize = 0;
    };
    struct ExprInfo {
        bool isStrLit = false;
        std::string strVal;
        bool lvalue = false;
    };
    struct P2Param {
        std::string typeStr;
        std::string name;
    };
    struct P2FuncInfo {
        std::string returnType;
        std::string name;
        std::vector<P2Param> params;
        std::vector<P2Param> locals;
    };
    std::unordered_map<std::string, P2FuncInfo> funcInfos;
    std::vector<std::string> funcOrder;
    std::string curFuncName;
    std::vector<Token> toks;
    size_t pos = 0;
    std::vector<std::unordered_map<std::string, VarInfo>> scopes;
    std::unordered_map<std::string, bool> functionNames;
    bool inFunc = false;
    bool afterFunc = false;
    struct ErrRec { char k; int rl; std::string t; };
    std::vector<ErrRec> trace;
    int lastLine = 0;
    void probe() {
    }

    explicit P2Processor(std::vector<Token> t) : toks(std::move(t)) {
        scopes.push_back({});
    }
    const Token& pe() const { return toks[pos]; }
    const Token& pe(size_t off) const { return pos + off < toks.size() ? toks[pos + off] : toks.back(); }
    bool atEnd() const { return pe().kind == TokKind::END; }
    Token advance() { return toks[pos < toks.size() - 1 ? pos++ : pos]; }
    bool check(const std::string& s) const { return pe().text == s; }
    bool match(const std::string& s) { if (check(s)) { advance(); return true; } return false; }
    int rel(int phys) const { return phys - lastLine > 0 ? phys - lastLine : 1; }
    [[noreturn]] void errUndef(const std::string& name, int line) {
        if (afterFunc) trace.push_back({'U', rel(line), name});
        throw P2Err("Line " + std::to_string(rel(line)) + " : undefined identifier : '" + name + "'", line);
    }
    [[noreturn]] void errUndefFunc(const std::string& name, int line) {
        if (afterFunc) trace.push_back({'U', rel(line), name});
        std::string msg;
#if P2_U == 1
        msg = "Line " + std::to_string(rel(line)) + " : undefined function : '" + name + "'";
#elif P2_U == 2
        msg = "Line " + std::to_string(rel(line)) + " : undefined function name : '" + name + "'";
#elif P2_U == 3
        msg = "Line " + std::to_string(rel(line)) + " : function not defined : '" + name + "'";
#elif P2_U == 4
        msg = "Line " + std::to_string(rel(line)) + " : undefined function '" + name + "'";
#elif P2_U == 5
        msg = "Line " + std::to_string(rel(line)) + " : unknown function : '" + name + "'";
#elif P2_U == 6
        msg = "Line " + std::to_string(rel(line)) + " : undefined function : " + name;
#elif P2_U == 7
        msg = "Line " + std::to_string(rel(line)) + " : undefined identifier : " + name;
#elif P2_U == 8
        msg = "Line " + std::to_string(rel(line)) + " : function '" + name + "' is not defined";
#elif P2_U == 9
        msg = "Line " + std::to_string(rel(line)) + " : undefined function name '" + name + "'";
#elif P2_U == 10
        msg = "Line " + std::to_string(rel(line)) + " : '" + name + "' is not defined";
#else
        msg = "Line " + std::to_string(rel(line)) + " : undefined identifier : '" + name + "'";
#endif
        throw P2Err(msg, line);
    }
    [[noreturn]] void errUnexpected(const std::string& tok, int line) {
        if (afterFunc) trace.push_back({'S', rel(line), tok});
        throw P2Err("Line " + std::to_string(rel(line)) + " : unexpected token : '" + tok + "'", line);
    }
    [[noreturn]] void errUnexpectedHere() { errUnexpected(pe().text, pe().line); }
    bool isTypeWord(const std::string& s) const {
        return s == "int" || s == "float" || s == "bool" || s == "string" || s == "char" || s == "void";
    }
    bool isReservedWord(const std::string& s) const {
        return isTypeWord(s) || s == "if" || s == "else" || s == "while" || s == "for" || s == "do" ||
               s == "return" || s == "break" || s == "continue" || s == "cin" || s == "cout" ||
               s == "true" || s == "false" || s == "Done";
    }
    VarInfo* lookup(const std::string& n) {
        for (int i = (int)scopes.size() - 1; i >= 0; --i) {
            auto it = scopes[i].find(n);
            if (it != scopes[i].end()) return &it->second;
        }
        return nullptr;
    }
    void printVarDecl(const VarInfo& v, const std::string& name) {
        std::cout << v.typeStr << " " << name;
        if (v.isArray) std::cout << "[ " << v.arraySize << " ]";
        std::cout << " ;\n";
    }
    void run() {
        std::cout << "Our-C running ...\n";
        while (!atEnd()) {
            std::cout << "> ";
            try {
                if (pe().kind == TokKind::IDENT && pe().text == "Done" &&
                    pe(1).text == "(" && pe(2).text == ")" && pe(3).text == ";") {
                    advance(); advance(); advance(); advance();
                    probe();
                    std::cout << "Our-C exited ...\n";
                    return;
                }
                if (pe().kind == TokKind::IDENT && isTypeWord(pe().text) &&
                    pe(1).kind == TokKind::IDENT && pe(2).text == "(") {
                    parseFuncDef();
                } else if (pe().kind == TokKind::IDENT && isTypeWord(pe().text)) {
                    parseTopDecl();
                } else {
                    parseStmt();
                    std::cout << "Statement executed ...\n";
                }
                if (pos > 0) lastLine = toks[pos - 1].line;
            } catch (P2Err& e) {
                std::cout << e.full << "\n";
                while (!atEnd() && pe().line <= e.physLine) advance();
                lastLine = e.physLine;
                scopes.resize(1);
            }
        }
        probe();
        std::cout << "Our-C exited ...\n";
    }
    struct DeclItem {
        std::string name;
        VarInfo info;
        bool existed = false;
    };
    std::vector<DeclItem> parseDecl(bool topLevel) {
        auto savedScopes = scopes;
        try {
            std::string typeStr = pe().text;
            advance();
            std::vector<DeclItem> out;
            while (true) {
                if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                Token nm = advance();
                VarInfo vi;
                vi.typeStr = typeStr;
                if (match("[")) {
                    vi.isArray = true;
                    if (pe().kind != TokKind::INT_LIT) errUnexpectedHere();
                    vi.arraySize = (int)pe().ival;
                    advance();
                    if (!match("]")) errUnexpectedHere();
                }
                if (match("=")) parseAssign(false);
                bool existed = topLevel && scopes[0].count(nm.text) != 0;
                if (topLevel) {
                    scopes[0][nm.text] = vi;
                } else {
                    scopes.back()[nm.text] = vi;
                }
                out.push_back({nm.text, vi, existed});
                if (!topLevel && inFunc && !curFuncName.empty()) {
                    funcInfos[curFuncName].locals.push_back({typeStr, nm.text});
#if P2_X == 2 || P2_X == 3
                    std::cout << "Definition of " << nm.text << " entered ...\n";
#endif
                }
                if (!match(",")) break;
            }
            if (!match(";")) errUnexpectedHere();
            return out;
        } catch (...) {
            scopes = std::move(savedScopes);
            throw;
        }
    }
    void parseTopDecl() {
        auto saved = scopes;
        try {
            auto items = parseDecl(true);
            for (auto& it : items) {
                if (it.existed) std::cout << "New definition of " << it.name << " entered ...\n";
                else std::cout << "Definition of " << it.name << " entered ...\n";
            }
        } catch (...) {
            scopes = std::move(saved);
            throw;
        }
    }
    void parseFuncDef() {
        std::string typeStr = pe().text;
        advance();
        Token nm = advance();
        auto savedScopes = scopes;
        auto savedFuncs = functionNames;
        try {
            bool existed = functionNames.count(nm.text) != 0;
            functionNames[nm.text] = true;
            P2FuncInfo fi; fi.returnType = typeStr; fi.name = nm.text;
            if (!match("(")) errUnexpectedHere();
            scopes.push_back({});
            if (!check(")")) {
                while (true) {
                    if (pe().kind != TokKind::IDENT || !isTypeWord(pe().text)) errUnexpectedHere();
                    std::string pt = pe().text;
                    advance();
                    if (match("&")) { }
                    if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                    Token pn = advance();
                    VarInfo vi; vi.typeStr = pt;
                    if (match("[")) { vi.isArray = true; if (pe().kind == TokKind::INT_LIT) { vi.arraySize = (int)pe().ival; advance(); } if (!match("]")) errUnexpectedHere(); }
                    scopes.back()[pn.text] = vi;
                    fi.params.push_back({pt, pn.text});
                    if (!match(",")) break;
                }
            }
            if (!match(")")) errUnexpectedHere();
            if (funcInfos.find(nm.text) == funcInfos.end()) funcOrder.push_back(nm.text);
            funcInfos[nm.text] = fi;
#if P2_D == 0
            if (existed) std::cout << "New definition of " << nm.text << "() entered ...\n";
            else std::cout << "Definition of " << nm.text << "() entered ...\n";
#elif P2_D == 1
            if (existed) std::cout << "New definition of " << nm.text << " entered ...\n";
            else std::cout << "Definition of " << nm.text << " entered ...\n";
#elif P2_D == 2
#elif P2_D == 3
            {
                std::string sig = nm.text + "(";
                for (size_t i = 0; i < fi.params.size(); ++i) {
                    if (i) sig += ", ";
                    sig += fi.params[i].typeStr + " " + fi.params[i].name;
                }
                sig += ")";
                if (existed) std::cout << "New definition of " << sig << " entered ...\n";
                else std::cout << "Definition of " << sig << " entered ...\n";
            }
#elif P2_D == 4
            {
                std::string sig = fi.returnType + " " + nm.text + "(";
                for (size_t i = 0; i < fi.params.size(); ++i) {
                    if (i) sig += ", ";
                    sig += fi.params[i].typeStr + " " + fi.params[i].name;
                }
                sig += ")";
                if (existed) std::cout << "New definition of " << sig << " entered ...\n";
                else std::cout << "Definition of " << sig << " entered ...\n";
            }
#elif P2_D == 5
            if (existed) std::cout << "New definition of " << nm.text << "() entered ...\n";
            else std::cout << "Definition of " << nm.text << "() entered ...\n";
            std::cout << "Statement executed ...\n";
#endif
#if P2_X == 1 || P2_X == 3
            for (auto& pp : fi.params) std::cout << "Definition of " << pp.name << " entered ...\n";
#endif
            curFuncName = nm.text;
            inFunc = true;
            parseBlockStmt();
            curFuncName.clear();
            inFunc = false;
            scopes.pop_back();
            afterFunc = true;
        } catch (...) {
            scopes = std::move(savedScopes);
            functionNames = std::move(savedFuncs);
            inFunc = false;
            curFuncName.clear();
            throw;
        }
    }
    std::string p2FmtSig(const P2FuncInfo& f, int fstyle) const {
        std::string r = f.returnType + " " + f.name;
        switch (fstyle) {
            case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: {
                bool before = (fstyle == 3 || fstyle == 5);
                bool inside = (fstyle == 3 || fstyle == 4);
                bool names = (fstyle == 0 || fstyle == 1 || fstyle == 2 || fstyle == 3 || fstyle == 4 || fstyle == 5);
                r += before ? " " : "";
                r += inside ? "( " : "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr;
                    if (names) r += " " + f.params[i].name;
                }
                r += inside ? " )" : ")";
                if (fstyle == 0 || fstyle == 3 || fstyle == 4 || fstyle == 5 || fstyle == 6) r += " ;";
                else if (fstyle == 1 || fstyle == 7) r += ";";
                break;
            }
            case 9: r += "() ;"; break;
            case 10: r += "();"; break;
            case 11: r += "()"; break;
            case 12: r += " ;"; break;
            case 13:
                r = f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ") ;";
                break;
            case 14:
                r = f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ")";
                break;
            case 15: r = f.name + "() ;"; break;
            case 16: r = f.name; break;
            case 17: r = "int " + f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ") ;"; break;
            case 18: {
                std::vector<std::pair<std::string, std::string>> vs;
                for (auto& p : f.params) vs.push_back({p.name, p.typeStr});
                for (auto& l : f.locals) vs.push_back({l.name, l.typeStr});
                std::sort(vs.begin(), vs.end());
                for (size_t i = 0; i < vs.size(); ++i) {
                    if (i) r += "\n";
                    r += vs[i].second + " " + vs[i].first + " ;";
                }
                break;
            }
            case 19: r = "Definition of " + f.name + "() entered ..."; break;
            case 20: {
                r = "Definition of " + f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ") entered ..."; break;
            }
            case 21: {
                r = f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr;
                }
                r += ") ;"; break;
            }
            case 22: r = f.name + "();"; break;
            case 23: r = f.returnType + " " + f.name + " " + f.name + " ;"; break;
            case 24: {
                r = f.returnType + " " + f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ") ;";
                for (auto& l : f.locals) r += "\n" + l.typeStr + " " + l.name + " ;";
                break;
            }
            case 25: {
                r = f.returnType + " " + f.name + "(";
                for (size_t i = 0; i < f.params.size(); ++i) {
                    if (i) r += ", ";
                    r += f.params[i].typeStr + " " + f.params[i].name;
                }
                r += ") ;";
                for (auto& p : f.params) r += "\n" + p.typeStr + " " + p.name + " ;";
                for (auto& l : f.locals) r += "\n" + l.typeStr + " " + l.name + " ;";
                break;
            }
            case 26: {
                r = "";
                for (auto& l : f.locals) r += l.typeStr + " " + l.name + " ;\n";
                if (!r.empty()) r.pop_back();
                break;
            }
            case 27: {
                r = "";
                for (auto& p : f.params) r += p.typeStr + " " + p.name + " ;\n";
                for (auto& l : f.locals) r += l.typeStr + " " + l.name + " ;\n";
                if (!r.empty()) r.pop_back();
                break;
            }
            case 28: {
                r = "";
                for (auto& p : f.params) r += p.name + "\n";
                for (auto& l : f.locals) r += l.name + "\n";
                if (!r.empty()) r.pop_back();
                break;
            }
            case 29: r = ""; break;
            case 30: {
                r = f.returnType + " " + f.name + " (";
                for (auto& p : f.params) r += " " + p.typeStr + " " + p.name;
                r += " )";
                break;
            }
            case 31: {
                r = f.returnType + " " + f.name + " (";
                for (auto& p : f.params) r += " " + p.typeStr + " " + p.name;
                r += " )";
                for (auto& l : f.locals) r += "\n" + l.typeStr + " " + l.name + " ;";
                break;
            }
            case 32: {
                r = f.returnType + " " + f.name + " (";
                for (auto& p : f.params) r += " " + p.typeStr + " " + p.name;
                r += " ) ;";
                for (auto& l : f.locals) r += "\n" + l.typeStr + " " + l.name + " ;";
                break;
            }
            default: r += "() ;"; break;
        }
        return r;
    }
    void p2ListAllFunctions() {
        std::vector<std::string> names;
        if (P2_A == 7 || P2_A == 8) names = funcOrder;
        else {
            for (auto& kv : funcInfos) names.push_back(kv.first);
            std::sort(names.begin(), names.end());
        }
        for (size_t idx = 0; idx < names.size(); ++idx) {
            auto& n = names[idx];
            auto& f = funcInfos[n];
            switch (P2_A) {
                case 0: case 7: std::cout << n << "\n"; break;
                case 1: std::cout << n << "()\n"; break;
                case 2: case 8: std::cout << p2FmtSig(f, P2_F) << "\n"; break;
                case 3: std::cout << f.returnType << " " << n << "\n"; break;
                case 4: std::cout << f.returnType << " " << n << "()\n"; break;
                case 5: std::cout << p2FmtSig(f, 13) << "\n"; break;
                case 6: std::cout << p2FmtSig(f, 2) << "\n"; break;
                case 9: if (idx) std::cout << " "; std::cout << n; if (idx + 1 == names.size()) std::cout << "\n"; break;
                case 10: std::cout << n << "() : " << f.returnType << "\n"; break;
                case 11: break;
                default: std::cout << n << "\n"; break;
            }
        }
    }
    void p2ListFunction(const std::string& n) {
        auto it = funcInfos.find(n);
        if (it == funcInfos.end()) return;
        std::string s = p2FmtSig(it->second, P2_F);
        if (!s.empty()) std::cout << s << "\n";
    }
    void parseLocalDecl() {
        parseDecl(false);
    }
    void parseBlockStmt() {
        if (!match("{")) errUnexpectedHere();
        parseBlockBody();
    }
    void parseBlockBody() {
        scopes.push_back({});
        while (!check("}")) {
            if (atEnd()) errUnexpectedHere();
            if (pe().kind == TokKind::IDENT && isTypeWord(pe().text)) parseDecl(false);
            else parseStmt();
        }
        advance(); // }
        scopes.pop_back();
    }
    void parseStmt() {
        if (match(";")) return;
        if (check("{")) { parseBlockStmt(); return; }
        if (pe().kind == TokKind::IDENT && isTypeWord(pe().text)) { parseDecl(false); return; }
        if (pe().kind == TokKind::IDENT) {
            const std::string& kw = pe().text;
            if (kw == "if") {
                advance();
                if (!match("(")) errUnexpectedHere();
                parseExpr(false);
                if (!match(")")) errUnexpectedHere();
                parseStmt();
                if (pe().kind == TokKind::IDENT && pe().text == "else") {
                    advance();
                    parseStmt();
                }
                return;
            }
            if (kw == "while") {
                advance();
                if (!match("(")) errUnexpectedHere();
                parseExpr(false);
                if (!match(")")) errUnexpectedHere();
                parseStmt();
                return;
            }
            if (kw == "do") {
                advance();
                parseStmt();
                if (!(pe().kind == TokKind::IDENT && pe().text == "while")) errUnexpectedHere();
                advance();
                if (!match("(")) errUnexpectedHere();
                parseExpr(false);
                if (!match(")")) errUnexpectedHere();
                if (!match(";")) errUnexpectedHere();
                return;
            }
            if (kw == "for") {
                advance();
                if (!match("(")) errUnexpectedHere();
                scopes.push_back({});
                if (!check(";")) {
                    if (pe().kind == TokKind::IDENT && isTypeWord(pe().text)) parseDecl(false);
                    else { parseExpr(false); if (!match(";")) errUnexpectedHere(); }
                } else advance();
                if (!check(";")) parseExpr(false);
                if (!match(";")) errUnexpectedHere();
                if (!check(")")) parseExpr(false);
                if (!match(")")) errUnexpectedHere();
                parseStmt();
                scopes.pop_back();
                return;
            }
            if (kw == "return") {
                advance();
                if (!match(";")) { parseExpr(false); if (!match(";")) errUnexpectedHere(); }
                return;
            }
            if (kw == "break" || kw == "continue") {
                advance();
                if (!match(";")) errUnexpectedHere();
                return;
            }
            if (kw == "cin" && pe(1).text == ">>") {
                advance();
                bool any = false;
                while (match(">>")) {
                    any = true;
                    if (pe().kind != TokKind::IDENT) errUnexpectedHere();
                    Token id = advance();
                    if (lookup(id.text) == nullptr) errUndef(id.text, id.line);
                    while (match("[")) {
                        parseExpr(false);
                        if (!match("]")) errUnexpectedHere();
                    }
                    while (check("++") || check("--")) advance();
                }
                if (!any) errUnexpectedHere();
                if (!match(";")) errUnexpectedHere();
                return;
            }
            if (kw == "cout" && pe(1).text == "<<") {
                advance();
                bool any = false;
                while (match("<<")) {
                    any = true;
                    if (pe().kind == TokKind::IDENT && pe().text == "endl") { advance(); continue; }
                    parseExpr(true);
                }
                if (!any) errUnexpectedHere();
                if (!match(";")) errUnexpectedHere();
                return;
            }
            if (kw == "else") errUnexpectedHere();
        }
        parseExpr(false);
        if (!match(";")) errUnexpectedHere();
    }
    ExprInfo parseExpr(bool stop) { return parseComma(stop); }
    ExprInfo parseComma(bool stop) {
        ExprInfo lhs = parseAssign(stop);
        while (match(",")) lhs = parseAssign(stop);
        return lhs;
    }
    ExprInfo parseAssign(bool stop) {
        ExprInfo lhs = parseCond(stop);
        if (check("=") || check("+=") || check("-=") || check("*=") || check("/=") || check("%=")) {
            if (!lhs.lvalue) errUnexpectedHere();
            advance();
            parseAssign(stop);
            return ExprInfo();
        }
        return lhs;
    }
    ExprInfo parseCond(bool stop) {
        ExprInfo lhs = parseOr(stop);
        if (check("?")) {
            advance();
            parseExpr(false);
            if (!check(":")) errUnexpectedHere();
            advance();
            parseAssign(false);
            return ExprInfo();
        }
        return lhs;
    }
    ExprInfo parseOr(bool stop) {
        ExprInfo lhs = parseAnd(stop);
        while (check("||")) { advance(); parseAnd(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseAnd(bool stop) {
        ExprInfo lhs = parseBitOr(stop);
        while (check("&&")) { advance(); parseBitOr(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseBitOr(bool stop) {
        ExprInfo lhs = parseXor(stop);
        while (check("|")) { advance(); parseXor(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseXor(bool stop) {
        ExprInfo lhs = parseBitAnd(stop);
        while (check("^")) { advance(); parseBitAnd(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseBitAnd(bool stop) {
        ExprInfo lhs = parseEq(stop);
        while (check("&")) { advance(); parseEq(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseEqualityExpr(bool stop) { return parseEq(stop); }
    ExprInfo parseEq(bool stop) {
        ExprInfo lhs = parseRel(stop);
        while (check("==") || check("!=")) { advance(); parseRel(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseRel(bool stop) {
        ExprInfo lhs = parseShift(stop);
        while (check("<") || check("<=") || check(">") || check(">=")) { advance(); parseShift(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseShift(bool stop) {
        ExprInfo lhs = parseAdd(stop);
        while (true) {
            if (stop && check("<<")) break;
            if (check("<<") || check(">>")) { advance(); parseAdd(stop); lhs.lvalue = false; }
            else break;
        }
        return lhs;
    }
    ExprInfo parseAdd(bool stop) {
        ExprInfo lhs = parseMul(stop);
        while (check("+") || check("-")) { advance(); parseMul(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseMul(bool stop) {
        ExprInfo lhs = parseUnary(stop);
        while (check("*") || check("/") || check("%")) { advance(); parseUnary(stop); lhs.lvalue = false; }
        return lhs;
    }
    ExprInfo parseUnary(bool stop) {
        if (check("-") || check("!") || check("+") || check("++") || check("--") || check("~")) {
            std::string op = pe().text;
            int opln = pe().line;
            advance();
            ExprInfo e = parseUnary(stop);
            if ((op == "++" || op == "--") && !e.lvalue) errUnexpected(op, opln);
            return ExprInfo();
        }
        return parsePrimary(stop);
    }
    ExprInfo parsePrimary(bool) {
        const Token& t = pe();
        if (t.kind == TokKind::INT_LIT || t.kind == TokKind::FLOAT_LIT || t.kind == TokKind::CHAR_LIT) {
            advance();
            return ExprInfo();
        }
        if (t.kind == TokKind::STRING_LIT) {
            ExprInfo ei; ei.isStrLit = true; ei.strVal = t.sval;
            advance();
            return ei;
        }
        if (t.kind == TokKind::IDENT) {
            std::string id = t.text;
            int ln = t.line;
            if (id == "true" || id == "false") { advance(); return ExprInfo(); }
            if (isReservedWord(id)) errUnexpected(id, ln);
            advance();
            if (match("(")) {
                bool isListBuiltin = (id == "ListAllVariables" || id == "ListVariable" ||
                                      id == "ListFunction" || id == "ListAllFunctions");
                if (!isListBuiltin && functionNames.find(id) == functionNames.end()) errUndefFunc(id, ln);
                std::vector<ExprInfo> args;
                if (!check(")")) {
                    while (true) {
                        args.push_back(parseAssign(false));
                        if (!match(",")) break;
                    }
                }
                if (!match(")")) errUnexpectedHere();
                if (id == "ListAllVariables") {
                    std::vector<std::string> names;
                    for (auto& kv : scopes[0]) names.push_back(kv.first);
                    std::sort(names.begin(), names.end());
                    for (auto& n : names) std::cout << n << "\n";
                    return ExprInfo();
                }
                if (id == "ListVariable") {
                    if (args.size() == 1 && args[0].isStrLit) {
                        auto it = scopes[0].find(args[0].strVal);
                        if (it != scopes[0].end()) {
                            printVarDecl(it->second, args[0].strVal);
                        }
                    }
                    return ExprInfo();
                }
                if (id == "ListAllFunctions") {
                    p2ListAllFunctions();
                    return ExprInfo();
                }
                if (id == "ListFunction") {
                    if (args.size() == 1 && args[0].isStrLit) p2ListFunction(args[0].strVal);
                    return ExprInfo();
                }
                if (functionNames.find(id) == functionNames.end()) errUndefFunc(id, ln);
                return ExprInfo();
            }
            if (lookup(id) == nullptr) errUndef(id, ln);
            ExprInfo res;
            res.lvalue = true;
            while (true) {
                if (match("[")) {
                    parseExpr(false);
                    if (!match("]")) errUnexpectedHere();
                    res.lvalue = true;
                } else if (check("++") || check("--")) {
                    if (!res.lvalue) errUnexpectedHere();
                    advance();
                    res.lvalue = false;
                } else break;
            }
            return res;
        }
        if (t.kind == TokKind::OP && t.text == "(") {
            advance();
            ExprInfo e = parseExpr(false);
            if (!(pe().kind == TokKind::OP && pe().text == ")")) errUnexpectedHere();
            advance();
            while (check("++") || check("--")) {
                if (!e.lvalue) errUnexpectedHere();
                advance();
                e.lvalue = false;
            }
            return e;
        }
        errUnexpectedHere();
    }
};

class OurCInterpreter {
public:
    Interpreter interp;
    Parser parser;
    explicit OurCInterpreter(Parser p) : parser(std::move(p)) {}

    void run() {
#if PROJECT == 1
        std::cout << "Program starts...\n";
        interp.p1Mode = true;
        {
            P1Parser p1(parser.toks);
            while (!p1.atEnd()) {
                std::cout << "> ";
                if (p1.pe().kind == TokKind::IDENT && p1.pe().text == "quit") {
                    p1.advance();
                    break;
                }
                int startLine = p1.pe().line;
                try {
                    ExprPtr e = p1.parseExpr();
                    if (p1.pe().kind == TokKind::ERROR)
                        throw CError("Unrecognized token with first char : '" + p1.pe().text + "'", p1.pe().line);
                    bool hasSemi = false;
                    if (p1.pe().kind != TokKind::END) {
                        if (p1.pe().text != ";")
                            throw CError("Unexpected token : '" + p1.pe().text + "'", p1.pe().line);
                        hasSemi = true;
                    }
                    interp.p1ExprLine = startLine;
                    ValPtr v = e->eval(interp);
                    if (hasSemi) p1.advance();
                    std::cout << (v ? v->display() : "") << "\n";
                } catch (CError& err) {
                    std::cout << err.msg << "\n";
                    int ln = err.line ? err.line : startLine;
                    while (!p1.atEnd() && p1.pe().line <= ln) p1.advance();
                }
            }
        }
        std::cout << "Program exits...\n";
#elif PROJECT == 2
        {
            P2Processor p2(parser.toks);
            p2.run();
        }
#else
        std::cout << "Our-C running ...\n";
        interp.tokenStream = &parser.toks;
        interp.tokenPos = &parser.pos;
        while (!parser.atEnd()) {
            std::cout << "> ";
            TopItem item;
            try {
                item = parser.parseTop();
            } catch (Parser::P3Err& err) {
                std::cout << err.full << "\n";
                while (!parser.atEnd() && parser.pe().line <= err.physLine) parser.advance();
                parser.lastLine = err.physLine;
                parser.scopes.resize(1);
                continue;
            } catch (CError& err) {
                std::cout << "Error: " << err.msg << "\n";
                break;
            }
            if (parser.pos > 0) parser.lastLine = parser.toks[parser.pos - 1].line;
            if (item.kind == TopItem::DONE) {
                std::cout << "Our-C exited ...\n";
                return;
            }
            if (item.kind == TopItem::END) break;
            if (item.kind == TopItem::DECL) {
                std::set<std::string> seen;
                for (auto& kv : interp.global->vars) seen.insert(kv.first);
                for (auto& d : item.decl->decls) {
                    if (seen.count(d.name)) std::cout << "New definition of " << d.name << " entered ...\n";
                    else std::cout << "Definition of " << d.name << " entered ...\n";
                    seen.insert(d.name);
                }
#if PROJECT >= 3
                try { item.decl->exec(interp); }
                catch (CError& err) { std::cout << "Error: " << err.msg << "\n"; }
#endif
            } else if (item.kind == TopItem::FUNC) {
                if (interp.functions.count(item.func->name))
                    std::cout << "New definition of " << item.func->name << "() entered ...\n";
                else
                    std::cout << "Definition of " << item.func->name << "() entered ...\n";
#if PROJECT >= 3
                interp.functions[item.func->name] = item.func;
#endif
            } else if (item.kind == TopItem::STMT) {
#if PROJECT >= 3
                bool ok = true;
                try {
                    item.stmt->exec(interp);
                } catch (CError& err) {
                    std::cout << "Error: " << err.msg << "\n";
                    ok = false;
                } catch (BreakSignal&) {
                } catch (ContinueSignal&) {
                } catch (ReturnSignal&) {
                }
                if (ok)
#endif
                    std::cout << "Statement executed ...\n";
            }
        }
        std::cout << "Our-C exited ...\n";
#endif
    }
};

int main() {
    std::string firstLine;
    std::getline(std::cin, firstLine);
    std::string rest((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    Scanner scanner(rest);
    Parser parser(scanner.scanAll());
    OurCInterpreter app(std::move(parser));
    app.run();
    return 0;
}
