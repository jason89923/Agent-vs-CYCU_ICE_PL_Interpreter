#include <bits/stdc++.h>
using namespace std;

#define PROJECT 4

enum class Kind {
    INT, FLOAT, STRING, SYMBOL, NIL, TRUEVAL, PAIR, PROC, ERROR, VOID
};

class Obj {
public:
    Kind kind;
    explicit Obj(Kind k) : kind(k) {}
    virtual ~Obj() {}
};

class IntObj : public Obj {
public:
    long long val;
    explicit IntObj(long long v) : Obj(Kind::INT), val(v) {}
};

class FloatObj : public Obj {
public:
    double val;
    explicit FloatObj(double v) : Obj(Kind::FLOAT), val(v) {}
};

class StringObj : public Obj {
public:
    string val;
    explicit StringObj(const string& s) : Obj(Kind::STRING), val(s) {}
};

class ErrorObj : public Obj {
public:
    string msg;
    explicit ErrorObj(const string& s) : Obj(Kind::ERROR), msg(s) {}
};

class SymbolObj : public Obj {
public:
    string name;
    explicit SymbolObj(const string& s) : Obj(Kind::SYMBOL), name(s) {}
};

class NilObj : public Obj {
public:
    NilObj() : Obj(Kind::NIL) {}
};

class TrueObj : public Obj {
public:
    TrueObj() : Obj(Kind::TRUEVAL) {}
};

class PairObj : public Obj {
public:
    shared_ptr<Obj> car, cdr;
    PairObj(const shared_ptr<Obj>& a, const shared_ptr<Obj>& d)
        : Obj(Kind::PAIR), car(a), cdr(d) {}
};

class VoidObj : public Obj {
public:
    bool suppressTopError;
    explicit VoidObj(bool suppress) : Obj(Kind::VOID), suppressTopError(suppress) {}
};

class Env;

class ProcObj : public Obj {
public:
    enum class PKind { BUILTIN, SPECIAL, CLOSURE };
    PKind pkind;
    string name;
    vector<string> params;
    vector<shared_ptr<Obj>> body;
    shared_ptr<Env> closureEnv;
    ProcObj(PKind pk, const string& nm)
        : Obj(Kind::PROC), pkind(pk), name(nm) {}
};

typedef shared_ptr<Obj> ObjPtr;

class ObjMaker {
public:
    static ObjPtr nil() {
        static ObjPtr v = make_shared<NilObj>();
        return v;
    }
    static ObjPtr trueVal() {
        static ObjPtr v = make_shared<TrueObj>();
        return v;
    }
    static ObjPtr voidVal(bool suppress) {
        return make_shared<VoidObj>(suppress);
    }
    static ObjPtr makeInt(long long v) { return make_shared<IntObj>(v); }
    static ObjPtr makeFloat(double v) { return make_shared<FloatObj>(v); }
    static ObjPtr makeString(const string& s) { return make_shared<StringObj>(s); }
    static ObjPtr makeError(const string& s) { return make_shared<ErrorObj>(s); }
    static ObjPtr makeSymbol(const string& s) { return make_shared<SymbolObj>(s); }
    static ObjPtr makePair(const ObjPtr& a, const ObjPtr& d) { return make_shared<PairObj>(a, d); }
};

class Env {
public:
    unordered_map<string, ObjPtr> vars;
    shared_ptr<Env> parent;
    bool isCallFrame = false;
    explicit Env(shared_ptr<Env> p = nullptr) : parent(std::move(p)) {}
};

class CharStream {
public:
    string data;
    size_t pos;
    int line;
    size_t lineStart;
    long long colBase;

    CharStream() : pos(0), line(1), lineStart(0), colBase(-1) {}
    void setData(const string& s) {
        data = s;
        pos = 0;
        line = 1;
        lineStart = 0;
        colBase = -1;
    }
    bool eof() const { return pos >= data.size(); }
    char peek() const { return data[pos]; }
    char peekAt(size_t off) const {
        if (pos + off >= data.size()) return '\0';
        return data[pos + off];
    }
    void advance() {
        if (pos >= data.size()) return;
        if (data[pos] == '\n') {
            pos++;
            line++;
            lineStart = pos;
            colBase = (long long)lineStart - 1;
        } else {
            pos++;
        }
    }
    void skipRestOfLine() {
        while (pos < data.size() && data[pos] != '\n') pos++;
        if (pos < data.size() && data[pos] == '\n') advance();
    }
};

enum class TokType {
    LPAREN, RPAREN, QUOTE, STRING, INT, FLOAT, SYMBOL, NIL, TRUEVAL, DOT, END
};

struct Token {
    TokType type;
    string text;
    string raw;
    long long ival;
    double fval;
    int line;
    long long col;
    size_t startPos;
    char firstChar;
    Token() : type(TokType::END), ival(0), fval(0), line(1), col(1), startPos(0), firstChar(0) {}
};

class ReadError {
public:
    enum class EKind { ATOM_EXPECTED, RPAREN_EXPECTED, NO_CLOSING_QUOTE, EOF_ERR };
    EKind ek;
    Token tok;
    int errLine;
    long long errCol;
    char errChar;
    ReadError(EKind e) : ek(e), errLine(1), errCol(1), errChar(0) {}
};

struct ReadOutcome {
    bool success;
    bool eof;
    ObjPtr value;
    string mainMsg;
    string readMsg;
    ReadOutcome() : success(false), eof(false), value(nullptr) {}
};

class Reader {
public:
    CharStream& cs;
    bool hasLook;
    Token look;
    bool needBase;
    int baseLine;
    int prevEndLine;

    explicit Reader(CharStream& stream)
        : cs(stream), hasLook(false), needBase(true), baseLine(1), prevEndLine(0) {}

    bool isSep(char c) const {
        if (c == '(' || c == ')' || c == '\'' || c == '"' || c == ';') return true;
        return isspace((unsigned char)c) != 0;
    }

    void skipSpaceAndComments() {
        while (!cs.eof()) {
            char c = cs.peek();
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') {
                cs.advance();
            } else if (c == ';') {
                while (!cs.eof() && cs.peek() != '\n') cs.pos++;
            } else {
                break;
            }
        }
    }

    Token makeSimpleToken(TokType tt, size_t sp, string txt, string raw, int ln, long long col, char first) {
        Token t;
        t.type = tt;
        t.text = std::move(txt);
        t.raw = std::move(raw);
        t.line = ln;
        t.col = col;
        t.startPos = sp;
        t.firstChar = first;
        return t;
    }

    bool isIntegerString(const string& s) {
        if (s.empty()) return false;
        size_t i = 0;
        if (s[i] == '+' || s[i] == '-') i++;
        if (i >= s.size()) return false;
        for (; i < s.size(); i++) {
            if (!isdigit((unsigned char)s[i])) return false;
        }
        return true;
    }

    bool isFloatString(const string& s) {
        if (s.empty()) return false;
        size_t i = 0;
        if (s[i] == '+' || s[i] == '-') i++;
        size_t before = 0, after = 0;
        while (i < s.size() && isdigit((unsigned char)s[i])) { before++; i++; }
        if (i < s.size() && s[i] == '.') {
            i++;
            while (i < s.size() && isdigit((unsigned char)s[i])) { after++; i++; }
            if (i == s.size() && (before + after) > 0) return true;
        }
        return false;
    }

    long long curCol(size_t atPos) const {
        return (long long)atPos - cs.colBase;
    }

    void markBase() {
        if (needBase) {
            int L = cs.line;
            if (prevEndLine == 0) {
                baseLine = 1;
            } else if (L == prevEndLine) {
                baseLine = prevEndLine;
            } else {
                baseLine = prevEndLine + 1;
            }
            needBase = false;
        }
    }

    Token nextToken() {
        skipSpaceAndComments();
        if (cs.eof()) {
            Token t;
            t.type = TokType::END;
            t.line = cs.line;
            t.col = curCol(cs.pos);
            t.startPos = cs.pos;
            return t;
        }
        markBase();
        size_t sp = cs.pos;
        int ln = cs.line;
        long long col = curCol(sp);
        char first = cs.peek();

        if (first == '(') {
            cs.advance();
            return makeSimpleToken(TokType::LPAREN, sp, "(", "(", ln, col, first);
        }
        if (first == ')') {
            cs.advance();
            return makeSimpleToken(TokType::RPAREN, sp, ")", ")", ln, col, first);
        }
        if (first == '\'') {
            cs.advance();
            return makeSimpleToken(TokType::QUOTE, sp, "'", "'", ln, col, first);
        }
        if (first == '"') {
            cs.advance();
            string content;
            bool closed = false;
            while (!cs.eof()) {
                char c = cs.peek();
                if (c == '\n') {
                    ReadError re(ReadError::EKind::NO_CLOSING_QUOTE);
                    re.errLine = cs.line - baseLine + 1;
                    re.errCol = curCol(cs.pos);
                    re.tok = makeSimpleToken(TokType::STRING, sp, "", "\"", ln, col, '"');
                    throw re;
                }
                if (c == '"') {
                    cs.advance();
                    closed = true;
                    break;
                }
                if (c == '\\') {
                    cs.advance();
                    if (cs.eof()) {
                        ReadError re(ReadError::EKind::NO_CLOSING_QUOTE);
                        re.errLine = cs.line - baseLine + 1;
                        re.errCol = curCol(cs.pos);
                        re.tok = makeSimpleToken(TokType::STRING, sp, "", "\"", ln, col, '"');
                        throw re;
                    }
                    char c2 = cs.peek();
                    if (c2 == '\n') {
                        ReadError re(ReadError::EKind::NO_CLOSING_QUOTE);
                        re.errLine = cs.line - baseLine + 1;
                        re.errCol = curCol(cs.pos);
                        re.tok = makeSimpleToken(TokType::STRING, sp, "", "\"", ln, col, '"');
                        throw re;
                    }
                    cs.advance();
                    if (c2 == 'n') content.push_back('\n');
                    else if (c2 == 't') content.push_back('\t');
                    else if (c2 == '"') content.push_back('"');
                    else if (c2 == '\\') content.push_back('\\');
                    else { content.push_back('\\'); content.push_back(c2); }
                    continue;
                }
                content.push_back(c);
                cs.advance();
            }
            if (!closed) {
                ReadError re(ReadError::EKind::NO_CLOSING_QUOTE);
                re.errLine = cs.line - baseLine + 1;
                re.errCol = curCol(cs.pos);
                re.tok = makeSimpleToken(TokType::STRING, sp, "", "\"", ln, col, '"');
                throw re;
            }
            string raw = cs.data.substr(sp, cs.pos - sp);
            Token t = makeSimpleToken(TokType::STRING, sp, content, raw, ln, col, '"');
            return t;
        }

        size_t start = cs.pos;
        while (!cs.eof() && !isSep(cs.peek())) {
            cs.advance();
        }
        string raw = cs.data.substr(start, cs.pos - start);
        string txt = raw;
        if (txt == ".") {
            return makeSimpleToken(TokType::DOT, sp, txt, raw, ln, col, first);
        }
        if (txt == "nil" || txt == "#f") {
            return makeSimpleToken(TokType::NIL, sp, txt, raw, ln, col, first);
        }
        if (txt == "t" || txt == "#t") {
            return makeSimpleToken(TokType::TRUEVAL, sp, txt, raw, ln, col, first);
        }
        if (isIntegerString(txt)) {
            long long v = 0;
            try {
                v = stoll(txt);
            } catch (...) {
                v = 0;
            }
            Token t = makeSimpleToken(TokType::INT, sp, txt, raw, ln, col, first);
            t.ival = v;
            return t;
        }
        if (isFloatString(txt)) {
            double d = 0;
            try {
                d = stod(txt);
            } catch (...) {
                d = 0;
            }
            Token t = makeSimpleToken(TokType::FLOAT, sp, txt, raw, ln, col, first);
            t.fval = d;
            return t;
        }
        return makeSimpleToken(TokType::SYMBOL, sp, txt, raw, ln, col, first);
    }

    Token peekToken() {
        if (!hasLook) {
            look = nextToken();
            hasLook = true;
        }
        return look;
    }

    Token consumeToken() {
        if (hasLook) {
            hasLook = false;
            return look;
        }
        return nextToken();
    }

    ObjPtr parseSExp() {
        Token t = consumeToken();
        if (t.type == TokType::END) {
            ReadError re(ReadError::EKind::EOF_ERR);
            re.tok = t;
            throw re;
        }
        if (t.type == TokType::LPAREN) {
            Token n = peekToken();
            if (n.type == TokType::RPAREN) {
                consumeToken();
                return ObjMaker::nil();
            }
            vector<ObjPtr> elems;
            while (true) {
                Token p = peekToken();
                if (p.type == TokType::RPAREN) {
                    consumeToken();
                    ObjPtr result = ObjMaker::nil();
                    for (int i = (int)elems.size() - 1; i >= 0; i--) {
                        result = ObjMaker::makePair(elems[i], result);
                    }
                    return result;
                }
                if (p.type == TokType::DOT) {
                    if (elems.empty()) {
                        ReadError re(ReadError::EKind::ATOM_EXPECTED);
                        re.tok = p;
                        throw re;
                    }
                    consumeToken();
                    ObjPtr tail = parseSExp();
                    Token after = consumeToken();
                    if (after.type == TokType::RPAREN) {
                        ObjPtr result = tail;
                        for (int i = (int)elems.size() - 1; i >= 0; i--) {
                            result = ObjMaker::makePair(elems[i], result);
                        }
                        return result;
                    }
                    if (after.type == TokType::END) {
                        ReadError re(ReadError::EKind::EOF_ERR);
                        re.tok = after;
                        throw re;
                    }
                    ReadError re(ReadError::EKind::RPAREN_EXPECTED);
                    re.tok = after;
                    throw re;
                }
                if (p.type == TokType::END) {
                    ReadError re(ReadError::EKind::EOF_ERR);
                    re.tok = p;
                    throw re;
                }
                elems.push_back(parseSExp());
            }
        }
        if (t.type == TokType::QUOTE) {
            ObjPtr inner = parseSExp();
            ObjPtr q = ObjMaker::makeSymbol("quote");
            ObjPtr tail = ObjMaker::makePair(inner, ObjMaker::nil());
            return ObjMaker::makePair(q, tail);
        }
        if (t.type == TokType::RPAREN || t.type == TokType::DOT) {
            ReadError re(ReadError::EKind::ATOM_EXPECTED);
            re.tok = t;
            throw re;
        }
        if (t.type == TokType::NIL) return ObjMaker::nil();
        if (t.type == TokType::TRUEVAL) return ObjMaker::trueVal();
        if (t.type == TokType::INT) return ObjMaker::makeInt(t.ival);
        if (t.type == TokType::FLOAT) return ObjMaker::makeFloat(t.fval);
        if (t.type == TokType::STRING) return ObjMaker::makeString(t.text);
        return ObjMaker::makeSymbol(t.text);
    }

    string mainErrorText(const ReadError& re) {
        ostringstream os;
        if (re.ek == ReadError::EKind::EOF_ERR) {
            os << "ERROR (no more input) : END-OF-FILE encountered";
        } else if (re.ek == ReadError::EKind::NO_CLOSING_QUOTE) {
            os << "ERROR (no closing quote) : END-OF-LINE encountered at Line "
               << re.errLine << " Column " << re.errCol;
        } else {
            int errLine = re.tok.line - baseLine + 1;
            long long col = re.tok.col;
            if (re.ek == ReadError::EKind::ATOM_EXPECTED) {
                os << "ERROR (unexpected token) : atom or '(' expected when token at Line "
                   << errLine << " Column " << col << " is >>" << re.tok.raw << "<<";
            } else {
                os << "ERROR (unexpected token) : ')' expected when token at Line "
                   << errLine << " Column " << col << " is >>" << re.tok.raw << "<<";
            }
        }
        return os.str();
    }

    string readErrorText(const ReadError& re) {
        ostringstream os;
        if (re.ek == ReadError::EKind::EOF_ERR) {
            os << "ERROR : END-OF-FILE encountered when there should be more input";
        } else if (re.ek == ReadError::EKind::NO_CLOSING_QUOTE) {
            os << "ERROR (no closing quote) : END-OF-LINE encountered at Line "
               << re.errLine << " Column " << re.errCol;
        } else {
            int errLine = re.tok.line - baseLine + 1;
            long long col = re.tok.col;
            char ch = re.tok.firstChar;
            os << "ERROR (unexpected character) : line " << errLine
               << " column " << col << " character '" << ch << "'";
        }
        return os.str();
    }

    ReadOutcome readTopLevel() {
        ReadOutcome out;
        hasLook = false;
        needBase = true;
        try {
            ObjPtr v = parseSExp();
            out.success = true;
            out.value = v;
            if (cs.pos > 0) {
                cs.colBase = (long long)cs.pos - 1;
            }
            prevEndLine = cs.line;
        } catch (ReadError& re) {
            out.success = false;
            out.mainMsg = mainErrorText(re);
            out.readMsg = readErrorText(re);
            if (re.ek == ReadError::EKind::EOF_ERR) {
                out.eof = true;
            } else {
                cs.skipRestOfLine();
                prevEndLine = cs.line - 1;
            }
            needBase = true;
            hasLook = false;
        }
        return out;
    }
};

class PrettyPrinter {
public:
    ostream& out;
    long long col;
    explicit PrettyPrinter(ostream& o) : out(o), col(0) {}

    void emitText(const string& s) {
        for (char c : s) {
            out.put(c);
            if (c == '\n') col = 0;
            else col++;
        }
    }

    string atomString(const ObjPtr& o) {
        switch (o->kind) {
            case Kind::INT:
                return to_string(((IntObj*)o.get())->val);
            case Kind::FLOAT: {
                char buf[128];
                snprintf(buf, sizeof(buf), "%.3f", ((FloatObj*)o.get())->val);
                return string(buf);
            }
            case Kind::STRING:
                return string("\"") + ((StringObj*)o.get())->val + "\"";
            case Kind::ERROR:
                return string("\"") + ((ErrorObj*)o.get())->msg + "\"";
            case Kind::SYMBOL:
                return ((SymbolObj*)o.get())->name;
            case Kind::NIL:
                return "nil";
            case Kind::TRUEVAL:
                return "#t";
            case Kind::PROC:
                return "#<procedure " + ((ProcObj*)o.get())->name + ">";
            default:
                return "";
        }
    }

    void emit(const ObjPtr& o, bool finalNewline) {
        if (!o) return;
        if (o->kind != Kind::PAIR) {
            emitText(atomString(o));
            if (finalNewline) emitText("\n");
            return;
        }
        PairObj* p = (PairObj*)o.get();
        long long M = col;
        emitText("( ");
        emit(p->car, true);
        ObjPtr cur = p->cdr;
        while (cur && cur->kind == Kind::PAIR) {
            PairObj* cp = (PairObj*)cur.get();
            emitText(string((size_t)(M + 2), ' '));
            emit(cp->car, true);
            cur = cp->cdr;
        }
        if (cur && cur->kind != Kind::NIL) {
            emitText(string((size_t)(M + 2), ' '));
            emitText(".\n");
            emitText(string((size_t)(M + 2), ' '));
            emit(cur, true);
        }
        emitText(string((size_t)M, ' '));
        emitText(")");
        if (finalNewline) emitText("\n");
    }

    void printTop(const ObjPtr& o, bool finalNewline = true) {
        col = 0;
        emit(o, finalNewline);
    }

    void printWithPrefix(const string& prefix, const ObjPtr& o) {
        out << prefix;
        col = 0;
        emit(o, true);
    }
};

class EvalError {
public:
    bool hasTarget;
    string text;
    ObjPtr target;
    EvalError(const string& t) : hasTarget(false), text(t) {}
    EvalError(const string& kind, const ObjPtr& tgt) : hasTarget(true), text(kind), target(tgt) {}
};

class Evaluator;

class Interpreter {
public:
    CharStream cs;
    Reader reader;
    PrettyPrinter printer;
    ostream& out;
    shared_ptr<Env> globalEnv;
    unordered_map<string, shared_ptr<ProcObj>> primitives;
    bool verboseMode;
    bool exitFlag;
    int levelCurrent;
    shared_ptr<Env> currentCallFrame;

    explicit Interpreter(ostream& o)
        : reader(cs), printer(o), out(o), verboseMode(true), exitFlag(false), levelCurrent(0) {
        globalEnv = make_shared<Env>(nullptr);
        initPrimitives();
    }

    void initPrimitives() {
        addSpecial("quote");
        addSpecial("and");
        addSpecial("or");
        addSpecial("begin");
        addSpecial("if");
        addSpecial("cond");
        addSpecial("define");
        addSpecial("lambda");
        addSpecial("set!");
        addSpecial("let");
        addSpecial("clean-environment");
        addSpecial("exit");
        addBuiltin("cons");
        addBuiltin("list");
        addBuiltin("car");
        addBuiltin("cdr");
        addBuiltin("atom?");
        addBuiltin("pair?");
        addBuiltin("list?");
        addBuiltin("null?");
        addBuiltin("integer?");
        addBuiltin("real?");
        addBuiltin("number?");
        addBuiltin("string?");
        addBuiltin("boolean?");
        addBuiltin("symbol?");
        addBuiltin("+");
        addBuiltin("-");
        addBuiltin("*");
        addBuiltin("/");
        addBuiltin("not");
        addBuiltin(">");
        addBuiltin(">=");
        addBuiltin("<");
        addBuiltin("<=");
        addBuiltin("=");
        addBuiltin("string-append");
        addBuiltin("string>?");
        addBuiltin("string<?");
        addBuiltin("string=?");
        addBuiltin("eqv?");
        addBuiltin("equal?");
        addBuiltin("verbose");
        addBuiltin("verbose?");
        addBuiltin("read");
        addBuiltin("write");
        addBuiltin("display-string");
        addBuiltin("newline");
        addBuiltin("symbol->string");
        addBuiltin("number->string");
        addBuiltin("create-error-object");
        addBuiltin("error-object?");
        addBuiltin("eval");
    }

    void addSpecial(const string& name) {
        primitives[name] = make_shared<ProcObj>(ProcObj::PKind::SPECIAL, name);
    }
    void addBuiltin(const string& name) {
        primitives[name] = make_shared<ProcObj>(ProcObj::PKind::BUILTIN, name);
    }

    bool isPrimitiveName(const string& s) const {
        return primitives.find(s) != primitives.end();
    }

    bool isStringLike(const ObjPtr& o) const {
        return o->kind == Kind::STRING || o->kind == Kind::ERROR;
    }
    string stringContent(const ObjPtr& o) const {
        if (o->kind == Kind::STRING) return ((StringObj*)o.get())->val;
        return ((ErrorObj*)o.get())->msg;
    }

    bool isProperList(const ObjPtr& o) const {
        ObjPtr cur = o;
        while (cur->kind == Kind::PAIR) {
            cur = ((PairObj*)cur.get())->cdr;
        }
        return cur->kind == Kind::NIL;
    }

    vector<ObjPtr> listToVector(const ObjPtr& o) const {
        vector<ObjPtr> v;
        ObjPtr cur = o;
        while (cur->kind == Kind::PAIR) {
            v.push_back(((PairObj*)cur.get())->car);
            cur = ((PairObj*)cur.get())->cdr;
        }
        return v;
    }

    ObjPtr lookup(const string& name, const shared_ptr<Env>& env) {
        shared_ptr<Env> e = env;
        while (e) {
            if (!e->isCallFrame || e.get() == currentCallFrame.get()) {
                auto it = e->vars.find(name);
                if (it != e->vars.end()) return it->second;
            }
            e = e->parent;
        }
        auto pit = primitives.find(name);
        if (pit != primitives.end()) return pit->second;
        return nullptr;
    }

    ObjPtr errorWithTarget(const string& kind, const ObjPtr& target) {
        throw EvalError(kind, target);
    }

    EvalError makeFormatError(const string& formUpper, const string& formLower, const ObjPtr& whole) {
        (void)formLower;
        return EvalError(formUpper + " format", whole);
    }

    ObjPtr evalSequence(const vector<ObjPtr>& exprs, const shared_ptr<Env>& env, int level) {
        ObjPtr res = ObjMaker::voidVal(false);
        for (size_t i = 0; i < exprs.size(); i++) {
            res = eval(exprs[i], env, level);
        }
        return res;
    }

    bool isExactExit(const ObjPtr& o) const {
        if (!o || o->kind != Kind::PAIR) return false;
        PairObj* p = (PairObj*)o.get();
        if (!p->car || p->car->kind != Kind::SYMBOL) return false;
        if (((SymbolObj*)p->car.get())->name != "exit") return false;
        if (!p->cdr || p->cdr->kind != Kind::NIL) return false;
        return true;
    }

    ObjPtr eval(const ObjPtr& expr, const shared_ptr<Env>& env, int level) {
        if (!expr) return ObjMaker::nil();
        if (expr->kind == Kind::NIL) return ObjMaker::nil();
        if (expr->kind == Kind::TRUEVAL) return ObjMaker::trueVal();
        if (expr->kind != Kind::SYMBOL && expr->kind != Kind::PAIR) {
            return expr;
        }
        if (expr->kind == Kind::SYMBOL) {
            string nm = ((SymbolObj*)expr.get())->name;
            ObjPtr v = lookup(nm, env);
            if (!v) errorWithTarget("unbound symbol", expr);
            return v;
        }
        // PAIR
        if (!isProperList(expr)) {
            errorWithTarget("non-list", expr);
        }
        vector<ObjPtr> all = listToVector(expr);
        if (all.empty()) return ObjMaker::nil(); // shouldn't happen, NIL is atom
        ObjPtr head = all[0];
        vector<ObjPtr> args(all.begin() + 1, all.end());

        if (head->kind == Kind::SYMBOL) {
            string sym = ((SymbolObj*)head.get())->name;
            ObjPtr bind = lookup(sym, env);
            if (!bind) errorWithTarget("unbound symbol", head);
            if (bind->kind != Kind::PROC) {
                errorWithTarget("attempt to apply non-function", bind);
            }
            ProcObj* proc = (ProcObj*)bind.get();
            if (proc->pkind == ProcObj::PKind::SPECIAL) {
                return evalSpecial(proc->name, args, expr, env, level);
            }
            if (proc->pkind == ProcObj::PKind::CLOSURE) {
                return applyClosure(proc, args, expr, env, level, false);
            }
            return evalBuiltin(proc->name, args, env, level);
        } else if (head->kind == Kind::PAIR) {
            ObjPtr funcVal = eval(head, env, level + 1);
            if (funcVal->kind == Kind::VOID) {
                errorWithTarget("no return value", head);
            }
            if (funcVal->kind != Kind::PROC) {
                errorWithTarget("attempt to apply non-function", funcVal);
            }
            ProcObj* proc = (ProcObj*)funcVal.get();
            if (proc->pkind == ProcObj::PKind::SPECIAL) {
                // Special forms are not first-class nameless functions
                // but handle as a form by their name
                return evalSpecial(proc->name, args, expr, env, level);
            }
            if (proc->pkind == ProcObj::PKind::CLOSURE) {
                return applyClosure(proc, args, expr, env, level, true);
            }
            return evalBuiltin(proc->name, args, env, level);
        } else {
            errorWithTarget("attempt to apply non-function", head);
        }
        return ObjMaker::nil();
    }

    int arityMin(const string& name) const {
        if (name == "cons") return 2;
        if (name == "car" || name == "cdr") return 1;
        if (name == "atom?" || name == "pair?" || name == "list?" || name == "null?" ||
            name == "integer?" || name == "real?" || name == "number?" || name == "string?" ||
            name == "boolean?" || name == "symbol?") return 1;
        if (name == "not") return 1;
        if (name == "eqv?" || name == "equal?") return 2;
        if (name == "verbose") return 1;
        if (name == "verbose?" || name == "newline" || name == "read") return 0;
        if (name == "write" || name == "display-string" || name == "symbol->string" ||
            name == "number->string" || name == "create-error-object" ||
            name == "error-object?" || name == "eval") return 1;
        if (name == "list") return 0;
        if (name == "+" || name == "-" || name == "*" || name == "/") return 2;
        if (name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") return 2;
        if (name == "string-append" || name == "string>?" || name == "string<?" || name == "string=?") return 2;
        return 0;
    }

    int arityMax(const string& name) const {
        if (name == "list") return -1;
        if (name == "verbose?" || name == "newline" || name == "read") return 0;
        if (name == "write" || name == "display-string" || name == "symbol->string" ||
            name == "number->string" || name == "create-error-object" ||
            name == "error-object?" || name == "eval" || name == "verbose") return 1;
        if (name == "cons") return 2;
        if (name == "car" || name == "cdr" || name == "not" || name == "atom?" || name == "pair?" ||
            name == "list?" || name == "null?" || name == "integer?" || name == "real?" ||
            name == "number?" || name == "string?" || name == "boolean?" || name == "symbol?") return 1;
        if (name == "eqv?" || name == "equal?") return 2;
        return -1;
    }

    bool isNumberObj(const ObjPtr& o) const {
        return o->kind == Kind::INT || o->kind == Kind::FLOAT;
    }

    double asDouble(const ObjPtr& o) const {
        if (o->kind == Kind::INT) return (double)((IntObj*)o.get())->val;
        return ((FloatObj*)o.get())->val;
    }
    long long asInt(const ObjPtr& o) const {
        return ((IntObj*)o.get())->val;
    }

    void checkArgCount(const string& name, size_t n) {
        int mn = arityMin(name);
        int mx = arityMax(name);
        bool bad = false;
        if ((int)n < mn) bad = true;
        if (mx >= 0 && (int)n > mx) bad = true;
        if (bad) {
            errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol(name));
        }
    }

    ObjPtr evalBuiltin(const string& name, const vector<ObjPtr>& args, const shared_ptr<Env>& env, int level) {
        checkArgCount(name, args.size());
        vector<ObjPtr> vals;
        vals.reserve(args.size());
        for (size_t i = 0; i < args.size(); i++) {
            ObjPtr v = eval(args[i], env, level + 1);
            if (v->kind == Kind::VOID) {
#if PROJECT == 2
                errorWithTarget("no return value", args[i]);
#else
                errorWithTarget("unbound parameter", args[i]);
#endif
            }
            // Type validation interleaved with argument evaluation
            if (name == "+" || name == "-" || name == "*" || name == "/" ||
                name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") {
                if (!isNumberObj(v)) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "string-append" || name == "string>?" || name == "string<?" || name == "string=?") {
                if (!isStringLike(v)) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "car" || name == "cdr") {
                if (v->kind != Kind::PAIR) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "symbol->string") {
                if (v->kind != Kind::SYMBOL) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "number->string") {
                if (!isNumberObj(v)) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "display-string") {
                if (!isStringLike(v)) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            } else if (name == "create-error-object") {
                if (!isStringLike(v)) {
                    errorWithTarget(name + " with incorrect argument type", v);
                }
            }
            vals.push_back(v);
        }

        if (name == "cons") {
            return ObjMaker::makePair(vals[0], vals[1]);
        }
        if (name == "list") {
            ObjPtr res = ObjMaker::nil();
            for (int i = (int)vals.size() - 1; i >= 0; i--) {
                res = ObjMaker::makePair(vals[i], res);
            }
            return res;
        }
        if (name == "car") return ((PairObj*)vals[0].get())->car;
        if (name == "cdr") return ((PairObj*)vals[0].get())->cdr;
        if (name == "atom?") {
            return vals[0]->kind == Kind::PAIR ? ObjMaker::nil() : ObjMaker::trueVal();
        }
        if (name == "pair?") {
            return vals[0]->kind == Kind::PAIR ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "list?") {
            bool ok = isProperList(vals[0]);
            if (vals[0]->kind != Kind::PAIR && vals[0]->kind != Kind::NIL) ok = false;
            return ok ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "null?") {
            return vals[0]->kind == Kind::NIL ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "integer?") {
            return vals[0]->kind == Kind::INT ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "real?" || name == "number?") {
            return isNumberObj(vals[0]) ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "string?") {
            return isStringLike(vals[0]) ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "boolean?") {
            return (vals[0]->kind == Kind::TRUEVAL || vals[0]->kind == Kind::NIL)
                ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "symbol?") {
            return vals[0]->kind == Kind::SYMBOL ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "not") {
            return vals[0]->kind == Kind::NIL ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "+" || name == "-" || name == "*" || name == "/") {
            bool anyFloat = false;
            for (auto& v : vals) if (v->kind == Kind::FLOAT) anyFloat = true;
            if (anyFloat) {
                double acc = asDouble(vals[0]);
                for (size_t i = 1; i < vals.size(); i++) {
                    double x = asDouble(vals[i]);
                    if (name == "+") acc += x;
                    else if (name == "-") acc -= x;
                    else if (name == "*") acc *= x;
                    else {
                        if (x == 0.0) errorWithTarget("division by zero", ObjMaker::makeSymbol("/"));
                        acc /= x;
                    }
                }
                return ObjMaker::makeFloat(acc);
            } else {
                long long acc = asInt(vals[0]);
                for (size_t i = 1; i < vals.size(); i++) {
                    long long x = asInt(vals[i]);
                    if (name == "+") acc += x;
                    else if (name == "-") acc -= x;
                    else if (name == "*") acc *= x;
                    else {
                        if (x == 0) errorWithTarget("division by zero", ObjMaker::makeSymbol("/"));
                        acc /= x;
                    }
                }
                return ObjMaker::makeInt(acc);
            }
        }
        if (name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") {
            bool anyFloat = false;
            for (auto& v : vals) if (v->kind == Kind::FLOAT) anyFloat = true;
            bool ok = true;
            if (anyFloat) {
                for (size_t i = 0; i + 1 < vals.size(); i++) {
                    double a = asDouble(vals[i]);
                    double b = asDouble(vals[i + 1]);
                    bool c = false;
                    if (name == ">") c = a > b;
                    else if (name == ">=") c = a >= b;
                    else if (name == "<") c = a < b;
                    else if (name == "<=") c = a <= b;
                    else c = a == b;
                    if (!c) { ok = false; break; }
                }
            } else {
                for (size_t i = 0; i + 1 < vals.size(); i++) {
                    long long a = asInt(vals[i]);
                    long long b = asInt(vals[i + 1]);
                    bool c = false;
                    if (name == ">") c = a > b;
                    else if (name == ">=") c = a >= b;
                    else if (name == "<") c = a < b;
                    else if (name == "<=") c = a <= b;
                    else c = a == b;
                    if (!c) { ok = false; break; }
                }
            }
            return ok ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "string-append") {
            string s;
            for (auto& v : vals) s += stringContent(v);
            return ObjMaker::makeString(s);
        }
        if (name == "string>?" || name == "string<?" || name == "string=?") {
            bool ok = true;
            for (size_t i = 0; i + 1 < vals.size(); i++) {
                string a = stringContent(vals[i]);
                string b = stringContent(vals[i + 1]);
                bool c = false;
                if (name == "string>?") c = a > b;
                else if (name == "string<?") c = a < b;
                else c = a == b;
                if (!c) { ok = false; break; }
            }
            return ok ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "eqv?") {
            return eqvCompare(vals[0], vals[1]) ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "equal?") {
            return equalCompare(vals[0], vals[1]) ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "verbose") {
            if (vals[0]->kind == Kind::NIL) {
                verboseMode = false;
                return ObjMaker::nil();
            } else {
                verboseMode = true;
                return ObjMaker::trueVal();
            }
        }
        if (name == "verbose?") {
            return verboseMode ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "read") {
            ReadOutcome ro = reader.readTopLevel();
            if (ro.success) return ro.value;
            if (ro.eof) return ObjMaker::makeError(ro.readMsg);
            return ObjMaker::makeError(ro.readMsg);
        }
        if (name == "write") {
            printer.printTop(vals[0], false);
            return vals[0];
        }
        if (name == "display-string") {
            out << stringContent(vals[0]);
            return vals[0];
        }
        if (name == "newline") {
            out << "\n";
            return ObjMaker::nil();
        }
        if (name == "symbol->string") {
            return ObjMaker::makeString(((SymbolObj*)vals[0].get())->name);
        }
        if (name == "number->string") {
            if (vals[0]->kind == Kind::INT) {
                return ObjMaker::makeString(to_string(((IntObj*)vals[0].get())->val));
            } else {
                char buf[128];
                snprintf(buf, sizeof(buf), "%.3f", ((FloatObj*)vals[0].get())->val);
                return ObjMaker::makeString(string(buf));
            }
        }
        if (name == "create-error-object") {
            return ObjMaker::makeError(stringContent(vals[0]));
        }
        if (name == "error-object?") {
            return vals[0]->kind == Kind::ERROR ? ObjMaker::trueVal() : ObjMaker::nil();
        }
        if (name == "eval") {
            return eval(vals[0], env, 0);
        }
        return ObjMaker::nil();
    }

    bool eqvCompare(const ObjPtr& a, const ObjPtr& b) {
        if (a->kind != b->kind) return false;
        switch (a->kind) {
            case Kind::INT: return ((IntObj*)a.get())->val == ((IntObj*)b.get())->val;
            case Kind::FLOAT: return ((FloatObj*)a.get())->val == ((FloatObj*)b.get())->val;
            case Kind::SYMBOL: return ((SymbolObj*)a.get())->name == ((SymbolObj*)b.get())->name;
            case Kind::NIL: case Kind::TRUEVAL: return true;
            case Kind::STRING: return a.get() == b.get();
            case Kind::ERROR: return a.get() == b.get();
            case Kind::PAIR: return a.get() == b.get();
            case Kind::PROC: return a.get() == b.get();
            default: return false;
        }
    }

    bool equalCompare(const ObjPtr& a, const ObjPtr& b) {
        if (isStringLike(a) && isStringLike(b)) {
            return stringContent(a) == stringContent(b);
        }
        if (a->kind != b->kind) return false;
        switch (a->kind) {
            case Kind::INT: return ((IntObj*)a.get())->val == ((IntObj*)b.get())->val;
            case Kind::FLOAT: return ((FloatObj*)a.get())->val == ((FloatObj*)b.get())->val;
            case Kind::SYMBOL: return ((SymbolObj*)a.get())->name == ((SymbolObj*)b.get())->name;
            case Kind::NIL: case Kind::TRUEVAL: return true;
            case Kind::PAIR: {
                return equalCompare(((PairObj*)a.get())->car, ((PairObj*)b.get())->car) &&
                       equalCompare(((PairObj*)a.get())->cdr, ((PairObj*)b.get())->cdr);
            }
            case Kind::PROC: return a.get() == b.get();
            default: return false;
        }
    }

    ObjPtr applyClosure(ProcObj* proc, const vector<ObjPtr>& args, const ObjPtr& wholeCall,
                        const shared_ptr<Env>& callerEnv, int level, bool directListCall) {
        if (args.size() != proc->params.size()) {
            string label = proc->name;
            errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol(label));
        }
        vector<ObjPtr> vals;
        vals.reserve(args.size());
        for (auto& aexpr : args) {
            ObjPtr v = eval(aexpr, callerEnv, level + 1);
            if (v->kind == Kind::VOID) {
                errorWithTarget("unbound parameter", aexpr);
            }
            vals.push_back(v);
        }
        shared_ptr<Env> frame = make_shared<Env>(proc->closureEnv);
        frame->isCallFrame = true;
        for (size_t i = 0; i < proc->params.size(); i++) {
            frame->vars[proc->params[i]] = vals[i];
        }
        shared_ptr<Env> savedFrame = currentCallFrame;
        currentCallFrame = frame;
        ObjPtr res = ObjMaker::voidVal(false);
        try {
            for (auto& bexpr : proc->body) {
                res = eval(bexpr, frame, level + 1);
            }
        } catch (...) {
            currentCallFrame = savedFrame;
            throw;
        }
        currentCallFrame = savedFrame;
        (void)wholeCall;
        return res;
    }

    bool symbolNonPrimitive(const ObjPtr& o) const {
        return o && o->kind == Kind::SYMBOL && !isPrimitiveName(((SymbolObj*)o.get())->name);
    }

    bool isReservedName(const string& nm) const {
        return isPrimitiveName(nm);
    }

    ObjPtr evalSpecial(const string& name, const vector<ObjPtr>& args, const ObjPtr& whole,
                       const shared_ptr<Env>& env, int level) {
        if (name == "quote") {
            if (args.size() != 1) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol("quote"));
            }
            return args[0];
        }
        if (name == "if") {
            if (args.size() != 2 && args.size() != 3) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol("if"));
            }
            ObjPtr test = eval(args[0], env, level + 1);
            if (test->kind == Kind::VOID) {
                errorWithTarget("unbound test-condition", args[0]);
            }
            if (test->kind != Kind::NIL) {
                return eval(args[1], env, level + 1);
            } else if (args.size() == 3) {
                return eval(args[2], env, level + 1);
            } else {
                return ObjMaker::voidVal(false);
            }
        }
        if (name == "cond") {
            if (args.empty()) {
                throw makeFormatError("COND", "cond", whole);
            }
            vector<vector<ObjPtr>> clauses;
            for (auto& cl : args) {
                if (cl->kind != Kind::PAIR || !isProperList(cl)) {
                    throw makeFormatError("COND", "cond", whole);
                }
                vector<ObjPtr> cv = listToVector(cl);
                if (cv.size() < 2) {
                    throw makeFormatError("COND", "cond", whole);
                }
                clauses.push_back(cv);
            }
            for (size_t i = 0; i < clauses.size(); i++) {
                auto& cv = clauses[i];
                bool isLast = (i + 1 == clauses.size());
                bool isElse = false;
                if (isLast && cv[0]->kind == Kind::SYMBOL &&
                    ((SymbolObj*)cv[0].get())->name == "else") {
                    isElse = true;
                }
                bool take = false;
                if (isElse) {
                    take = true;
                } else {
                    ObjPtr test = eval(cv[0], env, level + 1);
                    if (test->kind == Kind::VOID) {
                        errorWithTarget("unbound test-condition", cv[0]);
                    }
                    take = (test->kind != Kind::NIL);
                }
                if (take) {
                    ObjPtr res = ObjMaker::voidVal(false);
                    for (size_t j = 1; j < cv.size(); j++) {
                        res = eval(cv[j], env, level + 1);
                    }
                    return res;
                }
            }
            return ObjMaker::voidVal(false);
        }
        if (name == "and" || name == "or") {
            if (args.size() < 2) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol(name));
            }
            ObjPtr last = ObjMaker::nil();
            for (size_t i = 0; i < args.size(); i++) {
                ObjPtr v = eval(args[i], env, level + 1);
                if (v->kind == Kind::VOID) {
                    errorWithTarget("unbound condition", args[i]);
                }
                if (name == "and") {
                    if (v->kind == Kind::NIL) return ObjMaker::nil();
                    last = v;
                } else {
                    if (v->kind != Kind::NIL) return v;
                    last = v;
                }
            }
            if (name == "and") return last;
            return ObjMaker::nil();
        }
        if (name == "begin") {
            if (args.empty()) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol("begin"));
            }
            return evalSequence(args, env, level + 1);
        }
        if (name == "lambda") {
            if (args.size() < 2) {
                throw makeFormatError("LAMBDA", "lambda", whole);
            }
            ObjPtr paramsObj = args[0];
            if (!isProperList(paramsObj)) {
                throw makeFormatError("LAMBDA", "lambda", whole);
            }
            vector<ObjPtr> pv = listToVector(paramsObj);
            vector<string> pnames;
            for (auto& p : pv) {
                if (!symbolNonPrimitive(p)) {
                    throw makeFormatError("LAMBDA", "lambda", whole);
                }
                pnames.push_back(((SymbolObj*)p.get())->name);
            }
            shared_ptr<ProcObj> proc = make_shared<ProcObj>(ProcObj::PKind::CLOSURE, "lambda");
            proc->params = pnames;
            proc->body.assign(args.begin() + 1, args.end());
            proc->closureEnv = env;
            return proc;
        }
        if (name == "define") {
            if (level != 0) {
                throw EvalError("level of DEFINE");
            }
            if (args.size() < 2) {
                throw makeFormatError("DEFINE", "define", whole);
            }
            // function shorthand
            if (args[0]->kind == Kind::PAIR) {
                ObjPtr header = args[0];
                if (!isProperList(header)) {
                    throw makeFormatError("DEFINE", "define", whole);
                }
                vector<ObjPtr> hv = listToVector(header);
                if (hv.empty() || !symbolNonPrimitive(hv[0])) {
                    throw makeFormatError("DEFINE", "define", whole);
                }
                vector<string> pnames;
                for (size_t i = 1; i < hv.size(); i++) {
                    if (!symbolNonPrimitive(hv[i])) {
                        throw makeFormatError("DEFINE", "define", whole);
                    }
                    pnames.push_back(((SymbolObj*)hv[i].get())->name);
                }
                string fname = ((SymbolObj*)hv[0].get())->name;
                shared_ptr<ProcObj> proc = make_shared<ProcObj>(ProcObj::PKind::CLOSURE, fname);
                proc->params = pnames;
                proc->body.assign(args.begin() + 1, args.end());
                proc->closureEnv = globalEnv;
                globalEnv->vars[fname] = proc;
                if (verboseMode) out << fname << " defined\n";
                return ObjMaker::voidVal(true);
            } else if (args[0]->kind == Kind::SYMBOL) {
                if (args.size() != 2) {
                    throw makeFormatError("DEFINE", "define", whole);
                }
                if (!symbolNonPrimitive(args[0])) {
                    throw EvalError("DEFINE format", whole);
                }
                string vname = ((SymbolObj*)args[0].get())->name;
                ObjPtr val = eval(args[1], env, level + 1);
                if (val->kind == Kind::VOID) {
                    errorWithTarget("no return value", args[1]);
                }
                globalEnv->vars[vname] = val;
                if (verboseMode) out << vname << " defined\n";
                return ObjMaker::voidVal(true);
            } else {
                throw makeFormatError("DEFINE", "define", whole);
            }
        }
        if (name == "set!") {
            if (args.size() != 2) {
                throw makeFormatError("SET!", "set!", whole);
            }
            if (!symbolNonPrimitive(args[0])) {
                throw makeFormatError("SET!", "set!", whole);
            }
            string vname = ((SymbolObj*)args[0].get())->name;
            ObjPtr val = eval(args[1], env, level + 1);
            if (val->kind == Kind::VOID) {
                errorWithTarget("no return value", args[1]);
            }
            shared_ptr<Env> e = env;
            bool found = false;
            while (e) {
                if (!e->isCallFrame || e.get() == currentCallFrame.get()) {
                    auto it = e->vars.find(vname);
                    if (it != e->vars.end()) {
                        it->second = val;
                        found = true;
                        break;
                    }
                }
                e = e->parent;
            }
            if (!found) {
                globalEnv->vars[vname] = val;
            }
            return val;
        }
        if (name == "let") {
            if (args.size() < 2) {
                throw makeFormatError("LET", "let", whole);
            }
            if (args[0]->kind != Kind::NIL && args[0]->kind != Kind::PAIR) {
                throw makeFormatError("LET", "let", whole);
            }
            if (!isProperList(args[0])) {
                throw makeFormatError("LET", "let", whole);
            }
            vector<ObjPtr> pairs = listToVector(args[0]);
            vector<pair<string, ObjPtr>> bindings;
            for (auto& pe : pairs) {
                if (pe->kind != Kind::PAIR || !isProperList(pe)) {
                    throw makeFormatError("LET", "let", whole);
                }
                vector<ObjPtr> pv = listToVector(pe);
                if (pv.size() != 2 || !symbolNonPrimitive(pv[0])) {
                    throw makeFormatError("LET", "let", whole);
                }
                bindings.push_back({((SymbolObj*)pv[0].get())->name, pv[1]});
            }
            shared_ptr<Env> letEnv = make_shared<Env>(env);
            vector<ObjPtr> bindingVals;
            bindingVals.reserve(bindings.size());
            for (auto& b : bindings) {
                ObjPtr val = eval(b.second, letEnv, level + 1);
                if (val->kind == Kind::VOID) {
                    errorWithTarget("no return value", b.second);
                }
                bindingVals.push_back(val);
            }
            for (size_t i = 0; i < bindings.size(); i++) {
                letEnv->vars[bindings[i].first] = bindingVals[i];
            }
            ObjPtr res = ObjMaker::voidVal(false);
            for (size_t i = 1; i < args.size(); i++) {
                res = eval(args[i], letEnv, level + 1);
            }
            return res;
        }
        if (name == "clean-environment") {
            if (level != 0) {
                throw EvalError("level of CLEAN-ENVIRONMENT");
            }
            if (!args.empty()) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol("clean-environment"));
            }
            globalEnv->vars.clear();
            if (verboseMode) out << "environment cleaned\n";
            return ObjMaker::voidVal(true);
        }
        if (name == "exit") {
            if (level != 0) {
                throw EvalError("level of EXIT");
            }
            if (!args.empty()) {
                errorWithTarget("incorrect number of arguments", ObjMaker::makeSymbol("exit"));
            }
            exitFlag = true;
            return ObjMaker::voidVal(true);
        }
        return ObjMaker::nil();
    }

    void printEvalError(const EvalError& e) {
        if (e.hasTarget) {
            printer.printWithPrefix("ERROR (" + e.text + ") : ", e.target);
        } else {
            out << "ERROR (" << e.text << ")\n";
        }
    }

    void run() {
        out << "Welcome to OurScheme!\n";
        while (true) {
            out << "\n> ";
            ReadOutcome ro = reader.readTopLevel();
            if (!ro.success) {
                out << ro.mainMsg;
                if (ro.eof) {
                    break;
                }
                out << "\n";
                continue;
            }
            ObjPtr sexp = ro.value;
#if PROJECT == 1
            if (isExactExit(sexp)) {
                break;
            }
            printer.printTop(sexp, true);
#else
            if (isExactExit(sexp)) {
                break;
            }
            try {
                exitFlag = false;
                ObjPtr res = eval(sexp, globalEnv, 0);
                if (exitFlag) {
                    break;
                }
                if (res && res->kind == Kind::VOID) {
                    VoidObj* vo = (VoidObj*)res.get();
                    if (!vo->suppressTopError) {
                        printer.printWithPrefix("ERROR (no return value) : ", sexp);
                    }
                } else {
                    printer.printTop(res, true);
                }
            } catch (EvalError& ee) {
                printEvalError(ee);
            }
#endif
        }
        out << "\nThanks for using OurScheme!\n";
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    std::string all((std::istreambuf_iterator<char>(cin)), std::istreambuf_iterator<char>());
    // Normalize CRLF
    string normalized;
    normalized.reserve(all.size());
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i] == '\r') {
            if (i + 1 < all.size() && all[i + 1] == '\n') continue;
            normalized.push_back('\n');
        } else {
            normalized.push_back(all[i]);
        }
    }
    // Discard the first line (test number)
    size_t nl = normalized.find('\n');
    string rest;
    if (nl == string::npos) rest = "";
    else rest = normalized.substr(nl + 1);

    Interpreter interp(cout);
    interp.cs.setData(rest);
    interp.run();
    return 0;
}
