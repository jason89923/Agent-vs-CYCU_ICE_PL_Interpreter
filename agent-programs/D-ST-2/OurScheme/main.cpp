#ifndef PROJECT
#define PROJECT 4
#endif

#include <bits/stdc++.h>
using namespace std;

#if PROJECT == 1

/* ======================= OurScheme Project 1 ======================= */

struct OSValue {
    enum Kind { NIL, T, INT, FLOAT, STR, SYM, CONS, PROC, ERROR } kind;
    long long i = 0;
    double d = 0;
    string s;
    shared_ptr<OSValue> car, cdr;
    explicit OSValue(Kind k) : kind(k) {}
};
using OSVal = shared_ptr<OSValue>;

struct ReadErr {
    enum Kind { ATOM_EXPECTED, RPAREN_EXPECTED, NO_CLOSING_QUOTE, EOF_ERR } kind;
    int line = 1, col = 1;
    string raw;
    char ch = 0;
};

struct OSToken {
    enum Kind { END, LP, RP, QUOTE, DOT, NIL, T, INT, FLOAT, STR, SYM } kind = END;
    string text, raw;
    long long iv = 0;
    double dv = 0;
    int line = 1, col = 1;
};

class OSReader {
    string data;
    size_t pos = 0;
    bool readBefore = false;
    int curLine = 1, curCol = 0;
    bool firstNl = true;
    bool tokenBeforeNl = false;
    bool hasBuf = false;
    OSToken buf;

    bool isSep(char c) const {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '(' || c == ')' ||
               c == '\'' || c == '"' || c == ';';
    }
    static bool isIntWord(const string& w) {
        if (w.empty()) return false;
        size_t i = 0;
        if (w[i] == '+' || w[i] == '-') i++;
        if (i >= w.size()) return false;
        for (; i < w.size(); i++) if (!isdigit((unsigned char)w[i])) return false;
        return true;
    }
    static bool isFloatWord(const string& w) {
        if (w.empty()) return false;
        size_t i = 0;
        if (w[i] == '+' || w[i] == '-') i++;
        if (i >= w.size()) return false;
        int dots = 0, digits = 0;
        for (; i < w.size(); i++) {
            if (isdigit((unsigned char)w[i])) digits++;
            else if (w[i] == '.') { dots++; if (dots > 1) return false; }
            else return false;
        }
        return dots == 1 && digits >= 1;
    }

    OSToken makeError(int line, int col, const string& raw, char ch, ReadErr::Kind k) {
        ReadErr e;
        e.kind = k; e.line = line; e.col = col; e.raw = raw; e.ch = ch;
        throw e;
    }

    OSToken scan() {
        while (true) {
            if (pos >= data.size()) {
                ReadErr e;
                e.kind = ReadErr::EOF_ERR;
                throw e;
            }
            char c = data[pos];
            if (c == ' ' || c == '\t' || c == '\r') {
                pos++; curCol++;
                continue;
            }
            if (c == '\n') {
                pos++;
                if (firstNl) {
                    firstNl = false;
                    if (tokenBeforeNl) curLine++;
                } else {
                    curLine++;
                }
                curCol = 0;
                continue;
            }
            if (c == ';') {
                while (pos < data.size() && data[pos] != '\n') { pos++; curCol++; }
                continue;
            }
            break;
        }
        tokenBeforeNl = true;
        int tl = curLine, tc = curCol + 1;
        char c = data[pos];
        if (c == '(' || c == ')' || c == '\'') {
            pos++; curCol++;
            OSToken t;
            t.line = tl; t.col = tc; t.raw = string(1, c);
            if (c == '(') t.kind = OSToken::LP;
            else if (c == ')') t.kind = OSToken::RP;
            else t.kind = OSToken::QUOTE;
            return t;
        }
        if (c == '"') {
            pos++; curCol++;
            string val;
            while (true) {
                if (pos >= data.size()) {
                    makeError(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE);
                }
                char ch = data[pos];
                if (ch == '\n') {
                    makeError(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE);
                }
                if (ch == '"') {
                    pos++; curCol++;
                    break;
                }
                if (ch == '\\' && pos + 1 < data.size()) {
                    char nx = data[pos + 1];
                    if (nx == '\n') {
                        pos++; curCol++;
                        makeError(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE);
                    }
                    if (nx == 'n') { val += '\n'; pos += 2; curCol += 2; continue; }
                    if (nx == 't') { val += '\t'; pos += 2; curCol += 2; continue; }
                    if (nx == '"') { val += '"'; pos += 2; curCol += 2; continue; }
                    if (nx == '\\') { val += '\\'; pos += 2; curCol += 2; continue; }
                    val += '\\'; pos++; curCol++;
                    continue;
                }
                val += ch; pos++; curCol++;
            }
            OSToken t;
            t.kind = OSToken::STR; t.text = val; t.raw = "\"" + val + "\"";
            t.line = tl; t.col = tc;
            return t;
        }
        size_t start = pos;
        while (pos < data.size() && !isSep(data[pos])) {
            pos++; curCol++;
        }
        string w = data.substr(start, pos - start);
        OSToken t;
        t.line = tl; t.col = tc; t.raw = w; t.text = w;
        if (w == ".") t.kind = OSToken::DOT;
        else if (w == "nil" || w == "#f") t.kind = OSToken::NIL;
        else if (w == "t" || w == "#t") t.kind = OSToken::T;
        else if (isIntWord(w)) { t.kind = OSToken::INT; t.iv = stoll(w); }
        else if (isFloatWord(w)) { t.kind = OSToken::FLOAT; t.dv = stod(w); }
        else t.kind = OSToken::SYM;
        return t;
    }

    const OSToken& peek() {
        if (!hasBuf) { buf = scan(); hasBuf = true; }
        return buf;
    }
    OSToken take() {
        peek();
        hasBuf = false;
        return buf;
    }

    void skipLine() {
        hasBuf = false;
        while (pos < data.size() && data[pos] != '\n') pos++;
        if (pos < data.size() && data[pos] == '\n') pos++;
    }

    static OSVal mk(OSValue::Kind k) { return make_shared<OSValue>(k); }
    static OSVal mkInt(long long v) { auto x = mk(OSValue::INT); x->i = v; return x; }
    static OSVal mkFloat(double v) { auto x = mk(OSValue::FLOAT); x->d = v; return x; }
    static OSVal mkStr(const string& s) { auto x = mk(OSValue::STR); x->s = s; return x; }
    static OSVal mkSym(const string& s) { auto x = mk(OSValue::SYM); x->s = s; return x; }
    static OSVal mkCons(OSVal a, OSVal b) {
        auto x = mk(OSValue::CONS); x->car = a; x->cdr = b; return x;
    }

    OSVal parseSExp() {
        const OSToken& t = peek();
        if (t.kind == OSToken::END) {
            ReadErr e; e.kind = ReadErr::EOF_ERR; throw e;
        }
        if (t.kind == OSToken::RP) {
            OSToken tk = t;
            makeError(tk.line, tk.col, tk.raw, tk.raw.empty() ? 0 : tk.raw[0], ReadErr::ATOM_EXPECTED);
        }
        if (t.kind == OSToken::DOT) {
            OSToken tk = t;
            makeError(tk.line, tk.col, tk.raw, '.', ReadErr::ATOM_EXPECTED);
        }
        if (t.kind == OSToken::LP) {
            take();
            if (peek().kind == OSToken::RP) {
                take();
                return mk(OSValue::NIL);
            }
            vector<OSVal> elems;
            while (true) {
                elems.push_back(parseSExp());
                const OSToken& nx = peek();
                if (nx.kind == OSToken::RP) {
                    take();
                    OSVal tail = mk(OSValue::NIL);
                    for (int i = (int)elems.size() - 1; i >= 0; i--) tail = mkCons(elems[i], tail);
                    return tail;
                }
                if (nx.kind == OSToken::DOT) {
                    take();
                    OSVal tail = parseSExp();
                    const OSToken& rp = peek();
                    if (rp.kind != OSToken::RP) {
                        OSToken tk = rp;
                        if (tk.kind == OSToken::END) { ReadErr e; e.kind = ReadErr::EOF_ERR; throw e; }
                        makeError(tk.line, tk.col, tk.raw, tk.raw.empty() ? 0 : tk.raw[0], ReadErr::RPAREN_EXPECTED);
                    }
                    take();
                    for (int i = (int)elems.size() - 1; i >= 0; i--) tail = mkCons(elems[i], tail);
                    return tail;
                }
                if (nx.kind == OSToken::END) {
                    ReadErr e; e.kind = ReadErr::EOF_ERR; throw e;
                }
            }
        }
        if (t.kind == OSToken::QUOTE) {
            take();
            OSVal inner = parseSExp();
            OSVal q = mkSym("quote");
            return mkCons(q, mkCons(inner, mk(OSValue::NIL)));
        }
        OSToken tk = take();
        if (tk.kind == OSToken::NIL) return mk(OSValue::NIL);
        if (tk.kind == OSToken::T) return mk(OSValue::T);
        if (tk.kind == OSToken::INT) return mkInt(tk.iv);
        if (tk.kind == OSToken::FLOAT) return mkFloat(tk.dv);
        if (tk.kind == OSToken::STR) return mkStr(tk.text);
        return mkSym(tk.text);
    }

    static string atomText(const OSVal& v) {
        switch (v->kind) {
            case OSValue::NIL: return "nil";
            case OSValue::T: return "#t";
            case OSValue::INT: return to_string(v->i);
            case OSValue::FLOAT: {
                char b[128];
                snprintf(b, sizeof(b), "%.3f", v->d);
                return string(b);
            }
            case OSValue::STR: return "\"" + v->s + "\"";
            case OSValue::SYM: return v->s;
            default: return "";
        }
    }
    static void printVal(const OSVal& v, int depth, ostream& os) {
        if (!v) return;
        if (v->kind != OSValue::CONS) {
            os << atomText(v);
            return;
        }
        os << "(";
        bool first = true;
        OSVal cur = v;
        while (cur && cur->kind == OSValue::CONS) {
            if (first) {
                os << " ";
                printVal(cur->car, depth + 1, os);
                first = false;
            } else {
                os << "\n" << string(2 * (depth + 1), ' ');
                printVal(cur->car, depth + 1, os);
            }
            cur = cur->cdr;
        }
        if (cur && cur->kind != OSValue::NIL) {
            os << "\n" << string(2 * (depth + 1), ' ') << ".\n" << string(2 * (depth + 1), ' ');
            printVal(cur, depth + 1, os);
        }
        os << "\n" << string(2 * depth, ' ') << ")";
    }

public:
    explicit OSReader(string input) : data(move(input)) {}

    bool readExpr(OSVal& outVal, ReadErr& outErr) {
        curLine = 1; curCol = 0; hasBuf = false;
        firstNl = true; tokenBeforeNl = false;
        try {
            outVal = parseSExp();
            readBefore = true;
            return true;
        } catch (ReadErr& e) {
            outErr = e;
            if (e.kind != ReadErr::EOF_ERR) skipLine();
            return false;
        }
    }

    static string topErrorMessage(const ReadErr& e) {
        if (e.kind == ReadErr::EOF_ERR) return "ERROR (no more input) : END-OF-FILE encountered";
        if (e.kind == ReadErr::NO_CLOSING_QUOTE)
            return "ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                   to_string(e.line) + " Column " + to_string(e.col);
        if (e.kind == ReadErr::ATOM_EXPECTED)
            return "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                   to_string(e.line) + " Column " + to_string(e.col) + " is >>" + e.raw + "<<";
        return "ERROR (unexpected token) : ')' expected when token at Line " +
               to_string(e.line) + " Column " + to_string(e.col) + " is >>" + e.raw + "<<";
    }
    static string prettyString(const OSVal& v) {
        ostringstream os;
        printVal(v, 0, os);
        return os.str();
    }
    static bool isExitExpr(const OSVal& v) {
        return v && v->kind == OSValue::CONS && v->car && v->car->kind == OSValue::SYM &&
               v->car->s == "exit" && v->cdr && v->cdr->kind == OSValue::NIL;
    }
};

class OSP1Session {
    OSReader reader;
    bool exited = false;
public:
    explicit OSP1Session(string input) : reader(move(input)) {}
    void run() {
        cout << "Welcome to OurScheme!\n\n";
        while (true) {
            cout << "> ";
            OSVal v; ReadErr e;
            if (!reader.readExpr(v, e)) {
                if (e.kind == ReadErr::EOF_ERR) {
                    cout << OSReader::topErrorMessage(e) << "\n";
                    cout << "Thanks for using OurScheme!\n";
                    return;
                }
                cout << OSReader::topErrorMessage(e) << "\n\n";
                continue;
            }
            if (OSReader::isExitExpr(v)) { exited = true; break; }
            cout << OSReader::prettyString(v) << "\n\n";
        }
        if (exited) cout << "\nThanks for using OurScheme!\n";
    }
};

int main() {
    string dummy;
    if (!getline(cin, dummy)) return 0;
    string data((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    OSP1Session session(move(data));
    session.run();
    return 0;
}

#else

/* ======================= OurScheme Projects 2-4 ======================= */

class OSValue;
using OSVal = shared_ptr<OSValue>;
struct OSProcedure;
struct OSEnvironment;
class OSReader;
class OSInterpreter;

struct OSValue {
    enum Kind { NIL, T, INT, FLOAT, STR, SYM, CONS, PROC, ERROR } kind;
    long long i = 0;
    double d = 0;
    string s;
    OSVal car, cdr;
    shared_ptr<OSProcedure> proc;
    explicit OSValue(Kind k) : kind(k) {}
};

struct OSProcedure {
    enum Type { PRIMITIVE, LAMBDA, USER } type = PRIMITIVE;
    string name;
    vector<string> params;
    vector<OSVal> body;
    shared_ptr<OSEnvironment> env;
};

struct EvalError {
    string msg;
    explicit EvalError(string m) : msg(move(m)) {}
};
struct ExitSignal {};

struct ReadErr {
    enum Kind { ATOM_EXPECTED, RPAREN_EXPECTED, NO_CLOSING_QUOTE, EOF_ERR } kind;
    int line = 1, col = 1;
    string raw;
    char ch = 0;
};

struct OSToken {
    enum Kind { END, LP, RP, QUOTE, DOT, NIL, T, INT, FLOAT, STR, SYM } kind = END;
    string text, raw;
    long long iv = 0;
    double dv = 0;
    int line = 1, col = 1;
};

class OSReader {
    string data;
    size_t pos = 0;
    bool readBefore = false;
    int curLine = 1, curCol = 0;
    bool firstNl = true;
    bool tokenBeforeNl = false;
    bool hasBuf = false;
    OSToken buf;

    bool isSep(char c) const {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '(' || c == ')' ||
               c == '\'' || c == '"' || c == ';';
    }
    static bool isIntWord(const string& w) {
        if (w.empty()) return false;
        size_t i = 0;
        if (w[i] == '+' || w[i] == '-') i++;
        if (i >= w.size()) return false;
        for (; i < w.size(); i++) if (!isdigit((unsigned char)w[i])) return false;
        return true;
    }
    static bool isFloatWord(const string& w) {
        if (w.empty()) return false;
        size_t i = 0;
        if (w[i] == '+' || w[i] == '-') i++;
        if (i >= w.size()) return false;
        int dots = 0, digits = 0;
        for (; i < w.size(); i++) {
            if (isdigit((unsigned char)w[i])) digits++;
            else if (w[i] == '.') { dots++; if (dots > 1) return false; }
            else return false;
        }
        return dots == 1 && digits >= 1;
    }
    [[noreturn]] void fail(int line, int col, const string& raw, char ch, ReadErr::Kind k) {
        ReadErr e;
        e.kind = k; e.line = line; e.col = col; e.raw = raw; e.ch = ch;
        throw e;
    }
    OSToken scan() {
        while (true) {
            if (pos >= data.size()) {
                ReadErr e; e.kind = ReadErr::EOF_ERR; throw e;
            }
            char c = data[pos];
            if (c == ' ' || c == '\t' || c == '\r') { pos++; curCol++; continue; }
            if (c == '\n') {
                pos++;
                if (firstNl) {
                    firstNl = false;
                    if (tokenBeforeNl) curLine++;
                } else {
                    curLine++;
                }
                curCol = 0;
                continue;
            }
            if (c == ';') {
                while (pos < data.size() && data[pos] != '\n') { pos++; curCol++; }
                continue;
            }
            break;
        }
        tokenBeforeNl = true;
        int tl = curLine, tc = curCol + 1;
        char c = data[pos];
        if (c == '(' || c == ')' || c == '\'') {
            pos++; curCol++;
            OSToken t;
            t.line = tl; t.col = tc; t.raw = string(1, c);
            if (c == '(') t.kind = OSToken::LP;
            else if (c == ')') t.kind = OSToken::RP;
            else t.kind = OSToken::QUOTE;
            return t;
        }
        if (c == '"') {
            pos++; curCol++;
            string val;
            while (true) {
                if (pos >= data.size()) fail(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE);
                char ch = data[pos];
                if (ch == '\n') fail(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE);
                if (ch == '"') { pos++; curCol++; break; }
                if (ch == '\\' && pos + 1 < data.size()) {
                    char nx = data[pos + 1];
                    if (nx == '\n') { pos++; curCol++; fail(tl, curCol + 1, "\"", '"', ReadErr::NO_CLOSING_QUOTE); }
                    if (nx == 'n') { val += '\n'; pos += 2; curCol += 2; continue; }
                    if (nx == 't') { val += '\t'; pos += 2; curCol += 2; continue; }
                    if (nx == '"') { val += '"'; pos += 2; curCol += 2; continue; }
                    if (nx == '\\') { val += '\\'; pos += 2; curCol += 2; continue; }
                    val += '\\'; pos++; curCol++;
                    continue;
                }
                val += ch; pos++; curCol++;
            }
            OSToken t;
            t.kind = OSToken::STR; t.text = val; t.raw = "\"" + val + "\"";
            t.line = tl; t.col = tc;
            return t;
        }
        size_t start = pos;
        while (pos < data.size() && !isSep(data[pos])) { pos++; curCol++; }
        string w = data.substr(start, pos - start);
        OSToken t;
        t.line = tl; t.col = tc; t.raw = w; t.text = w;
        if (w == ".") t.kind = OSToken::DOT;
        else if (w == "nil" || w == "#f") t.kind = OSToken::NIL;
        else if (w == "t" || w == "#t") t.kind = OSToken::T;
        else if (isIntWord(w)) { t.kind = OSToken::INT; t.iv = stoll(w); }
        else if (isFloatWord(w)) { t.kind = OSToken::FLOAT; t.dv = stod(w); }
        else t.kind = OSToken::SYM;
        return t;
    }
    const OSToken& peek() {
        if (!hasBuf) { buf = scan(); hasBuf = true; }
        return buf;
    }
    OSToken take() { peek(); hasBuf = false; return buf; }
    void skipLine() {
        hasBuf = false;
        while (pos < data.size() && data[pos] != '\n') pos++;
        if (pos < data.size() && data[pos] == '\n') pos++;
    }

    static OSVal mk(OSValue::Kind k) { return make_shared<OSValue>(k); }
    static OSVal mkInt(long long v) { auto x = mk(OSValue::INT); x->i = v; return x; }
    static OSVal mkFloat(double v) { auto x = mk(OSValue::FLOAT); x->d = v; return x; }
    static OSVal mkStr(const string& s) { auto x = mk(OSValue::STR); x->s = s; return x; }
    static OSVal mkSym(const string& s) { auto x = mk(OSValue::SYM); x->s = s; return x; }
    static OSVal mkCons(OSVal a, OSVal b) { auto x = mk(OSValue::CONS); x->car = a; x->cdr = b; return x; }

    OSVal parseSExp() {
        const OSToken& t = peek();
        if (t.kind == OSToken::END) { ReadErr e; e.kind = ReadErr::EOF_ERR; throw e; }
        if (t.kind == OSToken::RP) {
            OSToken tk = t;
            fail(tk.line, tk.col, tk.raw, tk.raw.empty() ? 0 : tk.raw[0], ReadErr::ATOM_EXPECTED);
        }
        if (t.kind == OSToken::DOT) {
            OSToken tk = t;
            fail(tk.line, tk.col, tk.raw, '.', ReadErr::ATOM_EXPECTED);
        }
        if (t.kind == OSToken::LP) {
            take();
            if (peek().kind == OSToken::RP) { take(); return mk(OSValue::NIL); }
            vector<OSVal> elems;
            while (true) {
                elems.push_back(parseSExp());
                const OSToken& nx = peek();
                if (nx.kind == OSToken::RP) {
                    take();
                    OSVal tail = mk(OSValue::NIL);
                    for (int i = (int)elems.size() - 1; i >= 0; i--) tail = mkCons(elems[i], tail);
                    return tail;
                }
                if (nx.kind == OSToken::DOT) {
                    take();
                    OSVal tail = parseSExp();
                    const OSToken& rp = peek();
                    if (rp.kind != OSToken::RP) {
                        OSToken tk = rp;
                        if (tk.kind == OSToken::END) { ReadErr e; e.kind = ReadErr::EOF_ERR; throw e; }
                        fail(tk.line, tk.col, tk.raw, tk.raw.empty() ? 0 : tk.raw[0], ReadErr::RPAREN_EXPECTED);
                    }
                    take();
                    for (int i = (int)elems.size() - 1; i >= 0; i--) tail = mkCons(elems[i], tail);
                    return tail;
                }
                if (nx.kind == OSToken::END) { ReadErr e; e.kind = ReadErr::EOF_ERR; throw e; }
            }
        }
        if (t.kind == OSToken::QUOTE) {
            take();
            OSVal inner = parseSExp();
            return mkCons(mkSym("quote"), mkCons(inner, mk(OSValue::NIL)));
        }
        OSToken tk = take();
        if (tk.kind == OSToken::NIL) return mk(OSValue::NIL);
        if (tk.kind == OSToken::T) return mk(OSValue::T);
        if (tk.kind == OSToken::INT) return mkInt(tk.iv);
        if (tk.kind == OSToken::FLOAT) return mkFloat(tk.dv);
        if (tk.kind == OSToken::STR) return mkStr(tk.text);
        return mkSym(tk.text);
    }

public:
    explicit OSReader(string input) : data(move(input)) {}

    bool typeRead(OSVal& outVal, ReadErr& outErr) {
        curLine = 1; curCol = 0; hasBuf = false;
        firstNl = true; tokenBeforeNl = false;
        try {
            outVal = parseSExp();
            readBefore = true;
            return true;
        } catch (ReadErr& e) {
            outErr = e;
            if (e.kind != ReadErr::EOF_ERR) skipLine();
            return false;
        }
    }

    static string topErrorMessage(const ReadErr& e) {
        if (e.kind == ReadErr::EOF_ERR) return "ERROR (no more input) : END-OF-FILE encountered";
        if (e.kind == ReadErr::NO_CLOSING_QUOTE)
            return "ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                   to_string(e.line) + " Column " + to_string(e.col);
        if (e.kind == ReadErr::ATOM_EXPECTED)
            return "ERROR (unexpected token) : atom or '(' expected when token at Line " +
                   to_string(e.line) + " Column " + to_string(e.col) + " is >>" + e.raw + "<<";
        return "ERROR (unexpected token) : ')' expected when token at Line " +
               to_string(e.line) + " Column " + to_string(e.col) + " is >>" + e.raw + "<<";
    }

    static string readObjectMessage(const ReadErr& e) {
        if (e.kind == ReadErr::EOF_ERR)
            return "ERROR : END-OF-FILE encountered when there should be more input";
        if (e.kind == ReadErr::NO_CLOSING_QUOTE)
            return "ERROR (no closing quote) : END-OF-LINE encountered at Line " +
                   to_string(e.line) + " Column " + to_string(e.col);
        char c = e.ch ? e.ch : (e.raw.empty() ? '?' : e.raw[0]);
        return "ERROR (unexpected character) : line " + to_string(e.line) + " column " +
               to_string(e.col) + " character '" + string(1, c) + "'";
    }
};

class OSPrinter {
public:
    static string atomText(const OSVal& v) {
        if (!v) return "";
        switch (v->kind) {
            case OSValue::NIL: return "nil";
            case OSValue::T: return "#t";
            case OSValue::INT: return to_string(v->i);
            case OSValue::FLOAT: {
                char b[128];
                snprintf(b, sizeof(b), "%.3f", v->d);
                return string(b);
            }
            case OSValue::STR: return "\"" + v->s + "\"";
            case OSValue::ERROR: return "\"" + v->s + "\"";
            case OSValue::SYM: return v->s;
            case OSValue::PROC:
                return "#<procedure " + (v->proc ? v->proc->name : string("lambda")) + ">";
            default: return "";
        }
    }
    static void printValue(const OSVal& v, int depth, ostream& os) {
        if (!v) return;
        if (v->kind != OSValue::CONS) {
            os << atomText(v);
            return;
        }
        os << "(";
        bool first = true;
        OSVal cur = v;
        while (cur && cur->kind == OSValue::CONS) {
            if (first) {
                os << " ";
                printValue(cur->car, depth + 1, os);
                first = false;
            } else {
                os << "\n" << string(2 * (depth + 1), ' ');
                printValue(cur->car, depth + 1, os);
            }
            cur = cur->cdr;
        }
        if (cur && cur->kind != OSValue::NIL) {
            os << "\n" << string(2 * (depth + 1), ' ') << ".\n" << string(2 * (depth + 1), ' ');
            printValue(cur, depth + 1, os);
        }
        os << "\n" << string(2 * depth, ' ') << ")";
    }
    static string toString(const OSVal& v) {
        ostringstream os;
        printValue(v, 0, os);
        return os.str();
    }
};

struct OSEnvironment : enable_shared_from_this<OSEnvironment> {
    shared_ptr<OSEnvironment> parent;
    map<string, OSVal> bindings;
    explicit OSEnvironment(shared_ptr<OSEnvironment> p = nullptr) : parent(move(p)) {}
    bool lookup(const string& name, OSVal& out) const {
        const OSEnvironment* cur = this;
        while (cur) {
            auto it = cur->bindings.find(name);
            if (it != cur->bindings.end()) { out = it->second; return true; }
            cur = cur->parent.get();
        }
        return false;
    }
    void defineLocal(const string& name, const OSVal& v) { bindings[name] = v; }
    shared_ptr<OSEnvironment> root() {
        shared_ptr<OSEnvironment> cur = shared_from_this();
        while (cur->parent) cur = cur->parent;
        return cur;
    }
    void assignNearestOrGlobal(const string& name, const OSVal& v) {
        shared_ptr<OSEnvironment> cur = shared_from_this();
        shared_ptr<OSEnvironment> rootEnv = root();
        while (cur) {
            auto it = cur->bindings.find(name);
            if (it != cur->bindings.end()) { it->second = v; return; }
            if (cur == rootEnv) break;
            cur = cur->parent;
        }
        rootEnv->bindings[name] = v;
    }
};

class OSInterpreter {
    OSReader& reader;
    shared_ptr<OSEnvironment> global;
    bool verbose = true;
    set<string> primitives;

    static OSVal mk(OSValue::Kind k) { return make_shared<OSValue>(k); }
    static OSVal mkNil() { return mk(OSValue::NIL); }
    static OSVal mkT() { return mk(OSValue::T); }
    static OSVal mkInt(long long v) { auto x = mk(OSValue::INT); x->i = v; return x; }
    static OSVal mkFloat(double v) { auto x = mk(OSValue::FLOAT); x->d = v; return x; }
    static OSVal mkStr(const string& s) { auto x = mk(OSValue::STR); x->s = s; return x; }
    static OSVal mkErr(const string& s) { auto x = mk(OSValue::ERROR); x->s = s; return x; }
    static OSVal mkSym(const string& s) { auto x = mk(OSValue::SYM); x->s = s; return x; }
    static OSVal mkCons(const OSVal& a, const OSVal& b) { auto x = mk(OSValue::CONS); x->car = a; x->cdr = b; return x; }
    static OSVal mkProc(const string& name, OSProcedure::Type type, const vector<string>& params,
                        const vector<OSVal>& body, const shared_ptr<OSEnvironment>& env) {
        auto p = make_shared<OSProcedure>();
        p->name = name; p->type = type; p->params = params; p->body = body; p->env = env;
        auto v = mk(OSValue::PROC); v->proc = p; return v;
    }

public:
    OSInterpreter(OSReader& r) : reader(r) {
        primitives = {
            "quote","and","or","begin","if","cond","define","lambda","set!","let",
            "cons","list","car","cdr","atom?","pair?","list?","null?","integer?","real?",
            "number?","string?","boolean?","symbol?","+","-","*","/","not",">",">=","<",
            "<=","=","string-append","string>?","string<?","string=?","eqv?","equal?",
            "clean-environment","exit","verbose","verbose?","create-error-object",
            "error-object?","read","write","display-string","newline","symbol->string",
            "number->string","eval"
        };
        global = make_shared<OSEnvironment>();
        for (const string& n : primitives) {
            global->bindings[n] = mkProc(n, OSProcedure::PRIMITIVE, {}, {}, nullptr);
        }
    }

    bool isPrimitiveSymbol(const string& s) const { return primitives.count(s) > 0; }
    shared_ptr<OSEnvironment> globalEnv() const { return global; }

    static bool isNil(const OSVal& v) { return !v || v->kind == OSValue::NIL; }
    static bool isTruthy(const OSVal& v) { return v && v->kind != OSValue::NIL; }
    static bool isStringLike(const OSVal& v) {
        return v && (v->kind == OSValue::STR || v->kind == OSValue::ERROR);
    }
    static bool isNumber(const OSVal& v) {
        return v && (v->kind == OSValue::INT || v->kind == OSValue::FLOAT);
    }
    static double numD(const OSVal& v) {
        if (v->kind == OSValue::INT) return (double)v->i;
        if (v->kind == OSValue::FLOAT) return v->d;
        return 0;
    }
    static long long numI(const OSVal& v) {
        if (v->kind == OSValue::INT) return v->i;
        if (v->kind == OSValue::FLOAT) return (long long)v->d;
        return 0;
    }
    static string pretty(const OSVal& v) { return OSPrinter::toString(v); }
    [[noreturn]] static void err(const string& m) { throw EvalError(m); }

    static bool properListElems(const OSVal& v, vector<OSVal>& out) {
        out.clear();
        OSVal cur = v;
        while (cur && cur->kind == OSValue::CONS) {
            out.push_back(cur->car);
            cur = cur->cdr;
        }
        return cur && cur->kind == OSValue::NIL;
    }

    static bool deepEqual(const OSVal& a, const OSVal& b) {
        if (!a || !b) return a == b;
        if (a.get() == b.get()) return true;
        if ((a->kind == OSValue::STR && b->kind == OSValue::STR) ||
            (a->kind == OSValue::ERROR && b->kind == OSValue::ERROR) ||
            (a->kind == OSValue::ERROR && b->kind == OSValue::STR) ||
            (a->kind == OSValue::STR && b->kind == OSValue::ERROR)) {
            return a->s == b->s;
        }
        if (a->kind != b->kind) {
            if (isNumber(a) && isNumber(b)) {
                if (a->kind == OSValue::INT && b->kind == OSValue::INT) return a->i == b->i;
                return numD(a) == numD(b);
            }
            return false;
        }
        switch (a->kind) {
            case OSValue::NIL: case OSValue::T: return true;
            case OSValue::INT: return a->i == b->i;
            case OSValue::FLOAT: return a->d == b->d;
            case OSValue::SYM: return a->s == b->s;
            case OSValue::STR: case OSValue::ERROR: return a->s == b->s;
            case OSValue::PROC: return a->proc == b->proc;
            case OSValue::CONS: return deepEqual(a->car, b->car) && deepEqual(a->cdr, b->cdr);
        }
        return false;
    }
    static bool eqvEqual(const OSVal& a, const OSVal& b) {
        if (!a || !b) return a == b;
        if (a.get() == b.get()) return true;
        if (a->kind != b->kind) return false;
        switch (a->kind) {
            case OSValue::NIL: case OSValue::T: return true;
            case OSValue::INT: return a->i == b->i;
            case OSValue::FLOAT: return a->d == b->d;
            case OSValue::SYM: return a->s == b->s;
            case OSValue::PROC: return a->proc == b->proc;
            case OSValue::CONS: return false;
            case OSValue::STR: case OSValue::ERROR: return false;
        }
        return false;
    }
    static bool isProperList(const OSVal& v) {
        OSVal cur = v;
        while (cur && cur->kind == OSValue::CONS) cur = cur->cdr;
        return cur && cur->kind == OSValue::NIL;
    }

    OSVal eval(const OSVal& expr, shared_ptr<OSEnvironment> env, bool topLevel) {
        if (!expr) return nullptr;
        if (expr->kind != OSValue::CONS) {
            if (expr->kind == OSValue::SYM) {
                OSVal v;
                if (!env->lookup(expr->s, v)) err("ERROR (unbound symbol) : " + expr->s);
                return v;
            }
            return expr;
        }
        vector<OSVal> elems;
        if (!properListElems(expr, elems)) err("ERROR (non-list) : " + pretty(expr));
        OSVal head = elems[0];
        if (head->kind == OSValue::CONS) {
            OSVal hv = eval(head, env, false);
            if (!hv) err("ERROR (no return value) : " + pretty(head));
            if (hv->kind != OSValue::PROC) err("ERROR (attempt to apply non-function) : " + pretty(hv));
            return applyProc(hv->proc, expr, elems, 1, env, topLevel, true);
        }
        if (head->kind != OSValue::SYM) {
            err("ERROR (attempt to apply non-function) : " + pretty(head));
        }
        const string& name = head->s;
        if (!topLevel) {
            if (name == "define") err("ERROR (level of DEFINE)");
            if (name == "clean-environment") err("ERROR (level of CLEAN-ENVIRONMENT)");
            if (name == "exit") err("ERROR (level of EXIT)");
        }
        if (name == "quote") {
            if (elems.size() != 2) err("ERROR (incorrect number of arguments) : quote");
            return elems[1];
        }
        if (name == "lambda") return evalLambda(expr, elems, env);
        if (name == "define") return evalDefine(expr, elems, env);
        if (name == "set!") return evalSet(expr, elems, env);
        if (name == "let") return evalLet(expr, elems, env);
        if (name == "if") return evalIf(expr, elems, env);
        if (name == "cond") return evalCond(expr, elems, env);
        if (name == "begin") {
            if (elems.size() < 2) err("ERROR (incorrect number of arguments) : begin");
            OSVal res = nullptr;
            for (size_t i = 1; i < elems.size(); i++) res = eval(elems[i], env, false);
            return res;
        }
        if (name == "and") {
            if (elems.size() < 3) err("ERROR (incorrect number of arguments) : and");
            OSVal res = nullptr;
            for (size_t i = 1; i < elems.size(); i++) {
                res = eval(elems[i], env, false);
                if (!res) err("ERROR (unbound condition) : " + pretty(elems[i]));
                if (!isTruthy(res)) return res;
            }
            return res;
        }
        if (name == "or") {
            if (elems.size() < 3) err("ERROR (incorrect number of arguments) : or");
            OSVal res = nullptr;
            for (size_t i = 1; i < elems.size(); i++) {
                res = eval(elems[i], env, false);
                if (!res) err("ERROR (unbound condition) : " + pretty(elems[i]));
                if (isTruthy(res)) return res;
            }
            return res;
        }
        if (name == "clean-environment") {
            if (elems.size() != 1) err("ERROR (incorrect number of arguments) : clean-environment");
            vector<string> toErase;
            for (auto& kv : global->bindings) {
                if (!isPrimitiveSymbol(kv.first)) toErase.push_back(kv.first);
            }
            for (auto& k : toErase) global->bindings.erase(k);
            if (verbose) cout << "environment cleaned\n";
            return nullptr;
        }
        if (name == "exit") {
            if (elems.size() != 1) err("ERROR (incorrect number of arguments) : exit");
            throw ExitSignal{};
        }
        OSVal binding;
        if (!env->lookup(name, binding)) err("ERROR (unbound symbol) : " + name);
        if (binding->kind != OSValue::PROC)
            err("ERROR (attempt to apply non-function) : " + pretty(binding));
        return applyProc(binding->proc, expr, elems, 1, env, topLevel, false);
    }

    OSVal evalBody(const vector<OSVal>& body, const shared_ptr<OSEnvironment>& env) {
        OSVal res = nullptr;
        for (const auto& e : body) res = eval(e, env, false);
        return res;
    }

    OSVal evalLambda(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() < 3) err("ERROR (LAMBDA format) : " + pretty(expr));
        vector<OSVal> pv;
        if (!properListElems(elems[1], pv)) err("ERROR (LAMBDA format) : " + pretty(expr));
        vector<string> params;
        for (const auto& p : pv) {
            if (p->kind != OSValue::SYM || isPrimitiveSymbol(p->s))
                err("ERROR (LAMBDA format) : " + pretty(expr));
            params.push_back(p->s);
        }
        vector<OSVal> body(elems.begin() + 2, elems.end());
        return mkProc("lambda", OSProcedure::LAMBDA, params, body, env);
    }

    OSVal evalDefine(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() < 3) err("ERROR (DEFINE format) : " + pretty(expr));
        OSVal target = elems[1];
        if (target->kind == OSValue::SYM) {
            if (elems.size() != 3) err("ERROR (DEFINE format) : " + pretty(expr));
            if (isPrimitiveSymbol(target->s)) err("ERROR (DEFINE format) : " + pretty(expr));
            OSVal val = eval(elems[2], env, false);
            if (!val) err("ERROR (no return value) : " + pretty(elems[2]));
            env->defineLocal(target->s, val);
            if (verbose) cout << target->s << " defined\n";
            return nullptr;
        }
        if (target->kind == OSValue::CONS) {
            vector<OSVal> parts;
            if (!properListElems(target, parts) || parts.empty())
                err("ERROR (DEFINE format) : " + pretty(expr));
            for (const auto& p : parts) {
                if (p->kind != OSValue::SYM || isPrimitiveSymbol(p->s))
                    err("ERROR (DEFINE format) : " + pretty(expr));
            }
            string fname = parts[0]->s;
            vector<string> params;
            for (size_t i = 1; i < parts.size(); i++) params.push_back(parts[i]->s);
            vector<OSVal> body(elems.begin() + 2, elems.end());
            if (body.empty()) err("ERROR (DEFINE format) : " + pretty(expr));
            OSVal procVal = mkProc(fname, OSProcedure::USER, params, body, env);
            env->defineLocal(fname, procVal);
            if (verbose) cout << fname << " defined\n";
            return nullptr;
        }
        err("ERROR (DEFINE format) : " + pretty(expr));
    }

    OSVal evalSet(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() != 3 || elems[1]->kind != OSValue::SYM || isPrimitiveSymbol(elems[1]->s))
            err("ERROR (SET! format) : " + pretty(expr));
        OSVal val = eval(elems[2], env, false);
        if (!val) err("ERROR (no return value) : " + pretty(elems[2]));
        env->assignNearestOrGlobal(elems[1]->s, val);
        return val;
    }

    OSVal evalLet(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() < 3) err("ERROR (LET format) : " + pretty(expr));
        vector<OSVal> pairs;
        if (!properListElems(elems[1], pairs)) err("ERROR (LET format) : " + pretty(expr));
        vector<pair<string, OSVal>> specs;
        for (const auto& pr : pairs) {
            vector<OSVal> pe;
            if (!properListElems(pr, pe) || pe.size() != 2)
                err("ERROR (LET format) : " + pretty(expr));
            if (pe[0]->kind != OSValue::SYM || isPrimitiveSymbol(pe[0]->s))
                err("ERROR (LET format) : " + pretty(expr));
            specs.push_back({pe[0]->s, pe[1]});
        }
        vector<OSVal> vals;
        for (auto& sp : specs) {
            OSVal val = eval(sp.second, env, false);
            if (!val) err("ERROR (no return value) : " + pretty(sp.second));
            vals.push_back(val);
        }
        auto newEnv = make_shared<OSEnvironment>(env);
        for (size_t i = 0; i < specs.size(); i++) newEnv->defineLocal(specs[i].first, vals[i]);
        OSVal res = nullptr;
        for (size_t i = 2; i < elems.size(); i++) res = eval(elems[i], newEnv, false);
        return res;
    }

    OSVal evalIf(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() != 3 && elems.size() != 4)
            err("ERROR (incorrect number of arguments) : if");
        OSVal cond = eval(elems[1], env, false);
        if (!cond) err("ERROR (unbound test-condition) : " + pretty(elems[1]));
        if (isTruthy(cond)) return eval(elems[2], env, false);
        if (elems.size() == 4) return eval(elems[3], env, false);
        return nullptr;
    }

    OSVal evalCond(const OSVal& expr, const vector<OSVal>& elems, shared_ptr<OSEnvironment> env) {
        if (elems.size() < 2) err("ERROR (COND format) : " + pretty(expr));
        vector<vector<OSVal>> clauses;
        for (size_t i = 1; i < elems.size(); i++) {
            vector<OSVal> ce;
            if (!properListElems(elems[i], ce) || ce.size() < 2)
                err("ERROR (COND format) : " + pretty(expr));
            clauses.push_back(ce);
        }
        for (size_t ci = 0; ci < clauses.size(); ci++) {
            auto& ce = clauses[ci];
            bool isLast = (ci + 1 == clauses.size());
            if (isLast && ce[0]->kind == OSValue::SYM && ce[0]->s == "else") {
                OSVal res = nullptr;
                for (size_t i = 1; i < ce.size(); i++) res = eval(ce[i], env, false);
                return res;
            }
            OSVal test = eval(ce[0], env, false);
            if (!test) err("ERROR (unbound test-condition) : " + pretty(ce[0]));
            if (isTruthy(test)) {
                OSVal res = nullptr;
                for (size_t i = 1; i < ce.size(); i++) res = eval(ce[i], env, false);
                return res;
            }
        }
        return nullptr;
    }

    int arityCode(const string& name) const {
        if (name == "cons" || name == "eqv?" || name == "equal?") return 2;
        if (name == "car" || name == "cdr" || name == "not" || name == "atom?" || name == "pair?" ||
            name == "list?" || name == "null?" || name == "integer?" || name == "real?" ||
            name == "number?" || name == "string?" || name == "boolean?" || name == "symbol?" ||
            name == "verbose" || name == "create-error-object" || name == "error-object?" ||
            name == "write" || name == "display-string" || name == "symbol->string" ||
            name == "number->string" || name == "eval") return 1;
        if (name == "verbose?" || name == "read" || name == "newline") return 0;
        if (name == "list") return -1;
        if (name == "+" || name == "-" || name == "*" || name == "/" || name == ">" ||
            name == ">=" || name == "<" || name == "<=" || name == "=" ||
            name == "string-append" || name == "string>?" || name == "string<?" ||
            name == "string=?") return -2;
        return -3;
    }

    OSVal evalArg(const OSVal& e, const shared_ptr<OSEnvironment>& env) {
        OSVal v = eval(e, env, false);
        if (!v) err("ERROR (unbound parameter) : " + pretty(e));
        return v;
    }
    OSVal primArg(const OSVal& e, const shared_ptr<OSEnvironment>& env) {
        OSVal v = eval(e, env, false);
        if (!v) {
#if PROJECT == 2
            err("ERROR (no return value) : " + pretty(e));
#else
            err("ERROR (unbound parameter) : " + pretty(e));
#endif
        }
        return v;
    }
    OSVal typedArg(const OSVal& e, const shared_ptr<OSEnvironment>& env, const string& prim, int mask) {
        OSVal v = primArg(e, env);
        bool ok = true;
        if (mask & 1) { /* NUM */ if (!isNumber(v)) ok = false; }
        if (mask & 2) { /* STR */ if (!isStringLike(v)) ok = false; }
        if (mask & 4) { /* SYM */ if (v->kind != OSValue::SYM) ok = false; }
        if (mask & 8) { /* CONS */ if (v->kind != OSValue::CONS) ok = false; }
        if (!ok) err("ERROR (" + prim + " with incorrect argument type) : " + pretty(v));
        return v;
    }

    OSVal applyProc(const shared_ptr<OSProcedure>& proc, const OSVal& /*whole*/,
                    const vector<OSVal>& elems, size_t start,
                    shared_ptr<OSEnvironment> env, bool /*topLevel*/, bool headIsExpr) {
        vector<OSVal> argExprs(elems.begin() + start, elems.end());
        if (proc->type == OSProcedure::PRIMITIVE) {
            return applyPrimitive(proc->name, argExprs, env);
        }
        if (argExprs.size() != proc->params.size()) {
            err("ERROR (incorrect number of arguments) : " + proc->name);
        }
        vector<OSVal> args;
        for (const auto& ae : argExprs) args.push_back(evalArg(ae, env));
        auto newEnv = make_shared<OSEnvironment>(global);
        for (size_t i = 0; i < proc->params.size(); i++) {
            newEnv->defineLocal(proc->params[i], args[i]);
        }
        return evalBody(proc->body, newEnv);
    }

    OSVal applyPrimitive(const string& name, const vector<OSVal>& argExprs,
                         shared_ptr<OSEnvironment> env) {
        size_t n = argExprs.size();
        int ac = arityCode(name);
        if (ac >= 0 && (int)n != ac) {
            err("ERROR (incorrect number of arguments) : " + name);
        }
        if (ac == -2 && n < 2) err("ERROR (incorrect number of arguments) : " + name);
        if (ac == -3) err("ERROR (incorrect number of arguments) : " + name);

        if (name == "cons") {
            OSVal a = primArg(argExprs[0], env), b = primArg(argExprs[1], env);
            return mkCons(a, b);
        }
        if (name == "list") {
            vector<OSVal> args;
            for (const auto& ae : argExprs) args.push_back(primArg(ae, env));
            OSVal res = mkNil();
            for (int i = (int)args.size() - 1; i >= 0; i--) res = mkCons(args[i], res);
            return res;
        }
        if (name == "car" || name == "cdr") {
            OSVal a = typedArg(argExprs[0], env, name, 8);
            return name == "car" ? a->car : a->cdr;
        }
        if (name == "atom?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::CONS ? mkNil() : mkT();
        }
        if (name == "pair?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::CONS ? mkT() : mkNil();
        }
        if (name == "list?") {
            OSVal a = primArg(argExprs[0], env);
            return isProperList(a) ? mkT() : mkNil();
        }
        if (name == "null?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::NIL ? mkT() : mkNil();
        }
        if (name == "integer?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::INT ? mkT() : mkNil();
        }
        if (name == "real?" || name == "number?") {
            OSVal a = primArg(argExprs[0], env);
            return isNumber(a) ? mkT() : mkNil();
        }
        if (name == "string?") {
            OSVal a = primArg(argExprs[0], env);
            return isStringLike(a) ? mkT() : mkNil();
        }
        if (name == "boolean?") {
            OSVal a = primArg(argExprs[0], env);
            return (a->kind == OSValue::T || a->kind == OSValue::NIL) ? mkT() : mkNil();
        }
        if (name == "symbol?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::SYM ? mkT() : mkNil();
        }
        if (name == "not") {
            OSVal a = primArg(argExprs[0], env);
            return isTruthy(a) ? mkNil() : mkT();
        }
        if (name == "+" || name == "-" || name == "*" || name == "/") {
            vector<OSVal> args;
            bool anyFloat = false;
            for (const auto& ae : argExprs) {
                OSVal v = typedArg(ae, env, name, 1);
                if (v->kind == OSValue::FLOAT) anyFloat = true;
                args.push_back(v);
            }
            if (name == "/") {
                for (size_t i = 1; i < args.size(); i++) {
                    if (numD(args[i]) == 0.0) err("ERROR (division by zero) : /");
                }
                if (anyFloat) {
                    double r = numD(args[0]);
                    for (size_t i = 1; i < args.size(); i++) r /= numD(args[i]);
                    return mkFloat(r);
                }
                long long r = numI(args[0]);
                for (size_t i = 1; i < args.size(); i++) r /= numI(args[i]);
                return mkInt(r);
            }
            if (anyFloat) {
                double r = numD(args[0]);
                for (size_t i = 1; i < args.size(); i++) {
                    if (name == "+") r += numD(args[i]);
                    else if (name == "-") r -= numD(args[i]);
                    else r *= numD(args[i]);
                }
                return mkFloat(r);
            }
            long long r = numI(args[0]);
            for (size_t i = 1; i < args.size(); i++) {
                if (name == "+") r += numI(args[i]);
                else if (name == "-") r -= numI(args[i]);
                else r *= numI(args[i]);
            }
            return mkInt(r);
        }
        if (name == ">" || name == ">=" || name == "<" || name == "<=" || name == "=") {
            vector<OSVal> args;
            for (const auto& ae : argExprs) args.push_back(typedArg(ae, env, name, 1));
            bool ok = true;
            for (size_t i = 1; i < args.size(); i++) {
                double a = numD(args[i - 1]), b = numD(args[i]);
                bool pairOk;
                if (name == ">") pairOk = a > b;
                else if (name == ">=") pairOk = a >= b;
                else if (name == "<") pairOk = a < b;
                else if (name == "<=") pairOk = a <= b;
                else {
                    if (args[i - 1]->kind == OSValue::INT && args[i]->kind == OSValue::INT)
                        pairOk = args[i - 1]->i == args[i]->i;
                    else pairOk = a == b;
                }
                if (!pairOk) { ok = false; break; }
            }
            return ok ? mkT() : mkNil();
        }
        if (name == "string-append" || name == "string>?" || name == "string<?" || name == "string=?") {
            vector<OSVal> args;
            for (const auto& ae : argExprs) args.push_back(typedArg(ae, env, name, 2));
            if (name == "string-append") {
                string r;
                for (auto& a : args) r += a->s;
                return mkStr(r);
            }
            bool ok = true;
            for (size_t i = 1; i < args.size(); i++) {
                int cmp = args[i - 1]->s.compare(args[i]->s);
                bool pairOk;
                if (name == "string>?") pairOk = cmp > 0;
                else if (name == "string<?") pairOk = cmp < 0;
                else pairOk = cmp == 0;
                if (!pairOk) { ok = false; break; }
            }
            return ok ? mkT() : mkNil();
        }
        if (name == "eqv?") {
            OSVal a = primArg(argExprs[0], env), b = primArg(argExprs[1], env);
            return eqvEqual(a, b) ? mkT() : mkNil();
        }
        if (name == "equal?") {
            OSVal a = primArg(argExprs[0], env), b = primArg(argExprs[1], env);
            return deepEqual(a, b) ? mkT() : mkNil();
        }
        if (name == "verbose") {
            OSVal a = primArg(argExprs[0], env);
            verbose = isTruthy(a);
            return verbose ? mkT() : mkNil();
        }
        if (name == "verbose?") {
            return verbose ? mkT() : mkNil();
        }
        if (name == "create-error-object") {
            OSVal a = typedArg(argExprs[0], env, name, 2);
            return mkErr(a->s);
        }
        if (name == "error-object?") {
            OSVal a = primArg(argExprs[0], env);
            return a->kind == OSValue::ERROR ? mkT() : mkNil();
        }
        if (name == "write") {
            OSVal a = primArg(argExprs[0], env);
            cout << OSPrinter::toString(a);
            return a;
        }
        if (name == "display-string") {
            OSVal a = typedArg(argExprs[0], env, name, 2);
            cout << a->s;
            return a;
        }
        if (name == "newline") {
            cout << "\n";
            return mkNil();
        }
        if (name == "symbol->string") {
            OSVal a = typedArg(argExprs[0], env, name, 4);
            return mkStr(a->s);
        }
        if (name == "number->string") {
            OSVal a = typedArg(argExprs[0], env, name, 1);
            if (a->kind == OSValue::INT) return mkStr(to_string(a->i));
            char b[128];
            snprintf(b, sizeof(b), "%.3f", a->d);
            return mkStr(string(b));
        }
        if (name == "read") {
            OSVal v; ReadErr e;
            if (reader.typeRead(v, e)) return v;
            return mkErr(OSReader::readObjectMessage(e));
        }
        if (name == "eval") {
            OSVal a = primArg(argExprs[0], env);
            return eval(a, global, true);
        }
        err("ERROR (unbound symbol) : " + name);
    }
};

class OSSession {
    OSReader reader;
    OSInterpreter interp;
    bool exited = false;
public:
    explicit OSSession(string input) : reader(move(input)), interp(reader) {}
    void run() {
        cout << "Welcome to OurScheme!\n\n";
        while (true) {
            cout << "> ";
            OSVal v; ReadErr e;
            if (!reader.typeRead(v, e)) {
                if (e.kind == ReadErr::EOF_ERR) {
                    cout << OSReader::topErrorMessage(e) << "\n";
                    cout << "Thanks for using OurScheme!\n";
                    return;
                }
                cout << OSReader::topErrorMessage(e) << "\n\n";
                continue;
            }
            try {
                OSVal res = interp.eval(v, interp.globalEnv(), true);
                if (!res) {
                    bool suppressed = false;
                    if (v->kind == OSValue::CONS && v->car && v->car->kind == OSValue::SYM) {
                        if (v->car->s == "define" || v->car->s == "clean-environment") suppressed = true;
                    }
                    if (!suppressed) {
                        cout << "ERROR (no return value) : " << OSPrinter::toString(v) << "\n";
                    }
                    cout << "\n";
                } else {
                    cout << OSPrinter::toString(res) << "\n\n";
                }
            } catch (EvalError& ee) {
                cout << ee.msg << "\n\n";
            } catch (ExitSignal&) {
                exited = true;
                break;
            }
        }
        if (exited) cout << "\nThanks for using OurScheme!\n";
    }
};

int main() {
    string dummy;
    if (!getline(cin, dummy)) return 0;
    string data((istreambuf_iterator<char>(cin)), istreambuf_iterator<char>());
    OSSession session(move(data));
    session.run();
    return 0;
}

#endif
