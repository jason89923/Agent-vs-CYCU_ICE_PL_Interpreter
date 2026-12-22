#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <deque>

#ifndef OURC_PROJECT
#define OURC_PROJECT 1
#endif

namespace ourc {

class RuntimeError : public std::runtime_error {
public:
    explicit RuntimeError(const std::string& s) : std::runtime_error(s) {}
};

class LexError : public std::runtime_error {
public:
    explicit LexError(const std::string& s) : std::runtime_error(s) {}
};

class ParseError : public std::runtime_error {
public:
    std::string tokenText;
    bool hasToken = false;
    int line = 0;
    explicit ParseError(const std::string& s) : std::runtime_error(s) {}
    ParseError(const std::string& s, const std::string& tok, int ln = 0)
        : std::runtime_error(s), tokenText(tok), hasToken(true), line(ln) {}
};

struct Token {
    enum class Kind { IDENT, INT_LIT, FLOAT_LIT, STRING_LIT, CHAR_LIT, SYM, END };
    Kind kind = Kind::END;
    std::string text;
    long long ival = 0;
    double dval = 0.0;
    std::string sval;
    char cval = 0;
    int line = 1;
};

class Lexer {
    std::string src;
    size_t pos = 0;
    bool allowBrackets = true;
    std::vector<size_t> lineStarts;

    int lineAtPos(size_t p) const {
        auto it = std::upper_bound(lineStarts.begin(), lineStarts.end(), p);
        int idx = static_cast<int>(it - lineStarts.begin());
        return idx < 1 ? 1 : idx;
    }

    static bool isIdentStart(char c) {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
    }
    static bool isIdentPart(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    }
    static char escapeChar(char c) {
        switch (c) {
            case 'n': return '\n';
            case 't': return '\t';
            case 'r': return '\r';
            case '0': return '\0';
            case '\\': return '\\';
            case '\'': return '\'';
            case '"': return '"';
            default: return c;
        }
    }
public:
    explicit Lexer(const std::string& s, bool brackets = true) : src(s), allowBrackets(brackets) {
        lineStarts.push_back(0);
        for (size_t i = 0; i < src.size(); ++i) {
            if (src[i] == '\n') lineStarts.push_back(i + 1);
        }
    }

    void discardRestOfLine(int line) {
        if (pos < src.size() && lineAtPos(pos) == line) {
            size_t p = src.find('\n', pos);
            if (p == std::string::npos) pos = src.size();
            else pos = p + 1;
        }
    }

    void skipSpaceAndComments() {
        while (pos < src.size()) {
            char c = src[pos];
            if (std::isspace(static_cast<unsigned char>(c))) {
                ++pos;
            } else if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
                pos += 2;
                while (pos < src.size() && src[pos] != '\n') ++pos;
            } else if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '*') {
                pos += 2;
                while (pos + 1 < src.size() && !(src[pos] == '*' && src[pos + 1] == '/')) ++pos;
                if (pos + 1 < src.size()) pos += 2;
                else pos = src.size();
            } else {
                break;
            }
        }
    }

    bool atEnd() {
        skipSpaceAndComments();
        return pos >= src.size();
    }

    bool atQuitCommand() {
        skipSpaceAndComments();
        if (pos + 4 > src.size() || src.compare(pos, 4, "quit") != 0) return false;
        if (pos + 4 < src.size()) {
            unsigned char nx = static_cast<unsigned char>(src[pos + 4]);
            if (std::isalnum(nx) || nx == '_') return false;
        }
        return true;
    }

    Token next() {
        skipSpaceAndComments();
        Token t;
        t.line = lineAtPos(pos);
        if (pos >= src.size()) {
            t.kind = Token::Kind::END;
            t.text = "";
            return t;
        }
        char c = src[pos];
        if (isIdentStart(c)) {
            size_t start = pos;
            while (pos < src.size() && isIdentPart(src[pos])) ++pos;
            t.kind = Token::Kind::IDENT;
            t.text = src.substr(start, pos - start);
            return t;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && pos + 1 < src.size() && std::isdigit(static_cast<unsigned char>(src[pos + 1])))) {
            size_t start = pos;
            bool isFloat = false;
            if (c == '.') {
                isFloat = true;
                ++pos;
                while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) ++pos;
            } else {
                while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) ++pos;
                if (pos < src.size() && src[pos] == '.') {
                    isFloat = true;
                    ++pos;
                    while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) ++pos;
                }
            }
            t.text = src.substr(start, pos - start);
            if (isFloat) {
                t.kind = Token::Kind::FLOAT_LIT;
                t.dval = std::stod(t.text);
            } else {
                t.kind = Token::Kind::INT_LIT;
                t.ival = std::stoll(t.text);
            }
            return t;
        }
        if (c == '"') {
            ++pos;
            std::string val;
            bool closed = false;
            while (pos < src.size()) {
                char ch = src[pos++];
                if (ch == '"') { closed = true; break; }
                if (ch == '\\' && pos < src.size()) {
                    char e = src[pos++];
                    val.push_back(escapeChar(e));
                } else {
                    val.push_back(ch);
                }
            }
            if (!closed) throw LexError("Unterminated string literal");
            t.kind = Token::Kind::STRING_LIT;
            t.sval = val;
            t.text = "\"" + val + "\"";
            return t;
        }
        if (c == '\'') {
            ++pos;
            if (pos >= src.size()) throw LexError("Unterminated character constant");
            char val;
            if (src[pos] == '\\' && pos + 1 < src.size()) {
                ++pos;
                val = escapeChar(src[pos++]);
            } else {
                val = src[pos++];
            }
            if (pos >= src.size() || src[pos] != '\'') throw LexError("Unterminated character constant");
            ++pos;
            t.kind = Token::Kind::CHAR_LIT;
            t.cval = val;
            t.text = std::string("'") + val + "'";
            return t;
        }
        static const std::vector<std::string> p2Two = {
            "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ":="
        };
        static const std::vector<std::string> p1Two = {
            "<=", ">=", "==", "!=", "&&", "||", ":="
        };
        const auto& twoChar = allowBrackets ? p2Two : p1Two;
        if (pos + 1 < src.size()) {
            std::string s2 = src.substr(pos, 2);
            for (const auto& op : twoChar) {
                if (s2 == op) {
                    pos += 2;
                    t.kind = Token::Kind::SYM;
                    t.text = s2;
                    return t;
                }
            }
        }
        if (!allowBrackets) {
            static const std::string p1singles = "+-*/=<>!();";
            if (p1singles.find(c) != std::string::npos) {
                ++pos;
                t.kind = Token::Kind::SYM;
                t.text = std::string(1, c);
                return t;
            }
            throw LexError(std::string("Unrecognized token with first char : '") + c + "'");
        }
        static const std::string singles = "+-*/%=<>!(){}[];,.:?&|";
        if (singles.find(c) != std::string::npos) {
            ++pos;
            t.kind = Token::Kind::SYM;
            t.text = std::string(1, c);
            return t;
        }
        throw LexError(std::string("Unrecognized token with first char : '") + c + "'");
    }
};

class Value;
using ArrayPtr = std::shared_ptr<std::vector<Value>>;

class Value {
public:
    enum class Type { INT, FLOAT, BOOL, STRING, CHAR, ARRAY, STREAM, VOID };
    Type type = Type::INT;
    long long i = 0;
    double d = 0.0;
    bool b = false;
    std::string s;
    char c = 0;
    ArrayPtr arr;

    static Value makeInt(long long v) { Value x; x.type = Type::INT; x.i = v; return x; }
    static Value makeFloat(double v) { Value x; x.type = Type::FLOAT; x.d = v; return x; }
    static Value makeFloat32(double v) { Value x; x.type = Type::FLOAT; x.d = static_cast<double>(static_cast<float>(v)); return x; }
    static Value makeBool(bool v) { Value x; x.type = Type::BOOL; x.b = v; return x; }
    static Value makeString(const std::string& v) { Value x; x.type = Type::STRING; x.s = v; return x; }
    static Value makeChar(char v) { Value x; x.type = Type::CHAR; x.c = v; return x; }
    static Value makeArray(ArrayPtr a) { Value x; x.type = Type::ARRAY; x.arr = a; return x; }
    static Value makeStream() { Value x; x.type = Type::STREAM; return x; }
    static Value makeVoid() { Value x; x.type = Type::VOID; return x; }

    bool isNumeric() const { return type == Type::INT || type == Type::FLOAT || type == Type::CHAR || type == Type::BOOL; }
    double asDouble() const {
        switch (type) {
            case Type::INT: return static_cast<double>(i);
            case Type::FLOAT: return d;
            case Type::CHAR: return static_cast<double>(static_cast<unsigned char>(c));
            case Type::BOOL: return b ? 1.0 : 0.0;
            default: throw RuntimeError("Value is not numeric");
        }
    }
    long long asInt() const {
        switch (type) {
            case Type::INT: return i;
            case Type::FLOAT: return static_cast<long long>(d);
            case Type::CHAR: return static_cast<unsigned char>(c);
            case Type::BOOL: return b ? 1 : 0;
            default: throw RuntimeError("Value is not integer");
        }
    }
    bool asBool() const {
        switch (type) {
            case Type::BOOL: return b;
            case Type::INT: return i != 0;
            case Type::FLOAT: return d != 0.0;
            case Type::CHAR: return c != 0;
            case Type::STRING: return !s.empty();
            case Type::ARRAY: return arr != nullptr;
            case Type::STREAM: return true;
            default: return false;
        }
    }
    static std::string formatFloat(double v) {
        std::ostringstream os;
        os << std::fixed << std::setprecision(3) << v;
        return os.str();
    }
    std::string toString() const {
        switch (type) {
            case Type::INT: return std::to_string(i);
            case Type::FLOAT: return formatFloat(d);
            case Type::BOOL: return b ? "true" : "false";
            case Type::STRING: return s;
            case Type::CHAR: return std::string(1, c);
            case Type::STREAM: return "cout";
            case Type::ARRAY: return "[array]";
            default: return "";
        }
    }
    std::string toPrintString() const {
        return toString();
    }
};

class Expr {
public:
    virtual ~Expr() = default;
    virtual Value eval(class Interpreter& in) = 0;
    virtual Value* lvalue(class Interpreter& in) { (void)in; throw RuntimeError("Invalid lvalue"); }
};

class Stmt {
public:
    virtual ~Stmt() = default;
    virtual void exec(class Interpreter& in, bool topLevel) = 0;
};

struct Variable {
    Value value;
    std::string type;
    Value* ref = nullptr;
};

class Scope {
    std::shared_ptr<Scope> parent;
public:
    std::unordered_map<std::string, Variable> vars;
    explicit Scope(std::shared_ptr<Scope> p = nullptr) : parent(std::move(p)) {}
    Variable* find(const std::string& name) {
        auto it = vars.find(name);
        if (it != vars.end()) return &it->second;
        if (parent) return parent->find(name);
        return nullptr;
    }
    void define(const std::string& name, const std::string& type, const Value& v) {
        Variable var;
        var.value = v;
        var.type = type;
        var.ref = nullptr;
        vars[name] = var;
    }
    void defineRef(const std::string& name, const std::string& type, Value* ref) {
        Variable var;
        var.type = type;
        var.ref = ref;
        vars[name] = var;
    }
};

struct ParamInfo {
    std::string type;
    std::string name;
    bool byRef = false;
    bool isArray = false;
};

class FunctionDef {
public:
    std::string returnType;
    std::string name;
    std::vector<ParamInfo> params;
    std::vector<std::shared_ptr<Stmt>> body;
};

struct ReturnSignal { Value value; };
struct BreakSignal {};
struct ContinueSignal {};

class Interpreter;

class LiteralExpr : public Expr {
    Value v;
public:
    explicit LiteralExpr(const Value& val) : v(val) {}
    Value eval(Interpreter&) override { return v; }
};

class VarExpr : public Expr {
public:
    std::string name;
    explicit VarExpr(const std::string& n) : name(n) {}
    Value eval(Interpreter& in) override;
    Value* lvalue(Interpreter& in) override;
};

class UnaryExpr : public Expr {
public:
    std::string op;
    std::shared_ptr<Expr> operand;
    UnaryExpr(const std::string& o, std::shared_ptr<Expr> e) : op(o), operand(std::move(e)) {}
    Value eval(Interpreter& in) override;
};

class BinaryExpr : public Expr {
public:
    std::string op;
    std::shared_ptr<Expr> left, right;
    BinaryExpr(const std::string& o, std::shared_ptr<Expr> l, std::shared_ptr<Expr> r)
        : op(o), left(std::move(l)), right(std::move(r)) {}
    Value eval(Interpreter& in) override;
};

class ConditionalExpr : public Expr {
public:
    std::shared_ptr<Expr> cond, thenExpr, elseExpr;
    ConditionalExpr(std::shared_ptr<Expr> c, std::shared_ptr<Expr> t, std::shared_ptr<Expr> e)
        : cond(std::move(c)), thenExpr(std::move(t)), elseExpr(std::move(e)) {}
    Value eval(Interpreter& in) override;
};

class CommaExpr : public Expr {
public:
    std::shared_ptr<Expr> left, right;
    CommaExpr(std::shared_ptr<Expr> l, std::shared_ptr<Expr> r)
        : left(std::move(l)), right(std::move(r)) {}
    Value eval(Interpreter& in) override;
};

class AssignExpr : public Expr {
public:
    std::string op;
    std::shared_ptr<Expr> target, value;
    AssignExpr(const std::string& o, std::shared_ptr<Expr> t, std::shared_ptr<Expr> v)
        : op(o), target(std::move(t)), value(std::move(v)) {}
    Value eval(Interpreter& in) override;
};

class CallExpr : public Expr {
public:
    std::string name;
    std::vector<std::shared_ptr<Expr>> args;
    CallExpr(const std::string& n, std::vector<std::shared_ptr<Expr>> a) : name(n), args(std::move(a)) {}
    Value eval(Interpreter& in) override;
};

class IndexExpr : public Expr {
public:
    std::shared_ptr<Expr> base;
    std::shared_ptr<Expr> index;
    IndexExpr(std::shared_ptr<Expr> b, std::shared_ptr<Expr> i) : base(std::move(b)), index(std::move(i)) {}
    Value eval(Interpreter& in) override;
    Value* lvalue(Interpreter& in) override;
};

class PostfixExpr : public Expr {
public:
    std::string op;
    std::shared_ptr<Expr> target;
    PostfixExpr(const std::string& o, std::shared_ptr<Expr> t) : op(o), target(std::move(t)) {}
    Value eval(Interpreter& in) override;
};

class DeclStmt : public Stmt {
public:
    struct Declarator {
        std::string name;
        std::vector<std::shared_ptr<Expr>> dims;
        std::shared_ptr<Expr> init;
    };
    std::string typeName;
    std::vector<Declarator> decls;
    DeclStmt(const std::string& t, std::vector<Declarator> d) : typeName(t), decls(std::move(d)) {}
    void exec(Interpreter& in, bool topLevel) override;
    static Value defaultValue(const std::string& typeName);
    static Value coerce(const std::string& typeName, const Value& v);
};

class ExprStmt : public Stmt {
public:
    std::shared_ptr<Expr> expr;
    explicit ExprStmt(std::shared_ptr<Expr> e) : expr(std::move(e)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class BlockStmt : public Stmt {
public:
    std::vector<std::shared_ptr<Stmt>> stmts;
    explicit BlockStmt(std::vector<std::shared_ptr<Stmt>> s) : stmts(std::move(s)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class IfStmt : public Stmt {
public:
    std::shared_ptr<Expr> cond;
    std::shared_ptr<Stmt> thenStmt, elseStmt;
    IfStmt(std::shared_ptr<Expr> c, std::shared_ptr<Stmt> t, std::shared_ptr<Stmt> e)
        : cond(std::move(c)), thenStmt(std::move(t)), elseStmt(std::move(e)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class WhileStmt : public Stmt {
public:
    std::shared_ptr<Expr> cond;
    std::shared_ptr<Stmt> body;
    WhileStmt(std::shared_ptr<Expr> c, std::shared_ptr<Stmt> b) : cond(std::move(c)), body(std::move(b)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class ForStmt : public Stmt {
public:
    std::shared_ptr<Stmt> initStmt;
    std::shared_ptr<Expr> cond, step;
    std::shared_ptr<Stmt> body;
    ForStmt(std::shared_ptr<Stmt> i, std::shared_ptr<Expr> c, std::shared_ptr<Expr> s, std::shared_ptr<Stmt> b)
        : initStmt(std::move(i)), cond(std::move(c)), step(std::move(s)), body(std::move(b)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class DoWhileStmt : public Stmt {
public:
    std::shared_ptr<Stmt> body;
    std::shared_ptr<Expr> cond;
    DoWhileStmt(std::shared_ptr<Stmt> b, std::shared_ptr<Expr> c) : body(std::move(b)), cond(std::move(c)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class ReturnStmt : public Stmt {
public:
    std::shared_ptr<Expr> expr;
    explicit ReturnStmt(std::shared_ptr<Expr> e) : expr(std::move(e)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class BreakStmt : public Stmt {
public:
    void exec(Interpreter&, bool) override { throw BreakSignal(); }
};

class ContinueStmt : public Stmt {
public:
    void exec(Interpreter&, bool) override { throw ContinueSignal(); }
};

class FunctionDeclStmt : public Stmt {
public:
    std::shared_ptr<FunctionDef> def;
    explicit FunctionDeclStmt(std::shared_ptr<FunctionDef> d) : def(std::move(d)) {}
    void exec(Interpreter& in, bool topLevel) override;
};

class ExitStmt : public Stmt {
public:
    void exec(Interpreter&, bool) override {}
};

class Interpreter {
public:
    std::shared_ptr<Scope> global;
    std::shared_ptr<Scope> current;
    std::unordered_map<std::string, std::shared_ptr<FunctionDef>> functions;
    std::string currentReturnType;
    bool inFunction = false;

    Interpreter() {
        global = std::make_shared<Scope>(nullptr);
        current = global;
        global->define("cout", "stream", Value::makeStream());
        global->define("endl", "string", Value::makeString("\n"));
    }

    class ScopeGuard {
        Interpreter& in;
        std::shared_ptr<Scope> old;
    public:
        ScopeGuard(Interpreter& i, std::shared_ptr<Scope> n) : in(i), old(i.current) { in.current = std::move(n); }
        ~ScopeGuard() { in.current = old; }
    };

    Variable* findVarObj(const std::string& name) {
        return current ? current->find(name) : nullptr;
    }

    Value* findVar(const std::string& name) {
        Variable* p = findVarObj(name);
        if (!p) return nullptr;
        return p->ref ? p->ref : &p->value;
    }

    Value* requireVar(const std::string& name) {
        Value* p = findVar(name);
        if (!p) throw RuntimeError("Undefined identifier : '" + name + "'");
        return p;
    }

    void assignVar(const std::string& name, const Value& v) {
        Variable* var = findVarObj(name);
        if (!var) throw RuntimeError("Undefined identifier : '" + name + "'");
        var->value = DeclStmt::coerce(var->type, v);
    }

    Value makeArrayValue(const std::string& typeName, const std::vector<int>& dims, size_t idx) {
        if (idx >= dims.size()) return DeclStmt::defaultValue(typeName);
        int n = dims[idx];
        if (n < 0) n = 0;
        auto arr = std::make_shared<std::vector<Value>>();
        arr->reserve(static_cast<size_t>(n));
        for (int k = 0; k < n; ++k) arr->push_back(makeArrayValue(typeName, dims, idx + 1));
        return Value::makeArray(arr);
    }

    Value callFunction(const std::string& name, const std::vector<Value>& args,
                       const std::vector<Value*>& refArgs) {
        auto it = functions.find(name);
        if (it == functions.end()) throw RuntimeError("Undefined function : '" + name + "'");
        auto def = it->second;
        if (args.size() != def->params.size()) throw RuntimeError("Argument count mismatch for function '" + name + "'");
        auto callScope = std::make_shared<Scope>(global);
        ScopeGuard guard(*this, callScope);
        for (size_t k = 0; k < def->params.size(); ++k) {
            const ParamInfo& pi = def->params[k];
            if (pi.byRef) {
                callScope->defineRef(pi.name, pi.type, refArgs[k]);
            } else if (pi.isArray) {
                callScope->define(pi.name, pi.type, args[k]);
            } else {
                callScope->define(pi.name, pi.type, DeclStmt::coerce(pi.type, args[k]));
            }
        }
        bool oldIn = inFunction;
        std::string oldRet = currentReturnType;
        inFunction = true;
        currentReturnType = def->returnType;
        Value result = Value::makeVoid();
        try {
            for (const auto& st : def->body) {
                st->exec(*this, false);
            }
        } catch (const ReturnSignal& rs) {
            result = rs.value;
        } catch (...) {
            inFunction = oldIn;
            currentReturnType = oldRet;
            throw;
        }
        inFunction = oldIn;
        currentReturnType = oldRet;
        if (def->returnType == "void" || result.type == Value::Type::VOID) return Value::makeVoid();
        return DeclStmt::coerce(def->returnType, result);
    }

    void emitDefinition(const std::string& name) {
        std::cout << "Definition of " << name << " entered ...\n";
    }
};

Value* VarExpr::lvalue(Interpreter& in) {
    return in.requireVar(name);
}
Value VarExpr::eval(Interpreter& in) {
    if (name == "true") return Value::makeBool(true);
    if (name == "false") return Value::makeBool(false);
    return *in.requireVar(name);
}

Value UnaryExpr::eval(Interpreter& in) {
    Value v = operand->eval(in);
    if (op == "+") {
        if (v.type == Value::Type::FLOAT) return Value::makeFloat(v.d);
        if (v.type == Value::Type::INT) return Value::makeInt(v.i);
        if (v.type == Value::Type::CHAR) return Value::makeInt(static_cast<unsigned char>(v.c));
        throw RuntimeError("Invalid unary + operand");
    }
    if (op == "-") {
        if (v.type == Value::Type::FLOAT) return Value::makeFloat(-v.d);
        if (v.type == Value::Type::INT) return Value::makeInt(-v.i);
        if (v.type == Value::Type::CHAR) return Value::makeInt(-static_cast<long long>(static_cast<unsigned char>(v.c)));
        throw RuntimeError("Invalid unary - operand");
    }
    if (op == "!") {
        return Value::makeBool(!v.asBool());
    }
    if (op == "++" || op == "--") {
        Value* p = operand->lvalue(in);
        Value old = *p;
        Value nv;
        if (old.type == Value::Type::FLOAT) nv = Value::makeFloat(old.d + (op == "++" ? 1.0 : -1.0));
        else nv = Value::makeInt(old.asInt() + (op == "++" ? 1 : -1));
        *p = DeclStmt::coerce(old.type == Value::Type::FLOAT ? "float" : "int", nv);
        return *p;
    }
    throw RuntimeError("Unknown unary operator");
}

Value BinaryExpr::eval(Interpreter& in) {
    if (op == "&&") {
        Value l = left->eval(in);
        if (!l.asBool()) return Value::makeBool(false);
        Value r = right->eval(in);
        return Value::makeBool(r.asBool());
    }
    if (op == "||") {
        Value l = left->eval(in);
        if (l.asBool()) return Value::makeBool(true);
        Value r = right->eval(in);
        return Value::makeBool(r.asBool());
    }
    Value l = left->eval(in);
    if (op == "<<" && l.type == Value::Type::STREAM) {
        Value r = right->eval(in);
        std::cout << r.toPrintString();
        return Value::makeStream();
    }
    Value r = right->eval(in);
    if (op == "+") {
        if (l.type == Value::Type::STRING || r.type == Value::Type::STRING) {
            return Value::makeString(l.toString() + r.toString());
        }
        if (l.type == Value::Type::FLOAT || r.type == Value::Type::FLOAT) {
            return Value::makeFloat(l.asDouble() + r.asDouble());
        }
        if (l.type == Value::Type::CHAR && r.type == Value::Type::CHAR) {
            return Value::makeString(std::string(1, l.c) + std::string(1, r.c));
        }
        return Value::makeInt(l.asInt() + r.asInt());
    }
    if (op == "-") {
        if (l.type == Value::Type::FLOAT || r.type == Value::Type::FLOAT)
            return Value::makeFloat(l.asDouble() - r.asDouble());
        return Value::makeInt(l.asInt() - r.asInt());
    }
    if (op == "*") {
        if (l.type == Value::Type::FLOAT || r.type == Value::Type::FLOAT)
            return Value::makeFloat(l.asDouble() * r.asDouble());
        return Value::makeInt(l.asInt() * r.asInt());
    }
    if (op == "/") {
        if (l.type == Value::Type::FLOAT || r.type == Value::Type::FLOAT) {
            double d = r.asDouble();
            if (d == 0.0) throw RuntimeError("Division by zero");
            return Value::makeFloat(l.asDouble() / d);
        }
        long long d = r.asInt();
        if (d == 0) throw RuntimeError("Division by zero");
        return Value::makeInt(l.asInt() / d);
    }
    if (op == "%") {
        if (l.type == Value::Type::FLOAT || r.type == Value::Type::FLOAT) {
            double d = r.asDouble();
            if (d == 0.0) throw RuntimeError("Division by zero");
            return Value::makeFloat(std::fmod(l.asDouble(), d));
        }
        long long d = r.asInt();
        if (d == 0) throw RuntimeError("Division by zero");
        return Value::makeInt(l.asInt() % d);
    }
    if (op == "<<") {
        return Value::makeInt(l.asInt() << r.asInt());
    }
    if (op == ">>") {
        return Value::makeInt(l.asInt() >> r.asInt());
    }
    if (op == "<" || op == "<=" || op == ">" || op == ">=") {
        if (l.type == Value::Type::STRING && r.type == Value::Type::STRING) {
            bool res = false;
            if (op == "<") res = l.s < r.s;
            else if (op == "<=") res = l.s <= r.s;
            else if (op == ">") res = l.s > r.s;
            else res = l.s >= r.s;
            return Value::makeBool(res);
        }
        double a = l.asDouble(), b = r.asDouble();
        bool res = false;
        if (op == "<") res = a < b;
        else if (op == "<=") res = a <= b;
        else if (op == ">") res = a > b;
        else res = a >= b;
        return Value::makeBool(res);
    }
    if (op == "==" || op == "!=") {
        bool eq = false;
        if (l.type == Value::Type::STRING || r.type == Value::Type::STRING) {
            eq = (l.type == Value::Type::STRING && r.type == Value::Type::STRING) ? l.s == r.s : false;
        } else if (l.type == Value::Type::BOOL && r.type == Value::Type::BOOL) {
            eq = l.b == r.b;
        } else {
            eq = l.asDouble() == r.asDouble();
        }
        return Value::makeBool(op == "==" ? eq : !eq);
    }
    throw RuntimeError("Unknown binary operator: " + op);
}

Value ConditionalExpr::eval(Interpreter& in) {
    Value c = cond->eval(in);
    if (c.asBool()) return thenExpr->eval(in);
    return elseExpr->eval(in);
}

Value CommaExpr::eval(Interpreter& in) {
    left->eval(in);
    return right->eval(in);
}

Value AssignExpr::eval(Interpreter& in) {
    Value r = value->eval(in);
    Value* slot = target->lvalue(in);
    Value rhs;
    if (op == "=") {
        rhs = r;
    } else {
        Value cur = *slot;
        std::string bop = op.substr(0, op.size() - 1);
        auto tmpLeft = std::make_shared<LiteralExpr>(cur);
        auto tmpRight = std::make_shared<LiteralExpr>(r);
        BinaryExpr bin(bop, tmpLeft, tmpRight);
        rhs = bin.eval(in);
    }
    std::string declaredType;
    switch (slot->type) {
        case Value::Type::STRING: declaredType = "string"; break;
        case Value::Type::FLOAT: declaredType = "float"; break;
        case Value::Type::BOOL: declaredType = "bool"; break;
        case Value::Type::CHAR: declaredType = "char"; break;
        case Value::Type::INT: declaredType = "int"; break;
        default: break;
    }
    *slot = DeclStmt::coerce(declaredType, rhs);
    return *slot;
}

Value CallExpr::eval(Interpreter& in) {
    auto it = in.functions.find(name);
    if (it == in.functions.end()) throw RuntimeError("Undefined function : '" + name + "'");
    auto def = it->second;
    if (args.size() != def->params.size()) throw RuntimeError("Argument count mismatch for function '" + name + "'");
    std::vector<Value> vals(args.size());
    std::vector<Value*> refs(args.size(), nullptr);
    for (size_t k = 0; k < args.size(); ++k) {
        if (def->params[k].byRef) refs[k] = args[k]->lvalue(in);
        else vals[k] = args[k]->eval(in);
    }
    return in.callFunction(name, vals, refs);
}

Value* IndexExpr::lvalue(Interpreter& in) {
    Value* basePtr = base->lvalue(in);
    Value idxVal = index->eval(in);
    long long idx = idxVal.asInt();
    if (basePtr->type == Value::Type::ARRAY) {
        if (!basePtr->arr || idx < 0 || idx >= static_cast<long long>(basePtr->arr->size()))
            throw RuntimeError("Array index out of bounds");
        return &(*basePtr->arr)[static_cast<size_t>(idx)];
    }
    throw RuntimeError("Indexing non-array");
}

Value IndexExpr::eval(Interpreter& in) {
    Value baseVal = base->eval(in);
    Value idxVal = index->eval(in);
    long long idx = idxVal.asInt();
    if (baseVal.type == Value::Type::ARRAY) {
        if (!baseVal.arr || idx < 0 || idx >= static_cast<long long>(baseVal.arr->size()))
            throw RuntimeError("Array index out of bounds");
        return (*baseVal.arr)[static_cast<size_t>(idx)];
    }
    if (baseVal.type == Value::Type::STRING) {
        if (idx < 0 || idx >= static_cast<long long>(baseVal.s.size()))
            throw RuntimeError("String index out of bounds");
        return Value::makeChar(baseVal.s[static_cast<size_t>(idx)]);
    }
    throw RuntimeError("Indexing non-array");
}

Value PostfixExpr::eval(Interpreter& in) {
    Value* p = target->lvalue(in);
    Value old = *p;
    Value nv;
    if (old.type == Value::Type::FLOAT) nv = Value::makeFloat(old.d + (op == "++" ? 1.0 : -1.0));
    else nv = Value::makeInt(old.asInt() + (op == "++" ? 1 : -1));
    *p = DeclStmt::coerce(old.type == Value::Type::FLOAT ? "float" : "int", nv);
    return old;
}

Value DeclStmt::defaultValue(const std::string& typeName) {
    if (typeName == "int") return Value::makeInt(0);
    if (typeName == "float") return Value::makeFloat(0.0);
    if (typeName == "bool") return Value::makeBool(false);
    if (typeName == "string") return Value::makeString("");
    if (typeName == "char") return Value::makeChar('\0');
    return Value::makeInt(0);
}

Value DeclStmt::coerce(const std::string& typeName, const Value& v) {
    if (typeName.empty()) return v;
    if (typeName == "int") return Value::makeInt(static_cast<long long>(v.asDouble()));
    if (typeName == "float") return Value::makeFloat(v.asDouble());
    if (typeName == "bool") return Value::makeBool(v.asBool());
    if (typeName == "string") {
        if (v.type == Value::Type::STRING) return v;
        if (v.type == Value::Type::CHAR) return Value::makeString(std::string(1, v.c));
        return Value::makeString(v.toString());
    }
    if (typeName == "char") {
        if (v.type == Value::Type::CHAR) return v;
        if (v.type == Value::Type::STRING) return Value::makeChar(v.s.empty() ? '\0' : v.s[0]);
        return Value::makeChar(static_cast<char>(v.asInt()));
    }
    return v;
}

void DeclStmt::exec(Interpreter& in, bool topLevel) {
    for (const auto& d : decls) {
        Value val;
        if (!d.dims.empty()) {
            std::vector<int> dims;
            for (const auto& de : d.dims) {
                Value dv = de->eval(in);
                dims.push_back(static_cast<int>(dv.asInt()));
            }
            val = in.makeArrayValue(typeName, dims, 0);
        } else if (d.init) {
            val = coerce(typeName, d.init->eval(in));
        } else {
            val = defaultValue(typeName);
        }
        bool already = topLevel && in.global->vars.find(d.name) != in.global->vars.end();
        in.current->define(d.name, typeName, val);
        if (topLevel) {
            if (already) std::cout << "New definition of " << d.name << " entered ...\n";
            else in.emitDefinition(d.name);
        }
    }
}

void ExprStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    expr->eval(in);
}

void BlockStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    auto sc = std::make_shared<Scope>(in.current);
    Interpreter::ScopeGuard guard(in, sc);
    for (const auto& s : stmts) {
        if (s) s->exec(in, false);
    }
}

void IfStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    Value c = cond->eval(in);
    if (c.asBool()) {
        if (thenStmt) thenStmt->exec(in, false);
    } else if (elseStmt) {
        elseStmt->exec(in, false);
    }
}

void WhileStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    while (cond->eval(in).asBool()) {
        try {
            body->exec(in, false);
        } catch (const BreakSignal&) {
            break;
        } catch (const ContinueSignal&) {
            continue;
        }
    }
}

void ForStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    auto sc = std::make_shared<Scope>(in.current);
    Interpreter::ScopeGuard guard(in, sc);
    if (initStmt) initStmt->exec(in, false);
    while (true) {
        if (cond && !cond->eval(in).asBool()) break;
        try {
            body->exec(in, false);
        } catch (const BreakSignal&) {
            break;
        } catch (const ContinueSignal&) {
        }
        if (step) step->eval(in);
    }
}

void DoWhileStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    do {
        try {
            body->exec(in, false);
        } catch (const BreakSignal&) {
            break;
        } catch (const ContinueSignal&) {
        }
    } while (cond->eval(in).asBool());
}

void ReturnStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    Value v = expr ? expr->eval(in) : Value::makeVoid();
    throw ReturnSignal{v};
}

void FunctionDeclStmt::exec(Interpreter& in, bool topLevel) {
    (void)topLevel;
    in.functions[def->name] = def;
    std::cout << "Definition of " << def->name << "() entered ...\n";
}

class Parser {
    std::deque<Token> buf;
    Lexer lexer;
    int lastConsumedLine = 0;
    std::vector<std::unordered_map<std::string, bool>> scopes;
    std::unordered_map<std::string, bool> functionNames;

    Token rawNext() { return lexer.next(); }
    [[noreturn]] void errorUnexpected(const Token& t) {
        throw ParseError("unexpected token '" + t.text + "'", t.text, t.line);
    }
    [[noreturn]] void errorUndefined(const Token& t) {
        throw ParseError("undefined identifier '" + t.text + "'", t.text, t.line);
    }
    void pushScope() { scopes.emplace_back(); }
    void popScope() { if (scopes.size() > 1) scopes.pop_back(); }
    void declareName(const std::string& n) { if (!scopes.empty()) scopes.back()[n] = true; }
    bool isDeclared(const std::string& n) const {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            if (it->find(n) != it->end()) return true;
        }
        return false;
    }
    bool isFunctionKnown(const std::string& n) const {
        if (functionNames.find(n) != functionNames.end()) return true;
        return n == "ListAllVariables" || n == "ListVariable" || n == "Done";
    }
public:
    using SymMap = std::unordered_map<std::string, bool>;
    explicit Parser(const std::string& src) : lexer(src) {
        scopes.emplace_back();
        scopes[0]["cout"] = true;
        scopes[0]["endl"] = true;
        scopes[0]["cin"] = true;
        buf.push_back(rawNext());
    }

    Token peek(int k = 0) {
        while (static_cast<int>(buf.size()) <= k) buf.push_back(rawNext());
        return buf[k];
    }
    Token consume() {
        Token t = peek(0);
        lastConsumedLine = t.line;
        if (!buf.empty()) buf.pop_front();
        return t;
    }
    bool acceptSym(const std::string& s) {
        Token t = peek();
        if (t.kind == Token::Kind::SYM && t.text == s) { consume(); return true; }
        return false;
    }
    bool acceptIdent(const std::string& s) {
        Token t = peek();
        if (t.kind == Token::Kind::IDENT && t.text == s) { consume(); return true; }
        return false;
    }
    Token expectSym(const std::string& s) {
        Token t = peek();
        if (t.kind != Token::Kind::SYM || t.text != s) {
            errorUnexpected(t);
        }
        return consume();
    }
    Token expectIdent() {
        Token t = peek();
        if (t.kind != Token::Kind::IDENT) {
            errorUnexpected(t);
        }
        return consume();
    }
    SymMap snapshotGlobal() const { return scopes.empty() ? SymMap{} : scopes[0]; }
    std::unordered_map<std::string, bool> snapshotFunctions() const { return functionNames; }
    void restoreStatic(const SymMap& globalMap, const std::unordered_map<std::string, bool>& funcs) {
        scopes.clear();
        scopes.push_back(globalMap);
        functionNames = funcs;
    }
    void recover(int errLine) {
        lexer.discardRestOfLine(errLine);
        while (!buf.empty() && buf.front().line <= errLine) buf.pop_front();
        scopes.resize(1);
    }
    int lastLine() const { return lastConsumedLine; }
    static bool isTypeName(const std::string& s) {
        return s == "int" || s == "float" || s == "bool" || s == "string" || s == "char" || s == "void";
    }
    static bool isReservedWord(const std::string& s) {
        return isTypeName(s) || s == "if" || s == "else" || s == "while" || s == "for" ||
               s == "do" || s == "return" || s == "break" || s == "continue" ||
               s == "switch" || s == "case" || s == "default" || s == "struct";
    }
    bool atEnd() {
        return peek().kind == Token::Kind::END;
    }

    std::shared_ptr<Expr> parsePrimary() {
        Token t = peek();
        if (t.kind == Token::Kind::INT_LIT) { consume(); return std::make_shared<LiteralExpr>(Value::makeInt(t.ival)); }
        if (t.kind == Token::Kind::FLOAT_LIT) { consume(); return std::make_shared<LiteralExpr>(Value::makeFloat(t.dval)); }
        if (t.kind == Token::Kind::STRING_LIT) { consume(); return std::make_shared<LiteralExpr>(Value::makeString(t.sval)); }
        if (t.kind == Token::Kind::CHAR_LIT) { consume(); return std::make_shared<LiteralExpr>(Value::makeChar(t.cval)); }
        if (t.kind == Token::Kind::IDENT) {
            if (isReservedWord(t.text)) errorUnexpected(t);
            consume();
            if (t.text == "true") return std::make_shared<LiteralExpr>(Value::makeBool(true));
            if (t.text == "false") return std::make_shared<LiteralExpr>(Value::makeBool(false));
            if (acceptSym("(")) {
                if (!isFunctionKnown(t.text)) errorUndefined(t);
                std::vector<std::shared_ptr<Expr>> args;
                if (!acceptSym(")")) {
                    while (true) {
                        args.push_back(parseAssign());
                        if (acceptSym(",")) continue;
                        expectSym(")");
                        break;
                    }
                }
                auto call = std::make_shared<CallExpr>(t.text, std::move(args));
                return parsePostfixTail(call);
            }
            if (!isDeclared(t.text)) errorUndefined(t);
            auto v = std::make_shared<VarExpr>(t.text);
            return parsePostfixTail(v);
        }
        if (t.kind == Token::Kind::SYM && t.text == "(") {
            consume();
            auto e = parseExpression();
            expectSym(")");
            return parsePostfixTail(e);
        }
        errorUnexpected(t);
    }

    std::shared_ptr<Expr> parsePostfixTail(std::shared_ptr<Expr> e) {
        while (true) {
            if (acceptSym("[")) {
                auto idx = parseExpression();
                expectSym("]");
                e = std::make_shared<IndexExpr>(e, idx);
            } else if (acceptSym("++")) {
                e = std::make_shared<PostfixExpr>("++", e);
            } else if (acceptSym("--")) {
                e = std::make_shared<PostfixExpr>("--", e);
            } else {
                break;
            }
        }
        return e;
    }

    std::shared_ptr<Expr> parseUnary() {
        Token t = peek();
        if (t.kind == Token::Kind::SYM && (t.text == "+" || t.text == "-" || t.text == "!" || t.text == "++" || t.text == "--")) {
            consume();
            return std::make_shared<UnaryExpr>(t.text, parseUnary());
        }
        return parsePrimary();
    }

    std::shared_ptr<Expr> parseMul() {
        auto e = parseUnary();
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::SYM && (t.text == "*" || t.text == "/" || t.text == "%")) {
                consume();
                e = std::make_shared<BinaryExpr>(t.text, e, parseUnary());
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parseAdd() {
        auto e = parseMul();
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::SYM && (t.text == "+" || t.text == "-")) {
                consume();
                e = std::make_shared<BinaryExpr>(t.text, e, parseMul());
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parseShift() {
        auto e = parseAdd();
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::SYM && (t.text == "<<" || t.text == ">>")) {
                consume();
                e = std::make_shared<BinaryExpr>(t.text, e, parseAdd());
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parseRel() {
        auto e = parseShift();
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::SYM && (t.text == "<" || t.text == "<=" || t.text == ">" || t.text == ">=")) {
                consume();
                e = std::make_shared<BinaryExpr>(t.text, e, parseShift());
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parseEq() {
        auto e = parseRel();
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::SYM && (t.text == "==" || t.text == "!=")) {
                consume();
                e = std::make_shared<BinaryExpr>(t.text, e, parseRel());
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parseAnd() {
        auto e = parseEq();
        while (acceptSym("&&")) e = std::make_shared<BinaryExpr>("&&", e, parseEq());
        return e;
    }
    std::shared_ptr<Expr> parseOr() {
        auto e = parseAnd();
        while (acceptSym("||")) e = std::make_shared<BinaryExpr>("||", e, parseAnd());
        return e;
    }
    std::shared_ptr<Expr> parseExpression() {
        auto e = parseAssign();
        while (acceptSym(",")) {
            e = std::make_shared<CommaExpr>(e, parseAssign());
        }
        return e;
    }
    std::shared_ptr<Expr> parseTernary() {
        auto e = parseOr();
        if (acceptSym("?")) {
            auto thenE = parseExpression();
            expectSym(":");
            auto elseE = parseAssign();
            return std::make_shared<ConditionalExpr>(e, thenE, elseE);
        }
        return e;
    }
    std::shared_ptr<Expr> parseAssign() {
        auto e = parseTernary();
        Token t = peek();
        if (t.kind == Token::Kind::SYM && (t.text == "=" || t.text == "+=" || t.text == "-=" ||
            t.text == "*=" || t.text == "/=" || t.text == "%=")) {
            consume();
            auto rhs = parseAssign();
            return std::make_shared<AssignExpr>(t.text, e, rhs);
        }
        return e;
    }

    std::vector<std::shared_ptr<Expr>> parseDims() {
        std::vector<std::shared_ptr<Expr>> dims;
        while (acceptSym("[")) {
            if (acceptSym("]")) {
                dims.push_back(std::make_shared<LiteralExpr>(Value::makeInt(0)));
            } else {
                dims.push_back(parseAssign());
                expectSym("]");
            }
        }
        return dims;
    }

    std::shared_ptr<Stmt> parseBlock() {
        expectSym("{");
        pushScope();
        std::vector<std::shared_ptr<Stmt>> stmts;
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::END) break;
            if (t.kind == Token::Kind::SYM && t.text == "}") { consume(); break; }
            if (t.kind == Token::Kind::SYM && t.text == ";") { consume(); continue; }
            auto st = parseStatement();
            if (st) stmts.push_back(st);
        }
        popScope();
        return std::make_shared<BlockStmt>(std::move(stmts));
    }

    std::shared_ptr<Stmt> parseStatement() {
        Token t = peek();
        if (t.kind == Token::Kind::SYM && t.text == "{") return parseBlock();
        if (t.kind == Token::Kind::SYM && t.text == ";") { consume(); return nullptr; }
        if (t.kind == Token::Kind::IDENT) {
            if (t.text == "if") {
                consume();
                expectSym("(");
                auto cond = parseExpression();
                expectSym(")");
                auto thenS = parseStatement();
                std::shared_ptr<Stmt> elseS;
                if (acceptIdent("else")) elseS = parseStatement();
                return std::make_shared<IfStmt>(cond, thenS, elseS);
            }
            if (t.text == "while") {
                consume();
                expectSym("(");
                auto cond = parseExpression();
                expectSym(")");
                auto body = parseStatement();
                return std::make_shared<WhileStmt>(cond, body);
            }
            if (t.text == "do") {
                consume();
                auto body = parseStatement();
                if (!acceptIdent("while")) errorUnexpected(peek());
                expectSym("(");
                auto cond = parseExpression();
                expectSym(")");
                expectSym(";");
                return std::make_shared<DoWhileStmt>(body, cond);
            }
            if (t.text == "for") {
                consume();
                expectSym("(");
                pushScope();
                std::shared_ptr<Stmt> init;
                if (acceptSym(";")) {
                    init = nullptr;
                } else if (peek().kind == Token::Kind::IDENT && isTypeName(peek().text)) {
                    std::string ty = consume().text;
                    std::vector<DeclStmt::Declarator> ds;
                    while (true) {
                        Token nm = expectIdent();
                        DeclStmt::Declarator d;
                        d.name = nm.text;
                        d.dims = parseDims();
                        declareName(d.name);
                        if (acceptSym("=")) d.init = parseAssign();
                        ds.push_back(d);
                        if (acceptSym(",")) continue;
                        break;
                    }
                    expectSym(";");
                    init = std::make_shared<DeclStmt>(ty, std::move(ds));
                } else {
                    auto e = parseExpression();
                    expectSym(";");
                    init = std::make_shared<ExprStmt>(e);
                }
                std::shared_ptr<Expr> cond;
                if (!acceptSym(";")) { cond = parseExpression(); expectSym(";"); }
                std::shared_ptr<Expr> step;
                if (!acceptSym(")")) { step = parseExpression(); expectSym(")"); }
                auto body = parseStatement();
                popScope();
                return std::make_shared<ForStmt>(init, cond, step, body);
            }
            if (t.text == "return") {
                consume();
                if (acceptSym(";")) return std::make_shared<ReturnStmt>(nullptr);
                auto e = parseExpression();
                expectSym(";");
                return std::make_shared<ReturnStmt>(e);
            }
            if (t.text == "break") {
                consume();
                expectSym(";");
                return std::make_shared<BreakStmt>();
            }
            if (t.text == "continue") {
                consume();
                expectSym(";");
                return std::make_shared<ContinueStmt>();
            }
            if (t.text == "Done" && peek(1).kind == Token::Kind::SYM && peek(1).text == "(" &&
                peek(2).kind == Token::Kind::SYM && peek(2).text == ")" &&
                peek(3).kind == Token::Kind::SYM && peek(3).text == ";") {
                consume(); consume(); consume(); consume();
                return std::make_shared<ExitStmt>();
            }
            if (isTypeName(t.text)) {
                std::string ty = consume().text;
                std::vector<DeclStmt::Declarator> ds;
                while (true) {
                    Token nm = expectIdent();
                    DeclStmt::Declarator d;
                    d.name = nm.text;
                    d.dims = parseDims();
                    declareName(d.name);
                    if (acceptSym("=")) d.init = parseAssign();
                    ds.push_back(d);
                    if (acceptSym(",")) continue;
                    break;
                }
                expectSym(";");
                return std::make_shared<DeclStmt>(ty, std::move(ds));
            }
        }
        auto e = parseExpression();
        expectSym(";");
        return std::make_shared<ExprStmt>(e);
    }

    std::shared_ptr<Stmt> parseFunctionDecl(const std::string& retType, const std::string& name) {
        auto def = std::make_shared<FunctionDef>();
        def->returnType = retType;
        def->name = name;
        functionNames[name] = true;
        pushScope();
        expectSym("(");
        if (!acceptSym(")")) {
            while (true) {
                Token ty = peek();
                if (ty.kind != Token::Kind::IDENT || !isTypeName(ty.text))
                    errorUnexpected(ty);
                consume();
                ParamInfo pi;
                pi.type = ty.text;
                pi.byRef = acceptSym("&");
                Token pn = expectIdent();
                pi.name = pn.text;
                declareName(pn.text);
                if (acceptSym("[")) {
                    pi.isArray = true;
                    if (!acceptSym("]")) {
                        parseExpression();
                        expectSym("]");
                    }
                }
                def->params.push_back(pi);
                if (acceptSym(",")) continue;
                expectSym(")");
                break;
            }
        }
        expectSym("{");
        while (true) {
            Token t = peek();
            if (t.kind == Token::Kind::END) break;
            if (t.kind == Token::Kind::SYM && t.text == "}") { consume(); break; }
            if (t.kind == Token::Kind::SYM && t.text == ";") { consume(); continue; }
            auto st = parseStatement();
            if (st) def->body.push_back(st);
        }
        popScope();
        return std::make_shared<FunctionDeclStmt>(def);
    }

    std::shared_ptr<Stmt> parseTopLevel() {
        Token t = peek();
        if (t.kind == Token::Kind::END) return nullptr;
        if (t.kind == Token::Kind::SYM && t.text == ";") { consume(); return nullptr; }
        if (t.kind == Token::Kind::IDENT && isTypeName(t.text)) {
            Token t1 = peek(1);
            if (t1.kind == Token::Kind::IDENT) {
                Token t2 = peek(2);
                if (t2.kind == Token::Kind::SYM && t2.text == "(") {
                    std::string ty = consume().text;
                    Token nm = expectIdent();
                    return parseFunctionDecl(ty, nm.text);
                }
            }
        }
        return parseStatement();
    }
};

void runInterpreter() {
    std::string firstLine;
    if (!std::getline(std::cin, firstLine)) return;
    std::ostringstream ss;
    ss << std::cin.rdbuf();
    std::string source = ss.str();
    std::cout << "Our-C running ...\n";
    Parser parser(source);
    Interpreter interp;
    int lastEndLine = 0;
    while (true) {
        if (parser.atEnd()) break;
        std::cout << "> ";
        Parser::SymMap savedGlobal = parser.snapshotGlobal();
        std::unordered_map<std::string, bool> savedFns = parser.snapshotFunctions();
        std::shared_ptr<Stmt> stmt;
        try {
            stmt = parser.parseTopLevel();
        } catch (const LexError& e) {
            std::cout << e.what() << "\n";
            break;
        } catch (const ParseError& e) {
            int rel = e.line - lastEndLine;
            if (rel < 1) rel = 1;
            std::cout << "Line " << rel << " : " << e.what() << "\n";
            parser.recover(e.line);
            parser.restoreStatic(savedGlobal, savedFns);
            lastEndLine = e.line;
            continue;
        }
        if (!stmt) {
            std::cout << "Statement executed ...\n";
            lastEndLine = parser.lastLine();
            continue;
        }
        if (std::dynamic_pointer_cast<ExitStmt>(stmt)) {
            std::cout << "Our-C exited ...\n";
            return;
        }
        try {
            bool isDecl = dynamic_cast<DeclStmt*>(stmt.get()) != nullptr;
            bool isFunc = dynamic_cast<FunctionDeclStmt*>(stmt.get()) != nullptr;
            stmt->exec(interp, true);
            if (!isDecl && !isFunc) {
                std::cout << "Statement executed ...\n";
            }
        } catch (const RuntimeError& e) {
            std::cout << e.what() << "\n";
        } catch (const ReturnSignal&) {
        } catch (const BreakSignal&) {
        } catch (const ContinueSignal&) {
        }
        lastEndLine = parser.lastLine();
    }
}

/* ---------------- Project 1 calculator ---------------- */

class CalcEnv {
public:
    std::unordered_map<std::string, Value> vars;
};

class CalcExpr {
public:
    virtual ~CalcExpr() = default;
    virtual Value eval(CalcEnv& env) = 0;
};

class CalcLiteral : public CalcExpr {
    Value v;
public:
    explicit CalcLiteral(const Value& val) : v(val) {}
    Value eval(CalcEnv&) override { return v; }
};

class CalcUnary : public CalcExpr {
    std::string op;
    std::shared_ptr<CalcExpr> e;
public:
    CalcUnary(const std::string& o, std::shared_ptr<CalcExpr> x) : op(o), e(std::move(x)) {}
    Value eval(CalcEnv& env) override {
        Value v = e->eval(env);
        if (op == "-") {
            if (v.type == Value::Type::FLOAT) return Value::makeFloat32(-static_cast<float>(v.d));
            if (v.type == Value::Type::CHAR) return Value::makeInt(-v.asInt());
            if (v.type == Value::Type::BOOL) return Value::makeInt(-v.asInt());
            return Value::makeInt(-v.i);
        }
        if (op == "+") return v;
        if (op == "!") return Value::makeBool(!v.asBool());
        throw RuntimeError("Invalid operator");
    }
};

class CalcBinary : public CalcExpr {
    std::string op;
    std::shared_ptr<CalcExpr> l, r;
public:
    CalcBinary(const std::string& o, std::shared_ptr<CalcExpr> a, std::shared_ptr<CalcExpr> b)
        : op(o), l(std::move(a)), r(std::move(b)) {}
    Value eval(CalcEnv& env) override {
        if (op == "&&") {
            Value lv = l->eval(env);
            if (!lv.asBool()) return Value::makeBool(false);
            return Value::makeBool(r->eval(env).asBool());
        }
        if (op == "||") {
            Value lv = l->eval(env);
            if (lv.asBool()) return Value::makeBool(true);
            return Value::makeBool(r->eval(env).asBool());
        }
        Value lv = l->eval(env);
        Value rv = r->eval(env);
        if (op == "+") {
            if (lv.type == Value::Type::STRING || rv.type == Value::Type::STRING) {
                return Value::makeString(lv.toString() + rv.toString());
            }
            if (lv.type == Value::Type::FLOAT || rv.type == Value::Type::FLOAT)
                return Value::makeFloat32(static_cast<float>(lv.asDouble()) + static_cast<float>(rv.asDouble()));
            if (lv.type == Value::Type::CHAR && rv.type == Value::Type::CHAR) {
                return Value::makeString(std::string(1, lv.c) + std::string(1, rv.c));
            }
            return Value::makeInt(lv.asInt() + rv.asInt());
        }
        if (op == "-") {
            if (lv.type == Value::Type::FLOAT || rv.type == Value::Type::FLOAT)
                return Value::makeFloat32(static_cast<float>(lv.asDouble()) - static_cast<float>(rv.asDouble()));
            return Value::makeInt(lv.asInt() - rv.asInt());
        }
        if (op == "*") {
            if (lv.type == Value::Type::FLOAT || rv.type == Value::Type::FLOAT)
                return Value::makeFloat32(static_cast<float>(lv.asDouble()) * static_cast<float>(rv.asDouble()));
            return Value::makeInt(lv.asInt() * rv.asInt());
        }
        if (op == "/") {
            if (lv.type == Value::Type::FLOAT || rv.type == Value::Type::FLOAT) {
                double d = rv.asDouble();
                if (d == 0.0) throw RuntimeError("Division by zero");
                return Value::makeFloat32(static_cast<float>(lv.asDouble()) / static_cast<float>(d));
            }
            long long d = rv.asInt();
            if (d == 0) throw RuntimeError("Division by zero");
            return Value::makeInt(lv.asInt() / d);
        }
        if (op == "%") {
            if (lv.type == Value::Type::FLOAT || rv.type == Value::Type::FLOAT) {
                double d = rv.asDouble();
                if (d == 0.0) throw RuntimeError("Division by zero");
                return Value::makeFloat(std::fmod(lv.asDouble(), d));
            }
            long long d = rv.asInt();
            if (d == 0) throw RuntimeError("Division by zero");
            return Value::makeInt(lv.asInt() % d);
        }
        if (op == "<" || op == "<=" || op == ">" || op == ">=") {
            if (lv.type == Value::Type::STRING && rv.type == Value::Type::STRING) {
                bool res = false;
                if (op == "<") res = lv.s < rv.s;
                else if (op == "<=") res = lv.s <= rv.s;
                else if (op == ">") res = lv.s > rv.s;
                else res = lv.s >= rv.s;
                return Value::makeBool(res);
            }
            double a = lv.asDouble(), b = rv.asDouble();
            bool res = false;
            if (op == "<") res = a < b;
            else if (op == "<=") res = a <= b;
            else if (op == ">") res = a > b;
            else res = a >= b;
            return Value::makeBool(res);
        }
        if (op == "==" || op == "!=") {
            bool eq = false;
            if (lv.type == Value::Type::STRING || rv.type == Value::Type::STRING) {
                eq = (lv.type == Value::Type::STRING && rv.type == Value::Type::STRING) ? lv.s == rv.s : false;
            } else if (lv.type == Value::Type::BOOL && rv.type == Value::Type::BOOL) {
                eq = lv.b == rv.b;
            } else {
                eq = lv.asDouble() == rv.asDouble();
            }
            return Value::makeBool(op == "==" ? eq : !eq);
        }
        throw RuntimeError("Invalid operator");
    }
};

class CalculatorRepl {
    static bool startsWithQuit(const std::string& line) {
        if (line.size() < 4 || line.compare(0, 4, "quit") != 0) return false;
        if (line.size() > 4) {
            unsigned char nx = static_cast<unsigned char>(line[4]);
            if (std::isalnum(nx) || nx == '_') return false;
        }
        return true;
    }
    static std::string stripBlockComments(const std::string& line, bool& inBlock) {
        std::string out = line;
        size_t i = 0;
        bool inString = false;
        char quoteChar = 0;
        bool skipLine = false;
        while (i < out.size()) {
            if (skipLine) break;
            if (inBlock) {
                if (i + 1 < out.size() && out[i] == '*' && out[i + 1] == '/') {
                    out[i] = ' ';
                    out[i + 1] = ' ';
                    i += 2;
                    inBlock = false;
                } else {
                    if (out[i] != '\t') out[i] = ' ';
                    ++i;
                }
                continue;
            }
            if (inString) {
                if (out[i] == '\\' && i + 1 < out.size()) { i += 2; continue; }
                if (out[i] == quoteChar) inString = false;
                ++i;
                continue;
            }
            if (out[i] == '"' || out[i] == '\'') {
                inString = true;
                quoteChar = out[i];
                ++i;
                continue;
            }
            if (out[i] == '/' && i + 1 < out.size() && out[i + 1] == '/') {
                skipLine = true;
                break;
            }
            if (out[i] == '/' && i + 1 < out.size() && out[i + 1] == '*') {
                out[i] = ' ';
                out[i + 1] = ' ';
                i += 2;
                inBlock = true;
                continue;
            }
            ++i;
        }
        return out;
    }
    static std::string formatValue(const Value& v) {
        switch (v.type) {
            case Value::Type::INT: return std::to_string(v.i);
            case Value::Type::FLOAT: return Value::formatFloat(v.d);
            case Value::Type::BOOL: return v.b ? "true" : "false";
            case Value::Type::CHAR: return std::string(1, v.c);
            default: return v.toString();
        }
    }

    class NeedMore {};

    class ExprParser {
        std::vector<Token> tokens;
        size_t idx = 0;
        Token peek(int k = 0) {
            if (idx + k >= tokens.size()) return Token{};
            return tokens[idx + k];
        }
        Token consume() { return tokens[idx++]; }
        bool isSym(const Token& t, const std::string& s) const {
            return t.kind == Token::Kind::SYM && t.text == s;
        }
        [[noreturn]] void unexpected(const Token& t) {
            if (t.kind == Token::Kind::END) throw NeedMore();
            throw ParseError("Unexpected token : '" + t.text + "'", t.text);
        }
        class VarNode : public CalcExpr {
        public:
            std::string name;
            explicit VarNode(const std::string& n) : name(n) {}
            Value eval(CalcEnv& env) override {
                auto it = env.vars.find(name);
                if (it == env.vars.end()) throw RuntimeError("Undefined identifier : '" + name + "'");
                return it->second;
            }
        };
        class AssignNode : public CalcExpr {
            std::string name;
            std::shared_ptr<CalcExpr> rhs;
        public:
            AssignNode(const std::string& n, std::shared_ptr<CalcExpr> r) : name(n), rhs(std::move(r)) {}
            Value eval(CalcEnv& env) override {
                Value v = rhs->eval(env);
                env.vars[name] = v;
                return v;
            }
        };
    public:
        explicit ExprParser(std::vector<Token> t) : tokens(std::move(t)) {}
        std::shared_ptr<CalcExpr> parsePrimary() {
            Token t = peek();
            if (t.kind == Token::Kind::INT_LIT) { consume(); return std::make_shared<CalcLiteral>(Value::makeInt(t.ival)); }
            if (t.kind == Token::Kind::FLOAT_LIT) { consume(); return std::make_shared<CalcLiteral>(Value::makeFloat32(t.dval)); }
            if (t.kind == Token::Kind::STRING_LIT) { consume(); return std::make_shared<CalcLiteral>(Value::makeString(t.sval)); }
            if (t.kind == Token::Kind::CHAR_LIT) { consume(); return std::make_shared<CalcLiteral>(Value::makeChar(t.cval)); }
            if (t.kind == Token::Kind::IDENT) {
                consume();
                if (t.text == "true") return std::make_shared<CalcLiteral>(Value::makeBool(true));
                if (t.text == "false") return std::make_shared<CalcLiteral>(Value::makeBool(false));
                return std::make_shared<VarNode>(t.text);
            }
            if (isSym(t, "(")) {
                consume();
                auto e = parseAdd();
                if (!isSym(peek(), ")")) unexpected(peek());
                consume();
                return e;
            }
            unexpected(t);
        }
        std::shared_ptr<CalcExpr> parseUnary() {
            Token t = peek();
            if (isSym(t, "+") || isSym(t, "-") || isSym(t, "!")) {
                consume();
                return std::make_shared<CalcUnary>(t.text, parseUnary());
            }
            return parsePrimary();
        }
        std::shared_ptr<CalcExpr> parseMul() {
            auto e = parseUnary();
            while (isSym(peek(), "*") || isSym(peek(), "/") || isSym(peek(), "%")) {
                Token op = consume();
                e = std::make_shared<CalcBinary>(op.text, e, parseUnary());
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseAdd() {
            auto e = parseMul();
            while (isSym(peek(), "+") || isSym(peek(), "-")) {
                Token op = consume();
                e = std::make_shared<CalcBinary>(op.text, e, parseMul());
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseRel() {
            auto e = parseAdd();
            if (isSym(peek(), "<") || isSym(peek(), "<=") || isSym(peek(), ">") || isSym(peek(), ">=") ||
                isSym(peek(), "==") || isSym(peek(), "!=") || isSym(peek(), "=")) {
                Token op = consume();
                std::string oper = (op.text == "=") ? "==" : op.text;
                e = std::make_shared<CalcBinary>(oper, e, parseAdd());
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseEq() {
            return parseRel();
        }
        std::shared_ptr<CalcExpr> parseAnd() {
            auto e = parseEq();
            while (isSym(peek(), "&&")) {
                consume();
                e = std::make_shared<CalcBinary>("&&", e, parseEq());
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseOr() {
            auto e = parseAnd();
            while (isSym(peek(), "||")) {
                consume();
                e = std::make_shared<CalcBinary>("||", e, parseAnd());
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseAssign() {
            auto e = parseOr();
            if (isSym(peek(), ":=")) {
                Token opTok = peek();
                auto v = std::dynamic_pointer_cast<VarNode>(e);
                if (!v) unexpected(opTok);
                consume();
                auto rhs = parseOr();
                return std::make_shared<AssignNode>(v->name, rhs);
            }
            return e;
        }
        std::shared_ptr<CalcExpr> parseAll() {
            auto e = parseAssign();
            if (idx < tokens.size()) unexpected(peek());
            return e;
        }
    };

public:
    int run() {
        std::string first;
        if (!std::getline(std::cin, first)) return 0;
        std::cout << "Program starts...\n";
        std::cout << "> ";
        CalcEnv env;
        std::vector<Token> accumulated;
        std::string line;
        bool inBlockComment = false;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            line = stripBlockComments(line, inBlockComment);
            if (accumulated.empty() && startsWithQuit(line)) {
                std::cout << "Program exits...\n";
                return 0;
            }
            Lexer lexer(line, false);
            bool abortLine = false;
            int tokensOnLine = 0;
            while (!abortLine) {
                if (accumulated.empty() && lexer.atQuitCommand()) {
                    std::cout << "Program exits...\n";
                    return 0;
                }
                Token t;
                try {
                    t = lexer.next();
                } catch (const LexError& e) {
                    std::cout << e.what() << "\n";
                    accumulated.clear();
                    std::cout << "> ";
                    abortLine = true;
                    break;
                }
                if (t.kind == Token::Kind::END) break;
                if (t.kind == Token::Kind::SYM && t.text == ";") {
                    bool hadError = false;
                    bool runtimeErr = false;
                    try {
                        if (accumulated.empty()) {
                            throw ParseError("Unexpected token : ';'", ";");
                        }
                        ExprParser parser(accumulated);
                        auto e = parser.parseAll();
                        Value v = e->eval(env);
                        std::cout << formatValue(v) << "\n";
                    } catch (const NeedMore&) {
                        std::cout << "Unexpected token : ';'\n";
                        hadError = true;
                    } catch (const ParseError& e) {
                        std::cout << e.what() << "\n";
                        hadError = true;
                    } catch (const RuntimeError& e) {
                        std::cout << e.what() << "\n";
                        hadError = true;
                        runtimeErr = true;
                    }
                    accumulated.clear();
                    std::cout << "> ";
                    if (hadError) {
                        if (runtimeErr && tokensOnLine == 0) {
                            std::cout << "Unexpected token : ';'\n";
                            std::cout << "> ";
                        }
                        abortLine = true;
                        break;
                    }
                    continue;
                }
                ++tokensOnLine;
                accumulated.push_back(t);
                try {
                    ExprParser check(accumulated);
                    check.parseAll();
                } catch (const NeedMore&) {
                } catch (const ParseError& e) {
                    std::cout << e.what() << "\n";
                    accumulated.clear();
                    std::cout << "> ";
                    abortLine = true;
                    break;
                }
            }
        }
        return 0;
    }
};

/* ---------------- Project 2 static parser / executor ---------------- */

class P2Token {
public:
    enum class Kind { IDENT, INT_LIT, FLOAT_LIT, STRING_LIT, CHAR_LIT, SYM, END };
    Kind kind = Kind::END;
    std::string text;
    std::string sval;
    long long ival = 0;
    double dval = 0.0;
    char cval = 0;
    int line = 0;
};

class P2Error : public std::runtime_error {
public:
    P2Token token;
    P2Error(const std::string& msg, const P2Token& t) : std::runtime_error(msg), token(t) {}
};

class P2Lexer {
    std::istream& in;
    std::string line;
    size_t pos = 0;
    int lineNo = 0;
    bool eof = false;
    bool inBlockComment = false;

    bool readNextLine() {
        if (eof) return false;
        if (!std::getline(in, line)) {
            eof = true;
            line.clear();
            pos = 0;
            return false;
        }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ++lineNo;
        pos = 0;
        return true;
    }

    bool skipToContent() {
        while (true) {
            if (inBlockComment) {
                if (pos >= line.size()) {
                    if (!readNextLine()) return false;
                    continue;
                }
                size_t found = line.find("*/", pos);
                if (found == std::string::npos) {
                    pos = line.size();
                    continue;
                }
                pos = found + 2;
                inBlockComment = false;
                continue;
            }
            if (pos >= line.size()) {
                if (!readNextLine()) return false;
                continue;
            }
            unsigned char c = static_cast<unsigned char>(line[pos]);
            if (std::isspace(c)) { ++pos; continue; }
            if (line[pos] == '/' && pos + 1 < line.size() && line[pos + 1] == '/') {
                pos = line.size();
                continue;
            }
            if (line[pos] == '/' && pos + 1 < line.size() && line[pos + 1] == '*') {
                inBlockComment = true;
                pos += 2;
                continue;
            }
            return true;
        }
    }

    static char escapeChar(char c) {
        switch (c) {
            case 'n': return '\n';
            case 't': return '\t';
            case 'r': return '\r';
            case '0': return '\0';
            case '\\': return '\\';
            case '\'': return '\'';
            case '"': return '"';
            default: return c;
        }
    }
public:
    explicit P2Lexer(std::istream& stream) : in(stream) {}

    int currentLine() const { return lineNo; }

    void discardRestOfLine(int physLine) {
        if (lineNo == physLine && !eof) pos = line.size();
    }

    P2Token next() {
        P2Token t;
        if (!skipToContent()) {
            t.kind = P2Token::Kind::END;
            t.line = lineNo;
            return t;
        }
        t.line = lineNo;
        char c = line[pos];
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            size_t start = pos;
            while (pos < line.size() && (std::isalnum(static_cast<unsigned char>(line[pos])) || line[pos] == '_')) ++pos;
            t.kind = P2Token::Kind::IDENT;
            t.text = line.substr(start, pos - start);
            return t;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && pos + 1 < line.size() && std::isdigit(static_cast<unsigned char>(line[pos + 1])))) {
            size_t start = pos;
            bool isFloat = false;
            if (c == '.') {
                isFloat = true;
                ++pos;
                while (pos < line.size() && std::isdigit(static_cast<unsigned char>(line[pos]))) ++pos;
            } else {
                while (pos < line.size() && std::isdigit(static_cast<unsigned char>(line[pos]))) ++pos;
                if (pos < line.size() && line[pos] == '.') {
                    isFloat = true;
                    ++pos;
                    while (pos < line.size() && std::isdigit(static_cast<unsigned char>(line[pos]))) ++pos;
                }
            }
            t.text = line.substr(start, pos - start);
            if (isFloat) {
                t.kind = P2Token::Kind::FLOAT_LIT;
                t.dval = std::stod(t.text);
            } else {
                t.kind = P2Token::Kind::INT_LIT;
                t.ival = std::stoll(t.text);
            }
            return t;
        }
        if (c == '"') {
            size_t start = pos;
            ++pos;
            std::string val;
            bool closed = false;
            while (pos < line.size()) {
                char ch = line[pos++];
                if (ch == '"') { closed = true; break; }
                if (ch == '\\' && pos < line.size()) val.push_back(escapeChar(line[pos++]));
                else val.push_back(ch);
            }
            if (!closed) throw P2Error("unterminated string", t);
            t.kind = P2Token::Kind::STRING_LIT;
            t.sval = val;
            t.text = line.substr(start, pos - start);
            return t;
        }
        if (c == '\'') {
            size_t start = pos;
            ++pos;
            char val = 0;
            if (pos >= line.size()) throw P2Error("unterminated character constant", t);
            if (line[pos] == '\\' && pos + 1 < line.size()) {
                ++pos;
                val = escapeChar(line[pos++]);
            } else {
                val = line[pos++];
            }
            if (pos >= line.size() || line[pos] != '\'') throw P2Error("unterminated character constant", t);
            ++pos;
            t.kind = P2Token::Kind::CHAR_LIT;
            t.cval = val;
            t.text = line.substr(start, pos - start);
            return t;
        }
        static const std::vector<std::string> two = {
            "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--", ":="
        };
        if (pos + 1 < line.size()) {
            std::string s2 = line.substr(pos, 2);
            for (const auto& op : two) {
                if (s2 == op) {
                    pos += 2;
                    t.kind = P2Token::Kind::SYM;
                    t.text = s2;
                    return t;
                }
            }
        }
        static const std::string singles = "+-*/%=<>!(){}[];,.:?&|^~";
        if (singles.find(c) != std::string::npos) {
            ++pos;
            t.kind = P2Token::Kind::SYM;
            t.text = std::string(1, c);
            return t;
        }
        throw P2Error(std::string("unrecognized token with first char : '") + c + "'", t);
    }
};

class P2VarInfo {
public:
    std::string type;
    std::string name;
    std::vector<std::string> dims;
};

class P2Scope {
public:
    std::shared_ptr<P2Scope> parent;
    std::unordered_map<std::string, P2VarInfo> vars;
    explicit P2Scope(std::shared_ptr<P2Scope> p = nullptr) : parent(std::move(p)) {}
    P2VarInfo* find(const std::string& name) {
        auto it = vars.find(name);
        if (it != vars.end()) return &it->second;
        if (parent) return parent->find(name);
        return nullptr;
    }
};

class P2FunctionInfo {
public:
    std::string returnType;
    std::string name;
    std::vector<P2VarInfo> params;
};

class P2Parser {
    P2Lexer lexer;
    std::deque<P2Token> buf;
    std::shared_ptr<P2Scope> current;
    std::shared_ptr<P2Scope> global;
    int lastEndLine = 0;
    int lastConsumedLine = 0;
    bool sawDone = false;
    bool pendingListAll = false;
    std::vector<std::string> pendingListVars;
    std::vector<int> pendingOrder; // 0 = listAll, 1 = listVar
    std::vector<std::string> pendingOrderVars;
    std::unordered_map<std::string, P2FunctionInfo> functions;

    static bool isTypeName(const std::string& s) {
        return s == "int" || s == "float" || s == "bool" || s == "string" || s == "char" || s == "void";
    }
    static bool isReserved(const std::string& s) {
        return isTypeName(s) || s == "if" || s == "else" || s == "while" || s == "for" ||
               s == "do" || s == "return" || s == "break" || s == "continue" ||
               s == "switch" || s == "case" || s == "default" || s == "struct";
    }

    P2Token peek(int k = 0) {
        while (static_cast<int>(buf.size()) <= k) {
            buf.push_back(lexer.next());
        }
        return buf[k];
    }
    P2Token consume() {
        P2Token t = peek(0);
        lastConsumedLine = t.line;
        buf.pop_front();
        return t;
    }
    void unexpected(const P2Token& t) {
        throw P2Error("unexpected token : '" + t.text + "'", t);
    }
    bool isSym(const P2Token& t, const std::string& s) const {
        return t.kind == P2Token::Kind::SYM && t.text == s;
    }
    bool acceptSym(const std::string& s) {
        if (isSym(peek(), s)) { consume(); return true; }
        return false;
    }
    bool acceptIdent(const std::string& s) {
        P2Token t = peek();
        if (t.kind == P2Token::Kind::IDENT && t.text == s) { consume(); return true; }
        return false;
    }
    void expectSym(const std::string& s) {
        P2Token t = peek();
        if (!isSym(t, s)) unexpected(t);
        consume();
    }
    P2Token expectIdent() {
        P2Token t = peek();
        if (t.kind != P2Token::Kind::IDENT) unexpected(t);
        return consume();
    }
    void checkIdentifier(const P2Token& t) {
        const std::string& n = t.text;
        if (n == "cin" || n == "cout" || n == "endl") return;
        if (!current->find(n)) {
            throw P2Error("undefined identifier : '" + n + "'", t);
        }
    }

    void parseDimsForDecl(P2VarInfo& info) {
        while (acceptSym("[")) {
            std::string collected;
            int depth = 1;
            while (true) {
                P2Token t = peek();
                if (t.kind == P2Token::Kind::END) unexpected(t);
                if (isSym(t, "[")) { ++depth; collected += t.text; consume(); continue; }
                if (isSym(t, "]")) {
                    --depth;
                    if (depth == 0) { consume(); break; }
                    collected += t.text;
                    consume();
                    continue;
                }
                if (t.kind == P2Token::Kind::IDENT) {
                    checkIdentifier(t);
                    collected += t.text;
                    consume();
                    continue;
                }
                if (isSym(t, "+") || isSym(t, "-") || isSym(t, "*") || isSym(t, "/") || isSym(t, "%") ||
                    isSym(t, "(") || isSym(t, ")") || isSym(t, "=") || isSym(t, "<") || isSym(t, ">") ||
                    isSym(t, "!") || isSym(t, "&&") || isSym(t, "||") || isSym(t, "<=") || isSym(t, ">=") ||
                    isSym(t, "==") || isSym(t, "!=")) {
                    collected += t.text;
                    consume();
                    continue;
                }
                if (t.kind == P2Token::Kind::INT_LIT || t.kind == P2Token::Kind::FLOAT_LIT) {
                    collected += t.text;
                    consume();
                    continue;
                }
                unexpected(t);
            }
            info.dims.push_back(collected);
        }
    }

    void parseDeclaration(bool topLevel) {
        P2Token ty = consume();
        while (true) {
            P2Token nm = expectIdent();
            P2VarInfo info;
            info.type = ty.text;
            info.name = nm.text;
            parseDimsForDecl(info);
            if (acceptSym("=")) parseAssignment();
            bool already = topLevel && global->vars.find(nm.text) != global->vars.end();
            current->vars[nm.text] = info;
            if (topLevel) {
                if (already) std::cout << "New definition of " << nm.text << " entered ...\n";
                else std::cout << "Definition of " << nm.text << " entered ...\n";
            }
            if (acceptSym(",")) continue;
            break;
        }
        expectSym(";");
    }

    void noteAction(int kind, const std::string& varName) {
        pendingOrder.push_back(kind);
        pendingOrderVars.push_back(varName);
    }

    // expressions: only static validation and action collection
    void parsePrimary() {
        P2Token t = peek();
        if (t.kind == P2Token::Kind::INT_LIT || t.kind == P2Token::Kind::FLOAT_LIT ||
            t.kind == P2Token::Kind::STRING_LIT || t.kind == P2Token::Kind::CHAR_LIT) {
            consume();
            return;
        }
        if (t.kind == P2Token::Kind::IDENT) {
            if (isReserved(t.text)) unexpected(t);
            consume();
            if (t.text == "true" || t.text == "false") return;
            if (acceptSym("(")) {
                std::string firstString;
                bool hasStringArg = false;
                if (!acceptSym(")")) {
                    while (true) {
                        if ((t.text == "ListVariable" || t.text == "ListFunction") && peek().kind == P2Token::Kind::STRING_LIT && !hasStringArg) {
                            firstString = peek().sval;
                            hasStringArg = true;
                        }
                        parseAssignment();
                        if (acceptSym(",")) continue;
                        expectSym(")");
                        break;
                    }
                }
                if (t.text == "ListAllVariables") noteAction(0, "");
                else if (t.text == "ListVariable") noteAction(1, firstString);
                else if (t.text == "ListAllFunctions") noteAction(2, "");
                else if (t.text == "ListFunction") noteAction(3, firstString);
                else if (t.text == "Done") sawDone = true;
                else {
                    if (!functions.count(t.text) && !current->find(t.text) &&
                        t.text != "cin" && t.text != "cout" && t.text != "endl") {
                        throw P2Error("undefined identifier : '" + t.text + "'", t);
                    }
                }
                return;
            }
            checkIdentifier(t);
            return;
        }
        if (isSym(t, "(")) {
            consume();
            parseAssignment();
            expectSym(")");
            return;
        }
        unexpected(t);
    }

    void parsePostfix() {
        parsePrimary();
        while (true) {
            if (acceptSym("[")) {
                parseAssignment();
                expectSym("]");
            } else if (acceptSym("++") || acceptSym("--")) {
            } else break;
        }
    }

    void parseUnary() {
        P2Token t = peek();
        if (isSym(t, "+") || isSym(t, "-") || isSym(t, "!") || isSym(t, "~") ||
            isSym(t, "++") || isSym(t, "--")) {
            consume();
            parseUnary();
            return;
        }
        parsePostfix();
    }

    void parseMul() {
        parseUnary();
        while (true) {
            P2Token t = peek();
            if (isSym(t, "*") || isSym(t, "/") || isSym(t, "%")) { consume(); parseUnary(); }
            else break;
        }
    }
    void parseAdd() {
        parseMul();
        while (true) {
            P2Token t = peek();
            if (isSym(t, "+") || isSym(t, "-")) { consume(); parseMul(); }
            else break;
        }
    }
    void parseShift() {
        parseAdd();
        while (true) {
            P2Token t = peek();
            if (isSym(t, "<<") || isSym(t, ">>")) { consume(); parseAdd(); }
            else break;
        }
    }
    void parseRel() {
        parseShift();
        while (true) {
            P2Token t = peek();
            if (isSym(t, "<") || isSym(t, "<=") || isSym(t, ">") || isSym(t, ">=")) { consume(); parseShift(); }
            else break;
        }
    }
    void parseEq() {
        parseRel();
        while (true) {
            P2Token t = peek();
            if (isSym(t, "==") || isSym(t, "!=")) { consume(); parseRel(); }
            else break;
        }
    }
    void parseBitAnd() {
        parseEq();
        while (isSym(peek(), "&")) { consume(); parseEq(); }
    }
    void parseBitXor() {
        parseBitAnd();
        while (isSym(peek(), "^")) { consume(); parseBitAnd(); }
    }
    void parseBitOr() {
        parseBitXor();
        while (isSym(peek(), "|")) { consume(); parseBitXor(); }
    }
    void parseAnd() {
        parseBitOr();
        while (isSym(peek(), "&&")) { consume(); parseBitOr(); }
    }
    void parseOr() {
        parseAnd();
        while (isSym(peek(), "||")) { consume(); parseAnd(); }
    }
    void parseTernary() {
        parseOr();
        if (acceptSym("?")) {
            parseAssignment();
            expectSym(":");
            parseTernary();
        }
    }
    void parseAssignment() {
        parseTernary();
        P2Token t = peek();
        if (isSym(t, "=") || isSym(t, "+=") || isSym(t, "-=") || isSym(t, "*=") ||
            isSym(t, "/=") || isSym(t, "%=") || isSym(t, ":=")) {
            consume();
            parseAssignment();
        }
    }

    void parseFunctionDef() {
        P2Token ty = consume();
        P2Token nm = expectIdent();
        expectSym("(");
        std::vector<P2VarInfo> params;
        if (!acceptSym(")")) {
            if (peek().kind == P2Token::Kind::IDENT && peek().text == "void" &&
                peek(1).kind == P2Token::Kind::SYM && peek(1).text == ")") {
                consume();
                expectSym(")");
            } else {
                while (true) {
                    P2Token pty = expectIdent();
                    if (!isTypeName(pty.text)) unexpected(pty);
                    acceptSym("&");
                    P2VarInfo info;
                    info.type = pty.text;
                    if (peek().kind == P2Token::Kind::IDENT) {
                        info.name = consume().text;
                        parseDimsForDecl(info);
                    }
                    params.push_back(info);
                    if (acceptSym(",")) continue;
                    expectSym(")");
                    break;
                }
            }
        }
        bool already = functions.count(nm.text) != 0;
        P2FunctionInfo finfo;
        finfo.returnType = ty.text;
        finfo.name = nm.text;
        finfo.params = params;
        functions[nm.text] = finfo;
        if (already) std::cout << "New definition of " << nm.text << "() entered ...\n";
        else std::cout << "Definition of " << nm.text << "() entered ...\n";
        if (acceptSym(";")) return;
        expectSym("{");
        auto old = current;
        auto fnScope = std::make_shared<P2Scope>(global);
        for (const auto& p : params) {
            if (!p.name.empty()) fnScope->vars[p.name] = p;
        }
        current = fnScope;
        try {
            while (true) {
                P2Token p = peek();
                if (p.kind == P2Token::Kind::END) unexpected(p);
                if (isSym(p, "}")) { consume(); break; }
                if (isSym(p, ";")) { consume(); continue; }
                if (p.kind == P2Token::Kind::IDENT && isTypeName(p.text) &&
                    peek(1).kind == P2Token::Kind::IDENT &&
                    !(peek(2).kind == P2Token::Kind::SYM && peek(2).text == "(")) {
                    parseDeclaration(false);
                    continue;
                }
                parseStatementCore();
            }
        } catch (...) {
            current = old;
            throw;
        }
        current = old;
    }

    void parseStatementCore() {
        P2Token t = peek();
        if (isSym(t, "{")) {
            consume();
            auto sc = std::make_shared<P2Scope>(current);
            auto old = current;
            current = sc;
            try {
                while (true) {
                    P2Token p = peek();
                    if (p.kind == P2Token::Kind::END) unexpected(p);
                    if (isSym(p, "}")) { consume(); break; }
                    if (isSym(p, ";")) { consume(); continue; }
                    if (p.kind == P2Token::Kind::IDENT && isTypeName(p.text) &&
                        peek(1).kind == P2Token::Kind::IDENT) {
                        parseDeclaration(false);
                        continue;
                    }
                    parseStatementCore();
                }
            } catch (...) {
                current = old;
                throw;
            }
            current = old;
            return;
        }
        if (isSym(t, ";")) { consume(); return; }
        if (t.kind == P2Token::Kind::IDENT) {
            if (t.text == "if") {
                consume();
                expectSym("(");
                parseAssignment();
                expectSym(")");
                parseStatementCore();
                if (peek().kind == P2Token::Kind::IDENT && peek().text == "else") {
                    consume();
                    parseStatementCore();
                }
                return;
            }
            if (t.text == "while") {
                consume();
                expectSym("(");
                parseAssignment();
                expectSym(")");
                parseStatementCore();
                return;
            }
            if (t.text == "do") {
                consume();
                parseStatementCore();
                if (!acceptIdent("while")) unexpected(peek());
                expectSym("(");
                parseAssignment();
                expectSym(")");
                expectSym(";");
                return;
            }
            if (t.text == "for") {
                consume();
                expectSym("(");
                auto sc = std::make_shared<P2Scope>(current);
                auto old = current;
                current = sc;
                try {
                    if (!acceptSym(";")) {
                        if (isTypeName(peek().text) && peek(1).kind == P2Token::Kind::IDENT) {
                            P2Token ty = consume();
                            while (true) {
                                P2Token nm = expectIdent();
                                P2VarInfo info;
                                info.type = ty.text;
                                info.name = nm.text;
                                parseDimsForDecl(info);
                                if (acceptSym("=")) parseAssignment();
                                current->vars[nm.text] = info;
                                if (acceptSym(",")) continue;
                                break;
                            }
                            expectSym(";");
                        } else {
                            parseAssignment();
                            expectSym(";");
                        }
                    }
                    if (!acceptSym(";")) {
                        parseAssignment();
                        expectSym(";");
                    }
                    if (!acceptSym(")")) {
                        parseAssignment();
                        expectSym(")");
                    }
                    parseStatementCore();
                } catch (...) {
                    current = old;
                    throw;
                }
                current = old;
                return;
            }
            if (t.text == "switch") {
                consume();
                expectSym("(");
                parseAssignment();
                expectSym(")");
                expectSym("{");
                auto sc = std::make_shared<P2Scope>(current);
                auto old = current;
                current = sc;
                try {
                    while (true) {
                        P2Token p = peek();
                        if (p.kind == P2Token::Kind::END) unexpected(p);
                        if (isSym(p, "}")) { consume(); break; }
                        if (p.kind == P2Token::Kind::IDENT && (p.text == "case" || p.text == "default")) {
                            bool isDefault = (p.text == "default");
                            consume();
                            if (!isDefault) parseAssignment();
                            expectSym(":");
                            continue;
                        }
                        if (isSym(p, ";")) { consume(); continue; }
                        if (p.kind == P2Token::Kind::IDENT && isTypeName(p.text) &&
                            peek(1).kind == P2Token::Kind::IDENT) {
                            parseDeclaration(false);
                            continue;
                        }
                        parseStatementCore();
                    }
                } catch (...) {
                    current = old;
                    throw;
                }
                current = old;
                return;
            }
            if (t.text == "return") {
                consume();
                if (!acceptSym(";")) {
                    parseAssignment();
                    expectSym(";");
                }
                return;
            }
            if (t.text == "break" || t.text == "continue") {
                consume();
                expectSym(";");
                return;
            }
            if (isTypeName(t.text) && peek(1).kind == P2Token::Kind::IDENT) {
                parseDeclaration(false);
                return;
            }
            if (isReserved(t.text)) unexpected(t);
        }
        parseAssignment();
        expectSym(";");
    }

    void printListAll() const {
        std::vector<std::string> names;
        for (const auto& kv : global->vars) names.push_back(kv.first);
        std::sort(names.begin(), names.end());
        for (const auto& n : names) std::cout << n << "\n";
    }
    void printListVar(const std::string& name) const {
        auto it = global->vars.find(name);
        if (it == global->vars.end()) return;
        std::cout << it->second.type << " " << it->second.name;
        for (const auto& d : it->second.dims) {
            std::cout << "[ " << d << " ]";
        }
        std::cout << " ;\n";
    }
    void printListAllFunctions() const {
        std::vector<std::string> names;
        for (const auto& kv : functions) names.push_back(kv.first);
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (const auto& n : names) std::cout << n << "\n";
    }
    void printFunction(const std::string& name) const {
        auto it = functions.find(name);
        if (it == functions.end()) return;
        const P2FunctionInfo& f = it->second;
        std::cout << f.returnType << " " << f.name << "( ";
        for (size_t i = 0; i < f.params.size(); ++i) {
            if (i) std::cout << ", ";
            const auto& p = f.params[i];
            if (!p.type.empty()) std::cout << p.type;
            if (!p.name.empty()) std::cout << " " << p.name;
            for (const auto& d : p.dims) std::cout << "[ " << d << " ]";
        }
        std::cout << " ) ;\n";
    }

public:
    explicit P2Parser(std::istream& in) : lexer(in) {
        global = std::make_shared<P2Scope>(nullptr);
        current = global;
    }

    bool atEnd() {
        return peek().kind == P2Token::Kind::END;
    }

    // returns true when Done() was seen
    bool parseTopLevel() {
        sawDone = false;
        pendingOrder.clear();
        pendingOrderVars.clear();
        bool topDecl = false;
        if (peek().kind == P2Token::Kind::IDENT && isTypeName(peek().text) &&
            peek(1).kind == P2Token::Kind::IDENT &&
            peek(2).kind == P2Token::Kind::SYM && peek(2).text == "(") {
            parseFunctionDef();
            topDecl = true;
        } else if (peek().kind == P2Token::Kind::IDENT && isTypeName(peek().text) &&
            peek(1).kind == P2Token::Kind::IDENT &&
            !(peek(2).kind == P2Token::Kind::SYM && peek(2).text == "(")) {
            parseDeclaration(true);
            topDecl = true;
        } else {
            parseStatementCore();
        }
        if (sawDone) return true;
        for (size_t i = 0; i < pendingOrder.size(); ++i) {
            if (pendingOrder[i] == 0) printListAll();
            else if (pendingOrder[i] == 1) printListVar(pendingOrderVars[i]);
            else if (pendingOrder[i] == 2) printListAllFunctions();
            else if (pendingOrder[i] == 3) printFunction(pendingOrderVars[i]);
        }
        if (!topDecl) std::cout << "Statement executed ...\n";
        lastEndLine = lastConsumedLine;
        return false;
    }

    int errorLine(const P2Token& t) const {
        int ln = t.line - lastEndLine;
        if (ln < 1) ln = 1;
        return ln;
    }

    void recover(const P2Token& t) {
        int phys = t.line;
        lexer.discardRestOfLine(phys);
        while (!buf.empty() && buf.front().line <= phys) buf.pop_front();
        lastEndLine = phys;
    }
};

inline void runP2Interpreter() {
    std::string firstLine;
    if (!std::getline(std::cin, firstLine)) return;
    std::cout << "Our-C running ...\n";
    P2Parser parser(std::cin);
    while (true) {
        if (parser.atEnd()) break;
        std::cout << "> ";
        try {
            bool done = parser.parseTopLevel();
            if (done) {
                std::cout << "Our-C exited ...\n";
                return;
            }
        } catch (const P2Error& e) {
            std::cout << "Line " << parser.errorLine(e.token) << " : " << e.what() << "\n";
            parser.recover(e.token);
        }
    }
}

} // namespace ourc

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
#if OURC_PROJECT == 1
    ourc::CalculatorRepl repl;
    return repl.run();
#elif OURC_PROJECT == 2
    ourc::runP2Interpreter();
    return 0;
#else
    ourc::runInterpreter();
    return 0;
#endif
}
