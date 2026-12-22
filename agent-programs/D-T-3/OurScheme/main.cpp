#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <set>

#ifndef OURSCHEME_MODE
#define OURSCHEME_MODE 2
#endif
#ifndef OURSCHEME_PROJECT
#define OURSCHEME_PROJECT 3
#endif

namespace ourscheme {

enum class SexpType { NIL, BOOL, INT, DOUBLE, STRING, SYMBOL, PAIR, PROCEDURE, ERROROBJ, NOVALUE };

struct Sexp;
struct Procedure;
using SP = std::shared_ptr<Sexp>;
using ProcPtr = std::shared_ptr<Procedure>;

struct Sexp {
    SexpType type;
    bool bval = false;
    long long ival = 0;
    double dval = 0.0;
    std::string sval;
    SP car, cdr;
    ProcPtr proc;
    Sexp(SexpType t) : type(t) {}
};

class SexpFactory {
public:
    static SP nil() { return std::make_shared<Sexp>(SexpType::NIL); }
    static SP boolean(bool b) {
        if (!b) return nil();
        auto p = std::make_shared<Sexp>(SexpType::BOOL);
        p->bval = true;
        return p;
    }
    static SP integer(long long v) {
        auto p = std::make_shared<Sexp>(SexpType::INT);
        p->ival = v;
        return p;
    }
    static SP real(double v) {
        auto p = std::make_shared<Sexp>(SexpType::DOUBLE);
        p->dval = v;
        return p;
    }
    static SP string(const std::string& s) {
        auto p = std::make_shared<Sexp>(SexpType::STRING);
        p->sval = s;
        return p;
    }
    static SP symbol(const std::string& s) {
        auto p = std::make_shared<Sexp>(SexpType::SYMBOL);
        p->sval = s;
        return p;
    }
    static SP pair(SP a, SP d) {
        auto p = std::make_shared<Sexp>(SexpType::PAIR);
        p->car = a;
        p->cdr = d;
        return p;
    }
    static SP procedure(const std::string& displayName, const ProcPtr& pr) {
        auto p = std::make_shared<Sexp>(SexpType::PROCEDURE);
        p->sval = displayName;
        p->proc = pr;
        return p;
    }
    static SP errorObject(const std::string& msg) {
        auto p = std::make_shared<Sexp>(SexpType::ERROROBJ);
        p->sval = msg;
        return p;
    }
    static SP noValue() {
        static SP nv = std::make_shared<Sexp>(SexpType::NOVALUE);
        return nv;
    }
};

class ParseError : public std::runtime_error {
public:
    bool fatalEof = false;
    ParseError(const std::string& s, bool eof = false) : std::runtime_error(s), fatalEof(eof) {}
};

struct Token {
    enum Kind { END, LPAREN, RPAREN, DOT, QUOTE, ATOM, STRING, BAD } kind = END;
    std::string text;
    int line = 1;
    int col = 1;
};

class Reader {
    std::string src;
    size_t pos = 0;
    int lineCount = 1;
    int col = 1;
    bool started = false;

    char peek(size_t off = 0) const {
        return pos + off < src.size() ? src[pos + off] : '\0';
    }
    char get() {
        char c = src[pos++];
        if (c == '\n') { lineCount++; col = 1; }
        else col++;
        return c;
    }
    void beginExpr() {
        lineCount = 1;
        col = 1;
        started = true;
    }
    int reportLine() const { return lineCount < 1 ? 1 : lineCount; }

    bool isDelimiter(char c) const {
        return c == '\0' || std::isspace(static_cast<unsigned char>(c)) ||
               c == '(' || c == ')' || c == ';' || c == '"' || c == '\'';
    }

    void skipWhiteAndComments() {
        while (pos < src.size()) {
            char c = peek();
            if (std::isspace(static_cast<unsigned char>(c))) {
                get();
            } else if (c == ';') {
                while (pos < src.size() && peek() != '\n') get();
            } else break;
        }
    }

    static bool parseNumber(const std::string& text, SP& out) {
        if (text.empty()) return false;
        size_t i = 0;
        if (text[i] == '+' || text[i] == '-') i++;
        if (i >= text.size()) return false;
        bool hasDigit = false, hasDot = false;
        for (; i < text.size(); ++i) {
            char c = text[i];
            if (std::isdigit(static_cast<unsigned char>(c))) hasDigit = true;
            else if (c == '.' && !hasDot) hasDot = true;
            else return false;
        }
        if (!hasDigit) return false;
        if (!hasDot) {
            try {
                size_t idx = 0;
                long long v = std::stoll(text, &idx, 10);
                if (idx != text.size()) return false;
                out = SexpFactory::integer(v);
                return true;
            } catch (...) { return false; }
        }
        try {
            size_t idx = 0;
            double v = std::stod(text, &idx);
            if (idx != text.size()) return false;
            out = SexpFactory::real(v);
            return true;
        } catch (...) { return false; }
    }

    SP makeAtom(const std::string& text) {
        SP n;
        if (parseNumber(text, n)) return n;
        if (text == "nil") return SexpFactory::nil();
        if (text == "#t" || text == "t") return SexpFactory::boolean(true);
        if (text == "#f") return SexpFactory::nil();
        return SexpFactory::symbol(text);
    }

    Token nextToken() {
        skipWhiteAndComments();
        Token t;
        if (pos >= src.size()) {
            t.kind = Token::END;
            t.line = reportLine();
            t.col = col;
            return t;
        }
        t.line = reportLine();
        t.col = col;
        char c = peek();
        if (c == '(') { get(); t.kind = Token::LPAREN; t.text = "("; return t; }
        if (c == ')') { get(); t.kind = Token::RPAREN; t.text = ")"; return t; }
        if (c == '\'') { get(); t.kind = Token::QUOTE; t.text = "'"; return t; }
        if (c == '"') {
            get();
            std::string val;
            while (pos < src.size()) {
                char d = peek();
                if (d == '"') { get(); t.kind = Token::STRING; t.text = val; return t; }
                if (d == '\n') {
                    std::ostringstream os;
                    os << "ERROR (no closing quote) : END-OF-LINE encountered at Line "
                       << reportLine() << " Column " << col;
                    throw ParseError(os.str(), false);
                }
                if (d == '\\') {
                    get();
                    if (pos >= src.size()) break;
                    char e = get();
                    if (e == 'n') val.push_back('\n');
                    else if (e == 't') val.push_back('\t');
                    else if (e == '"') val.push_back('"');
                    else if (e == '\\') val.push_back('\\');
                    else { val.push_back('\\'); val.push_back(e); }
                } else {
                    val.push_back(get());
                }
            }
            std::ostringstream os;
            os << "ERROR (no closing quote) : END-OF-LINE encountered at Line "
               << reportLine() << " Column " << col;
            throw ParseError(os.str(), false);
        }
        std::string atom;
        while (!isDelimiter(peek())) atom.push_back(get());
        if (atom == ".") { t.kind = Token::DOT; t.text = "."; return t; }
        t.kind = Token::ATOM;
        t.text = atom;
        return t;
    }

    SP parseAfterToken(const Token& tok) {
        switch (tok.kind) {
            case Token::END: {
                std::ostringstream os;
                os << "ERROR (no more input) : END-OF-FILE encountered";
                throw ParseError(os.str(), true);
            }
            case Token::LPAREN:
                return parseListRest();
            case Token::QUOTE: {
                Token nt = nextToken();
                SP inner = parseAfterToken(nt);
                return SexpFactory::pair(SexpFactory::symbol("quote"),
                                         SexpFactory::pair(inner, SexpFactory::nil()));
            }
            case Token::ATOM:
                return makeAtom(tok.text);
            case Token::STRING:
                return SexpFactory::string(tok.text);
            case Token::DOT:
            case Token::RPAREN:
            default: {
                std::ostringstream os;
                os << "ERROR (unexpected token) : atom or '(' expected when token at Line "
                   << tok.line << " Column " << tok.col << " is >>" << tok.text << "<<";
                throw ParseError(os.str(), false);
            }
        }
    }

    SP parseListRest() {
        Token t = nextToken();
        if (t.kind == Token::RPAREN) return SexpFactory::nil();
        if (t.kind == Token::END) {
            throw ParseError("ERROR (no more input) : END-OF-FILE encountered", true);
        }
        std::vector<SP> elems;
        SP tail = SexpFactory::nil();
        bool dotted = false;
        while (true) {
            SP elem = parseAfterToken(t);
            if (dotted) {
                tail = elem;
            } else {
                elems.push_back(elem);
            }
            t = nextToken();
            if (t.kind == Token::RPAREN) {
                if (dotted) {
                    // A dotted pair has already read its tail.
                }
                break;
            }
            if (t.kind == Token::DOT) {
                if (dotted) {
                    std::ostringstream os;
                    os << "ERROR (unexpected token) : ')' expected when token at Line "
                       << t.line << " Column " << t.col << " is >>" << t.text << "<<";
                    throw ParseError(os.str(), false);
                }
                dotted = true;
                t = nextToken();
                if (t.kind == Token::RPAREN || t.kind == Token::DOT || t.kind == Token::END) {
                    if (t.kind == Token::END) {
                        throw ParseError("ERROR (no more input) : END-OF-FILE encountered", true);
                    }
                    std::ostringstream os;
                    os << "ERROR (unexpected token) : atom or '(' expected when token at Line "
                       << t.line << " Column " << t.col << " is >>" << t.text << "<<";
                    throw ParseError(os.str(), false);
                }
                continue;
            }
            if (t.kind == Token::END) {
                throw ParseError("ERROR (no more input) : END-OF-FILE encountered", true);
            }
            if (dotted) {
                std::ostringstream os;
                os << "ERROR (unexpected token) : ')' expected when token at Line "
                   << t.line << " Column " << t.col << " is >>" << t.text << "<<";
                throw ParseError(os.str(), false);
            }
        }
        SP result = tail;
        for (int i = static_cast<int>(elems.size()) - 1; i >= 0; --i) {
            result = SexpFactory::pair(elems[i], result);
        }
        return result;
    }

public:
    explicit Reader(const std::string& s) : src(s) {}

    SP readOne() {
        beginExpr();
        Token t = nextToken();
        return parseAfterToken(t);
    }

    void discardRestOfLine() {
        while (pos < src.size() && peek() != '\n') get();
        if (pos < src.size() && peek() == '\n') get();
    }

    void finishExpressionLine() {
        size_t save = pos;
        int saveLine = lineCount;
        int saveCol = col;
        while (pos < src.size() && (peek() == ' ' || peek() == '\t' || peek() == '\r')) get();
        if (pos < src.size() && peek() == ';') {
            while (pos < src.size() && peek() != '\n') get();
        }
        if (pos < src.size() && peek() == '\n') get();
        else {
            pos = save;
            lineCount = saveLine;
            col = saveCol;
        }
    }

    bool atEnd() {
        size_t save = pos;
        skipWhiteAndComments();
        bool e = pos >= src.size();
        pos = save;
        return e;
    }
};

class Printer {
public:
    static std::string formatDouble(double v) {
        std::ostringstream os;
        os << std::fixed << std::setprecision(3) << v;
        return os.str();
    }
    static std::string atomString(const SP& s) {
        switch (s->type) {
            case SexpType::NIL: return "nil";
            case SexpType::BOOL: return s->bval ? "#t" : "nil";
            case SexpType::INT: return std::to_string(s->ival);
            case SexpType::DOUBLE: return formatDouble(s->dval);
            case SexpType::STRING: return "\"" + s->sval + "\"";
            case SexpType::SYMBOL: return s->sval;
            case SexpType::PROCEDURE: return "#<procedure " + s->sval + ">";
            case SexpType::ERROROBJ: return "\"" + s->sval + "\"";
            case SexpType::NOVALUE: return "";
            default: return "";
        }
    }
    static void printPair(const SP& s, int indent, std::ostringstream& os) {
        os << "(";
        SP cur = s;
        bool first = true;
        while (cur->type == SexpType::PAIR) {
            if (first) {
                os << " ";
                printAt(cur->car, indent + 2, os);
                first = false;
            } else {
                os << "\n" << std::string(indent + 2, ' ');
                printAt(cur->car, indent + 2, os);
            }
            cur = cur->cdr;
        }
        if (cur->type != SexpType::NIL) {
            os << "\n" << std::string(indent + 2, ' ') << ".";
            os << "\n" << std::string(indent + 2, ' ');
            printAt(cur, indent + 2, os);
        }
        os << "\n" << std::string(indent, ' ') << ")";
    }
    static void printAt(const SP& s, int indent, std::ostringstream& os) {
        if (s->type == SexpType::PAIR) printPair(s, indent, os);
        else os << atomString(s);
    }
    static std::string toString(const SP& s) {
        std::ostringstream os;
        printAt(s, 0, os);
        return os.str();
    }
    static bool isExitForm(const SP& s) {
        return s && s->type == SexpType::PAIR && s->car && s->car->type == SexpType::SYMBOL &&
               s->car->sval == "exit" && s->cdr && s->cdr->type == SexpType::NIL;
    }
};

#if OURSCHEME_MODE == 2

class SchemeError : public std::runtime_error {
public:
    explicit SchemeError(const std::string& s) : std::runtime_error(s) {}
};

class ExitSignal {};

struct Environment {
    std::shared_ptr<Environment> parent;
    std::unordered_map<std::string, SP> vars;
    explicit Environment(std::shared_ptr<Environment> p = nullptr) : parent(std::move(p)) {}

    SP lookup(const std::string& name) const {
        auto it = vars.find(name);
        if (it != vars.end()) return it->second;
        if (parent) return parent->lookup(name);
        return nullptr;
    }
    bool assign(const std::string& name, const SP& val) {
        auto it = vars.find(name);
        if (it != vars.end()) { it->second = val; return true; }
        if (parent) return parent->assign(name, val);
        return false;
    }
    void define(const std::string& name, const SP& val) { vars[name] = val; }
};

struct Procedure {
    bool primitive = true;
    std::string name;
    int minArgs = 0;
    int maxArgs = 0;
    std::function<SP(const std::vector<SP>&, const std::shared_ptr<Environment>&)> fn;
    std::vector<std::string> params;
    bool variadic = false;
    std::string restName;
    std::vector<SP> body;
    std::shared_ptr<Environment> closure;
};

class Interpreter {
    Reader& reader;
    std::shared_ptr<Environment> global;
    std::unordered_set<std::string> primitiveNames;
    bool verboseMode = true;

    static bool isSymbol(const SP& s, const std::string& name) {
        return s && s->type == SexpType::SYMBOL && s->sval == name;
    }
    static SP truth(bool b) { return SexpFactory::boolean(b); }
    static SP nil() { return SexpFactory::nil(); }

    bool toProperVector(const SP& p, std::vector<SP>& out) const {
        out.clear();
        SP cur = p;
        while (cur && cur->type == SexpType::PAIR) {
            out.push_back(cur->car);
            cur = cur->cdr;
        }
        return cur && cur->type == SexpType::NIL;
    }

    std::vector<SP> listToVector(const SP& p, bool allowImproper = false) const {
        std::vector<SP> v;
        SP cur = p;
        while (cur && cur->type == SexpType::PAIR) {
            v.push_back(cur->car);
            cur = cur->cdr;
        }
        if (cur && cur->type != SexpType::NIL) {
            if (allowImproper) v.push_back(cur);
            else throw SchemeError("ERROR (non-list) : " + Printer::toString(p));
        }
        return v;
    }

    [[noreturn]] void typeError(const std::string& op, const SP& val) const {
        throw SchemeError("ERROR (" + op + " with incorrect argument type) : " + Printer::toString(val));
    }

    bool isReservedName(const std::string& name) const {
        static const std::unordered_set<std::string> reserved = {
            "quote", "define", "lambda", "if", "begin", "and", "or", "cond", "let", "set!",
            "clean-environment", "exit",
            "cons", "car", "cdr", "list", "not", "atom?", "null?", "pair?", "list?",
            "number?", "integer?", "real?", "symbol?", "string?", "boolean?", "equal?", "eqv?", "eq?",
            "+", "-", "*", "/", "<", "<=", ">", ">=", "=",
            "string-append", "string<?", "string<=?", "string>?", "string>=?", "string=?",
            "symbol->string", "string->symbol", "number->string",
            "display-string", "newline", "read", "eval", "apply",
            "create-error-object", "error", "error-object?",
            "write", "verbose", "verbose?"
        };
        return reserved.count(name) != 0;
    }

    [[noreturn]] void defineFormatError(const SP& form) const {
        throw SchemeError("ERROR (DEFINE format) : " + Printer::toString(form));
    }

    bool eqvValues(const SP& a, const SP& b) const {
        if (a.get() == b.get()) return true;
        if (a->type == SexpType::PROCEDURE && b->type == SexpType::PROCEDURE) return a->proc == b->proc;
        if (a->type == SexpType::PAIR || b->type == SexpType::PAIR) return false;
        if (a->type == SexpType::STRING && b->type == SexpType::STRING) return false;
        return equalValues(a, b);
    }

    static SP makeProperList(const std::vector<SP>& elems) {
        SP result = nil();
        for (int i = static_cast<int>(elems.size()) - 1; i >= 0; --i) {
            result = SexpFactory::pair(elems[i], result);
        }
        return result;
    }

    void expectArgs(const std::vector<SP>& args, int minA, int maxA, const std::string& name) const {
        if (static_cast<int>(args.size()) < minA || (maxA >= 0 && static_cast<int>(args.size()) > maxA)) {
            throw SchemeError("ERROR (incorrect number of arguments) : " + name);
        }
    }

    double toDouble(const SP& s, const std::string& who) const {
        if (s->type == SexpType::INT) return static_cast<double>(s->ival);
        if (s->type == SexpType::DOUBLE) return s->dval;
        throw SchemeError("ERROR (type error) : " + who + " expects a number, got " + Printer::toString(s));
    }
    long long toInt(const SP& s, const std::string& who) const {
        if (s->type == SexpType::INT) return s->ival;
        throw SchemeError("ERROR (type error) : " + who + " expects an integer, got " + Printer::toString(s));
    }
    bool isNumber(const SP& s) const {
        return s->type == SexpType::INT || s->type == SexpType::DOUBLE;
    }
    bool isTruthy(const SP& s) const {
        return s && s->type != SexpType::NIL;
    }
    bool isNoValue(const SP& s) const {
        return s && s->type == SexpType::NOVALUE;
    }
    bool equalValues(const SP& a, const SP& b) const {
        if (a->type != b->type) {
            if (isNumber(a) && isNumber(b)) return toDouble(a, "equal?") == toDouble(b, "equal?");
            return false;
        }
        switch (a->type) {
            case SexpType::NIL: return true;
            case SexpType::BOOL: return a->bval == b->bval;
            case SexpType::INT: return a->ival == b->ival;
            case SexpType::DOUBLE: return a->dval == b->dval;
            case SexpType::STRING: return a->sval == b->sval;
            case SexpType::SYMBOL: return a->sval == b->sval;
            case SexpType::PROCEDURE: return a->proc == b->proc;
            case SexpType::ERROROBJ: return a->sval == b->sval;
            case SexpType::NOVALUE: return true;
            case SexpType::PAIR:
                return equalValues(a->car, b->car) && equalValues(a->cdr, b->cdr);
        }
        return false;
    }

    SP evalSequence(const std::vector<SP>& exprs, const std::shared_ptr<Environment>& env) {
        SP result = nil();
        for (const auto& e : exprs) result = eval(e, env);
        return result;
    }

    void parseParamList(const SP& params, std::vector<std::string>& names, bool& variadic, std::string& restName) {
        variadic = false;
        restName.clear();
        if (!params) return;
        if (params->type == SexpType::SYMBOL) {
            variadic = true;
            restName = params->sval;
            return;
        }
        SP cur = params;
        while (cur->type == SexpType::PAIR) {
            if (!cur->car || cur->car->type != SexpType::SYMBOL)
                throw SchemeError("ERROR (syntax error) : parameter must be a symbol");
            names.push_back(cur->car->sval);
            cur = cur->cdr;
        }
        if (cur->type == SexpType::SYMBOL) {
            variadic = true;
            restName = cur->sval;
        } else if (cur->type != SexpType::NIL) {
            throw SchemeError("ERROR (syntax error) : bad parameter list");
        }
    }

    SP makeUserProcedure(const std::string& name, const SP& paramList, const std::vector<SP>& body,
                         const std::shared_ptr<Environment>& env) {
        auto pr = std::make_shared<Procedure>();
        pr->primitive = false;
        pr->name = name;
        parseParamList(paramList, pr->params, pr->variadic, pr->restName);
        pr->body = body;
        pr->closure = env;
        pr->minArgs = static_cast<int>(pr->params.size());
        pr->maxArgs = pr->variadic ? -1 : pr->minArgs;
        return SexpFactory::procedure(name, pr);
    }

    SP applyProcedure(const SP& procVal, const std::vector<SP>& args, const std::shared_ptr<Environment>& env) {
        if (!procVal || procVal->type != SexpType::PROCEDURE || !procVal->proc) {
            throw SchemeError("ERROR (attempt to apply non-function) : " + Printer::toString(procVal));
        }
        auto pr = procVal->proc;
        if (pr->primitive) {
            if (static_cast<int>(args.size()) < pr->minArgs ||
                (pr->maxArgs >= 0 && static_cast<int>(args.size()) > pr->maxArgs)) {
                throw SchemeError("ERROR (incorrect number of arguments) : " + pr->name);
            }
            return pr->fn(args, env);
        }
        if (static_cast<int>(args.size()) < pr->minArgs ||
            (pr->maxArgs >= 0 && static_cast<int>(args.size()) > pr->maxArgs)) {
            throw SchemeError("ERROR (incorrect number of arguments) : " + pr->name);
        }
        auto callEnv = std::make_shared<Environment>(global);
        for (size_t i = 0; i < pr->params.size(); ++i) callEnv->define(pr->params[i], args[i]);
        if (pr->variadic) {
            std::vector<SP> rest;
            for (size_t i = pr->params.size(); i < args.size(); ++i) rest.push_back(args[i]);
            callEnv->define(pr->restName, makeProperList(rest));
        }
        return evalSequence(pr->body, callEnv);
    }

    std::string evalDefine(const SP& form, const std::shared_ptr<Environment>& env) {
        std::vector<SP> args;
        if (!toProperVector(form->cdr, args))
            throw SchemeError("ERROR (non-list) : " + Printer::toString(form));
        if (args.size() < 2) defineFormatError(form);
        if (args[0]->type == SexpType::PAIR) {
            SP target = args[0];
            std::vector<SP> sig;
            if (!toProperVector(target, sig) || sig.empty() || sig[0]->type != SexpType::SYMBOL)
                defineFormatError(form);
            std::string name = sig[0]->sval;
            if (isReservedName(name)) defineFormatError(form);
            for (size_t i = 1; i < sig.size(); ++i) {
                if (sig[i]->type != SexpType::SYMBOL) defineFormatError(form);
            }
            std::vector<SP> body(args.begin() + 1, args.end());
            SP proc = makeUserProcedure(name, target->cdr, body, env);
            env->define(name, proc);
            return name;
        }
        if (args[0]->type != SexpType::SYMBOL || args.size() != 2) defineFormatError(form);
        std::string name = args[0]->sval;
        if (isReservedName(name)) defineFormatError(form);
        SP val = eval(args[1], env);
        if (isNoValue(val))
            throw SchemeError("ERROR (no return value) : " + Printer::toString(args[1]));
        env->define(name, val);
        return name;
    }

    SP evalSpecial(const std::string& name, const SP& form, const std::shared_ptr<Environment>& env, bool& handled) {
        handled = true;
        std::vector<SP> args;
        toProperVector(form->cdr, args);
        if (name == "quote") {
            expectArgs(args, 1, 1, "quote");
            return args[0];
        }
        if (name == "define") {
            throw SchemeError("ERROR (level of DEFINE)");
        }
        if (name == "lambda") {
            if (args.size() < 2) throw SchemeError("ERROR (LAMBDA format) : " + Printer::toString(form));
            std::vector<SP> params;
            if (!toProperVector(args[0], params))
                throw SchemeError("ERROR (LAMBDA format) : " + Printer::toString(form));
            for (const auto& p : params) {
                if (p->type != SexpType::SYMBOL)
                    throw SchemeError("ERROR (LAMBDA format) : " + Printer::toString(form));
            }
            std::vector<SP> body(args.begin() + 1, args.end());
            return makeUserProcedure("lambda", args[0], body, env);
        }
        if (name == "if") {
            expectArgs(args, 2, 3, "if");
            SP cond = eval(args[0], env);
            if (isNoValue(cond))
                throw SchemeError("ERROR (unbound condition) : " + Printer::toString(args[0]));
            if (isTruthy(cond)) return eval(args[1], env);
            if (args.size() == 3) return eval(args[2], env);
            return SexpFactory::noValue();
        }
        if (name == "begin") {
            expectArgs(args, 1, -1, "begin");
            return evalSequence(args, env);
        }
        if (name == "and") {
            SP result = truth(true);
            for (const auto& a : args) {
                result = eval(a, env);
                if (isNoValue(result))
                    throw SchemeError("ERROR (unbound condition) : " + Printer::toString(a));
                if (!isTruthy(result)) return result;
            }
            return result;
        }
        if (name == "or") {
            SP result = nil();
            for (const auto& a : args) {
                result = eval(a, env);
                if (isNoValue(result))
                    throw SchemeError("ERROR (unbound condition) : " + Printer::toString(a));
                if (isTruthy(result)) return result;
            }
            return result;
        }
        if (name == "cond") {
            std::vector<std::vector<SP>> clauses;
            if (args.empty()) throw SchemeError("ERROR (COND format) : " + Printer::toString(form));
            for (const auto& clause : args) {
                std::vector<SP> parts;
                if (!toProperVector(clause, parts) || parts.size() < 2)
                    throw SchemeError("ERROR (COND format) : " + Printer::toString(form));
                clauses.push_back(parts);
            }
            for (size_t i = 0; i < clauses.size(); ++i) {
                const auto& parts = clauses[i];
                bool match = false;
                if (i + 1 == clauses.size() && parts[0]->type == SexpType::SYMBOL && parts[0]->sval == "else") {
                    match = true;
                } else {
                    SP t = eval(parts[0], env);
                    if (isNoValue(t))
                        throw SchemeError("ERROR (unbound condition) : " + Printer::toString(parts[0]));
                    match = isTruthy(t);
                }
                if (match) {
                    SP result = nil();
                    for (size_t j = 1; j < parts.size(); ++j) result = eval(parts[j], env);
                    return result;
                }
            }
            return SexpFactory::noValue();
        }
        if (name == "let") {
            if (args.size() < 2) throw SchemeError("ERROR (LET format) : " + Printer::toString(form));
            std::vector<SP> bindings;
            if (!toProperVector(args[0], bindings))
                throw SchemeError("ERROR (LET format) : " + Printer::toString(form));
            std::vector<std::vector<SP>> parsed;
            for (const auto& b : bindings) {
                std::vector<SP> pair;
                if (!toProperVector(b, pair) || pair.size() != 2 || pair[0]->type != SexpType::SYMBOL ||
                    isReservedName(pair[0]->sval))
                    throw SchemeError("ERROR (LET format) : " + Printer::toString(form));
                parsed.push_back(pair);
            }
            std::vector<std::pair<std::string, SP>> vals;
            for (const auto& pair : parsed) {
                SP v = eval(pair[1], env);
                if (isNoValue(v))
                    throw SchemeError("ERROR (no return value) : " + Printer::toString(pair[1]));
                vals.emplace_back(pair[0]->sval, v);
            }
            auto letEnv = std::make_shared<Environment>(env);
            for (auto& kv : vals) letEnv->define(kv.first, kv.second);
            std::vector<SP> body(args.begin() + 1, args.end());
            return evalSequence(body, letEnv);
        }
        if (name == "set!") {
            expectArgs(args, 2, 2, "set!");
            if (args[0]->type != SexpType::SYMBOL)
                throw SchemeError("ERROR (set! format) : ");
            SP val = eval(args[1], env);
            if (isNoValue(val))
                throw SchemeError("ERROR (unbound parameter) : " + Printer::toString(args[1]));
            if (!env->assign(args[0]->sval, val)) global->define(args[0]->sval, val);
            return val;
        }
        handled = false;
        return nil();
    }

    SP eval(const SP& expr, const std::shared_ptr<Environment>& env, bool topExpr = false) {
        if (!expr) return nil();
        switch (expr->type) {
            case SexpType::NIL:
            case SexpType::BOOL:
            case SexpType::INT:
            case SexpType::DOUBLE:
            case SexpType::STRING:
            case SexpType::PROCEDURE:
            case SexpType::ERROROBJ:
            case SexpType::NOVALUE:
                return expr;
            case SexpType::SYMBOL: {
                SP v = env->lookup(expr->sval);
                if (!v) throw SchemeError("ERROR (unbound symbol) : " + expr->sval);
                return v;
            }
            case SexpType::PAIR: {
                std::vector<SP> argExprs;
                if (!toProperVector(expr->cdr, argExprs))
                    throw SchemeError("ERROR (non-list) : " + Printer::toString(expr));
                if (expr->car && expr->car->type == SexpType::SYMBOL) {
                    const std::string& nm = expr->car->sval;
                    if (!topExpr && nm == "exit") throw SchemeError("ERROR (level of EXIT)");
                    if (!topExpr && nm == "clean-environment") throw SchemeError("ERROR (level of CLEAN-ENVIRONMENT)");
                    if (!topExpr && nm == "define") throw SchemeError("ERROR (level of DEFINE)");
                    bool handled = false;
                    SP r = evalSpecial(nm, expr, env, handled);
                    if (handled) return r;
                }
                SP procVal = eval(expr->car, env);
                if (isNoValue(procVal))
                    throw SchemeError("ERROR (no return value) : " + Printer::toString(expr->car));
                if (!procVal || procVal->type != SexpType::PROCEDURE || !procVal->proc) {
                    throw SchemeError("ERROR (attempt to apply non-function) : " + Printer::toString(procVal));
                }
                auto pr = procVal->proc;
                if (static_cast<int>(argExprs.size()) < pr->minArgs ||
                    (pr->maxArgs >= 0 && static_cast<int>(argExprs.size()) > pr->maxArgs)) {
                    throw SchemeError("ERROR (incorrect number of arguments) : " + pr->name);
                }
                std::vector<SP> argVals;
                argVals.reserve(argExprs.size());
                for (const auto& e : argExprs) {
                    SP v = eval(e, env);
                    if (isNoValue(v)) {
#if OURSCHEME_PROJECT == 2
                        throw SchemeError("ERROR (no return value) : " + Printer::toString(e));
#else
                        throw SchemeError("ERROR (unbound parameter) : " + Printer::toString(e));
#endif
                    }
                    argVals.push_back(v);
                }
                return applyProcedure(procVal, argVals, env);
            }
        }
        return nil();
    }

    SP numResult(bool useDouble, long long i, double d) const {
        return useDouble ? SexpFactory::real(d) : SexpFactory::integer(i);
    }

    void registerPrimitive(const std::string& name, int minA, int maxA,
                           std::function<SP(const std::vector<SP>&, const std::shared_ptr<Environment>&)> fn) {
        auto pr = std::make_shared<Procedure>();
        pr->primitive = true;
        pr->name = name;
        pr->minArgs = minA;
        pr->maxArgs = maxA;
        pr->fn = std::move(fn);
        primitiveNames.insert(name);
        global->define(name, SexpFactory::procedure(name, pr));
    }

    void initGlobal() {
        global = std::make_shared<Environment>();
        registerPrimitive("cons", 2, 2, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::pair(a[0], a[1]);
        });
        auto carFn = [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) -> SP {
            if (a[0]->type != SexpType::PAIR)
                throw SchemeError("ERROR (car with incorrect argument type) : " + Printer::toString(a[0]));
            return a[0]->car;
        };
        auto cdrFn = [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) -> SP {
            if (a[0]->type != SexpType::PAIR)
                throw SchemeError("ERROR (cdr with incorrect argument type) : " + Printer::toString(a[0]));
            return a[0]->cdr;
        };
        registerPrimitive("car", 1, 1, carFn);
        registerPrimitive("cdr", 1, 1, cdrFn);
        registerPrimitive("list", 0, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return makeProperList(a);
        });
        registerPrimitive("not", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(!isTruthy(a[0]));
        });
        registerPrimitive("atom?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type != SexpType::PAIR);
        });
        registerPrimitive("null?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::NIL);
        });
        registerPrimitive("pair?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::PAIR);
        });
        registerPrimitive("list?", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            SP cur = a[0];
            while (cur->type == SexpType::PAIR) cur = cur->cdr;
            return SexpFactory::boolean(cur->type == SexpType::NIL);
        });
        registerPrimitive("number?", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(isNumber(a[0]));
        });
        registerPrimitive("integer?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::INT);
        });
        registerPrimitive("real?", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(isNumber(a[0]));
        });
        registerPrimitive("symbol?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::SYMBOL);
        });
        registerPrimitive("string?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::STRING);
        });
        registerPrimitive("boolean?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0]->type == SexpType::BOOL || a[0]->type == SexpType::NIL);
        });
        registerPrimitive("equal?", 2, 2, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(equalValues(a[0], a[1]));
        });
        registerPrimitive("eqv?", 2, 2, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(eqvValues(a[0], a[1]));
        });
        registerPrimitive("+", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            bool dbl = false;
            for (const auto& x : a) {
                if (!isNumber(x)) typeError("+", x);
                if (x->type == SexpType::DOUBLE) dbl = true;
            }
            if (dbl) { double r = 0; for (const auto& x : a) r += toDouble(x, "+"); return SexpFactory::real(r); }
            long long r = 0; for (const auto& x : a) r += x->ival; return SexpFactory::integer(r);
        });
        registerPrimitive("-", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            bool dbl = false;
            for (const auto& x : a) {
                if (!isNumber(x)) typeError("-", x);
                if (x->type == SexpType::DOUBLE) dbl = true;
            }
            if (dbl) {
                double r = toDouble(a[0], "-");
                for (size_t i = 1; i < a.size(); ++i) r -= toDouble(a[i], "-");
                return SexpFactory::real(r);
            }
            long long r = a[0]->ival;
            for (size_t i = 1; i < a.size(); ++i) r -= a[i]->ival;
            return SexpFactory::integer(r);
        });
        registerPrimitive("*", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            bool dbl = false;
            for (const auto& x : a) {
                if (!isNumber(x)) typeError("*", x);
                if (x->type == SexpType::DOUBLE) dbl = true;
            }
            if (dbl) { double r = 1; for (const auto& x : a) r *= toDouble(x, "*"); return SexpFactory::real(r); }
            long long r = 1; for (const auto& x : a) r *= x->ival; return SexpFactory::integer(r);
        });
        registerPrimitive("/", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            bool dbl = false;
            for (const auto& x : a) {
                if (!isNumber(x)) typeError("/", x);
                if (x->type == SexpType::DOUBLE) dbl = true;
            }
            if (dbl) {
                double r = toDouble(a[0], "/");
                for (size_t i = 1; i < a.size(); ++i) {
                    double d = toDouble(a[i], "/");
                    if (d == 0.0) throw SchemeError("ERROR (division by zero) : /");
                    r /= d;
                }
                return SexpFactory::real(r);
            }
            long long r = a[0]->ival;
            for (size_t i = 1; i < a.size(); ++i) {
                if (a[i]->ival == 0) throw SchemeError("ERROR (division by zero) : /");
                r /= a[i]->ival;
            }
            return SexpFactory::integer(r);
        });
        auto registerCmp = [this](const std::string& name, std::function<bool(double, double)> cmp,
                                  std::function<bool(long long, long long)> icmp) {
            registerPrimitive(name, 2, -1, [this, cmp, icmp, name](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
                bool dbl = false;
                for (const auto& x : a) {
                    if (!isNumber(x)) typeError(name, x);
                    if (x->type == SexpType::DOUBLE) dbl = true;
                }
                for (size_t i = 0; i + 1 < a.size(); ++i) {
                    bool ok = dbl ? cmp(toDouble(a[i], name), toDouble(a[i + 1], name))
                                  : icmp(a[i]->ival, a[i + 1]->ival);
                    if (!ok) return SexpFactory::nil();
                }
                return SexpFactory::boolean(true);
            });
        };
        registerCmp("<", [](double x, double y){ return x < y; }, [](long long x, long long y){ return x < y; });
        registerCmp("<=", [](double x, double y){ return x <= y; }, [](long long x, long long y){ return x <= y; });
        registerCmp(">", [](double x, double y){ return x > y; }, [](long long x, long long y){ return x > y; });
        registerCmp(">=", [](double x, double y){ return x >= y; }, [](long long x, long long y){ return x >= y; });
        registerCmp("=", [](double x, double y){ return x == y; }, [](long long x, long long y){ return x == y; });
        registerPrimitive("string-append", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            std::string r;
            for (const auto& x : a) {
                if (x->type != SexpType::STRING) typeError("string-append", x);
                r += x->sval;
            }
            return SexpFactory::string(r);
        });
        auto registerStrCmp = [this](const std::string& name, std::function<bool(const std::string&, const std::string&)> cmp) {
            registerPrimitive(name, 2, -1, [this, cmp, name](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
                for (const auto& x : a) {
                    if (x->type != SexpType::STRING) typeError(name, x);
                }
                for (size_t i = 0; i + 1 < a.size(); ++i) {
                    if (!cmp(a[i]->sval, a[i + 1]->sval)) return SexpFactory::nil();
                }
                return SexpFactory::boolean(true);
            });
        };
        registerStrCmp("string<?", [](const std::string& x, const std::string& y) { return x < y; });
        registerStrCmp("string>?", [](const std::string& x, const std::string& y) { return x > y; });
        registerStrCmp("string=?", [](const std::string& x, const std::string& y) { return x == y; });
        registerPrimitive("symbol->string", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            if (a[0]->type != SexpType::SYMBOL) throw SchemeError("ERROR (symbol->string with incorrect argument type) : " + Printer::toString(a[0]));
            return SexpFactory::string(a[0]->sval);
        });
        registerPrimitive("string->symbol", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            if (a[0]->type != SexpType::STRING) throw SchemeError("ERROR (string->symbol with incorrect argument type) : " + Printer::toString(a[0]));
            return SexpFactory::symbol(a[0]->sval);
        });
        registerPrimitive("number->string", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            if (a[0]->type == SexpType::INT) return SexpFactory::string(std::to_string(a[0]->ival));
            if (a[0]->type == SexpType::DOUBLE) return SexpFactory::string(Printer::formatDouble(a[0]->dval));
            typeError("number->string", a[0]);
        });
        registerPrimitive("display-string", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            if (a[0]->type == SexpType::STRING) std::cout << a[0]->sval;
            else std::cout << Printer::toString(a[0]);
            return SexpFactory::nil();
        });
        registerPrimitive("newline", 0, 0, [](const std::vector<SP>&, const std::shared_ptr<Environment>&) {
            std::cout << "\n";
            return SexpFactory::nil();
        });
        registerPrimitive("read", 0, 0, [this](const std::vector<SP>&, const std::shared_ptr<Environment>&) {
            try {
                return reader.readOne();
            } catch (const ParseError& e) {
                throw SchemeError(e.what());
            }
        });
        registerPrimitive("write", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            std::cout << Printer::toString(a[0]);
            return SexpFactory::nil();
        });
        registerPrimitive("verbose?", 0, 0, [this](const std::vector<SP>&, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(verboseMode);
        });
        registerPrimitive("verbose", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            verboseMode = isTruthy(a[0]);
            return SexpFactory::nil();
        });
        registerPrimitive("eval", 1, 1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>& env) {
            if (isDefineForm(a[0])) {
                std::string name = evalDefine(a[0], global);
                if (verboseMode) std::cout << name << " defined\n";
                return SexpFactory::symbol(name);
            }
            if (a[0] && a[0]->type == SexpType::PAIR && isSymbol(a[0]->car, "clean-environment"))
                clean();
            return eval(a[0], env);
        });
        registerPrimitive("apply", 2, -1, [this](const std::vector<SP>& a, const std::shared_ptr<Environment>& env) {
            SP procVal = a[0];
            std::vector<SP> callArgs;
            for (size_t i = 1; i + 1 < a.size(); ++i) callArgs.push_back(a[i]);
            std::vector<SP> last = listToVector(a.back());
            callArgs.insert(callArgs.end(), last.begin(), last.end());
            return applyProcedure(procVal, callArgs, env);
        });
        registerPrimitive("create-error-object", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::errorObject(a[0]->type == SexpType::STRING ? a[0]->sval : Printer::toString(a[0]));
        });
        registerPrimitive("error-object?", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) {
            return SexpFactory::boolean(a[0] && a[0]->type == SexpType::ERROROBJ);
        });
        registerPrimitive("error", 1, 1, [](const std::vector<SP>& a, const std::shared_ptr<Environment>&) -> SP {
            throw SchemeError(a[0]->type == SexpType::STRING ? a[0]->sval : Printer::toString(a[0]));
        });
        registerPrimitive("clean-environment", 0, 0, [this](const std::vector<SP>&, const std::shared_ptr<Environment>&) {
            initGlobal();
            return SexpFactory::nil();
        });
        registerPrimitive("exit", 0, 0, [](const std::vector<SP>&, const std::shared_ptr<Environment>&) -> SP {
            throw ExitSignal();
            return SexpFactory::nil();
        });
    }

public:
    explicit Interpreter(Reader& r) : reader(r) { initGlobal(); }

    void clean() { verboseMode = true; initGlobal(); }
    bool isVerbose() const { return verboseMode; }

    bool isDefineForm(const SP& s) const {
        return s && s->type == SexpType::PAIR && isSymbol(s->car, "define");
    }
    bool isCleanForm(const SP& s) const {
        return s && s->type == SexpType::PAIR && isSymbol(s->car, "clean-environment") &&
               s->cdr && s->cdr->type == SexpType::NIL;
    }
    bool isExitForm(const SP& s) const { return Printer::isExitForm(s); }

    std::string defineTop(const SP& form) { return evalDefine(form, global); }
    SP evalTop(const SP& form) { return eval(form, global, true); }
};

class SchemeEvaluatorRepl {
public:
    int run() {
        std::string first;
        if (std::getline(std::cin, first)) {}
        std::ostringstream buf;
        buf << std::cin.rdbuf();
        Reader reader(buf.str());
        Interpreter interp(reader);
        std::cout << "Welcome to OurScheme!\n";
        while (true) {
            std::cout << "\n> ";
            if (reader.atEnd()) {
                std::cout << "ERROR (no more input) : END-OF-FILE encountered";
                std::cout << "\nThanks for using OurScheme!\n";
                return 0;
            }
            try {
                SP s = reader.readOne();
                reader.finishExpressionLine();
                if (interp.isExitForm(s)) {
                    std::cout << "\nThanks for using OurScheme!\n";
                    return 0;
                }
                if (interp.isDefineForm(s)) {
                    std::string name = interp.defineTop(s);
                    if (interp.isVerbose()) std::cout << name << " defined\n";
                } else if (interp.isCleanForm(s)) {
                    interp.clean();
                    std::cout << "environment cleaned\n";
                } else {
                    SP v = interp.evalTop(s);
                    if (v && v->type == SexpType::NOVALUE)
                        throw SchemeError("ERROR (no return value) : " + Printer::toString(s));
                    std::cout << Printer::toString(v) << "\n";
                }
            } catch (const ExitSignal&) {
                std::cout << "\nThanks for using OurScheme!\n";
                return 0;
            } catch (const SchemeError& e) {
                std::cout << e.what() << "\n";
            } catch (const ParseError& e) {
                std::cout << e.what() << "\n";
                reader.discardRestOfLine();
                if (e.fatalEof) {
                    std::cout << "Thanks for using OurScheme!\n";
                    return 0;
                }
            }
        }
    }
};

#endif

#if OURSCHEME_MODE == 1

class SchemeParserRepl {
public:
    int run() {
        std::string first;
        if (std::getline(std::cin, first)) {}
        std::ostringstream buf;
        buf << std::cin.rdbuf();
        Reader reader(buf.str());
        std::cout << "Welcome to OurScheme!\n";
        while (true) {
            std::cout << "\n> ";
            if (reader.atEnd()) {
                std::cout << "ERROR (no more input) : END-OF-FILE encountered";
                std::cout << "\nThanks for using OurScheme!\n";
                return 0;
            }
            try {
                SP s = reader.readOne();
                reader.finishExpressionLine();
                if (Printer::isExitForm(s)) {
                    std::cout << "\nThanks for using OurScheme!\n";
                    return 0;
                }
                std::cout << Printer::toString(s) << "\n";
            } catch (const ParseError& e) {
                std::cout << e.what() << "\n";
                reader.discardRestOfLine();
                if (e.fatalEof) {
                    std::cout << "Thanks for using OurScheme!\n";
                    return 0;
                }
            }
        }
    }
};

#endif

} // namespace ourscheme

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
#if OURSCHEME_MODE == 1
    ourscheme::SchemeParserRepl repl;
    return repl.run();
#else
    ourscheme::SchemeEvaluatorRepl repl;
    return repl.run();
#endif
}
