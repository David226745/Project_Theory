// Automaton.cpp - DFA operations, the built-in MiniPy automata and the store.
#include "Automaton.h"

#include <sstream>

namespace minipy {

CharSet charsOf(const std::string& chars) {
    CharSet s;
    for (unsigned char c : chars) s.set(c);
    return s;
}

CharSet charRange(unsigned char lo, unsigned char hi) {
    CharSet s;
    for (int c = lo; c <= hi; ++c) s.set(static_cast<size_t>(c));
    return s;
}

int Automaton::next(int state, unsigned char c) const {
    // delta is stored as a list of labelled edges; because validate() guarantees
    // determinism, at most one edge leaving `state` can contain `c`.
    for (const DfaTransition& t : transitions) {
        if (t.from == state && t.chars.test(c)) return t.to;
    }
    return -1;
}

bool Automaton::validate(std::string* why) const {
    auto fail = [&](const std::string& msg) {
        if (why) *why = msg;
        return false;
    };
    if (states.empty()) return fail("automaton has no states");
    for (size_t i = 0; i < states.size(); ++i) {
        if (states[i].id != static_cast<int>(i))
            return fail("state ids must equal their position (state " + std::to_string(i) + ")");
        if (states[i].accepting && states[i].token == TokenKind::None)
            return fail("accepting state " + states[i].name + " has no token class");
    }
    const int n = static_cast<int>(states.size());
    if (start < 0 || start >= n) return fail("start state does not exist");
    for (const DfaTransition& t : transitions) {
        if (t.from < 0 || t.from >= n || t.to < 0 || t.to >= n)
            return fail("transition refers to a missing state");
        if (t.chars.none()) return fail("transition with an empty label");
    }
    // Determinism: for each state the character sets of its outgoing edges must
    // be pairwise disjoint (one destination per (state, symbol) pair).
    for (int s = 0; s < n; ++s) {
        CharSet seen;
        for (const DfaTransition& t : transitions) {
            if (t.from != s) continue;
            if ((seen & t.chars).any())
                return fail("not deterministic: state " + states[s].name +
                            " has two transitions on the same character");
            seen |= t.chars;
        }
    }
    return true;
}

std::string Automaton::formalDefinition() const {
    std::ostringstream o;
    o << "Automaton #" << id << ": " << name << "\r\n";
    if (!description.empty()) o << description << "\r\n";
    o << "\r\nA = (E, Sigma, delta, e0, F)  [Chapter 2, p.69]\r\n";
    o << "E  = {";
    for (size_t i = 0; i < states.size(); ++i) {
        o << (i ? ", " : "") << "q" << states[i].id << " " << states[i].name;
    }
    o << "}\r\n";
    o << "Sigma = bytes 0..255 (edges below are labelled with character classes)\r\n";
    if (start >= 0 && start < static_cast<int>(states.size()))
        o << "e0 = q" << start << " " << states[start].name << "\r\n";
    o << "F  = {";
    bool first = true;
    for (const DfaState& s : states) {
        if (!s.accepting) continue;
        o << (first ? "" : ", ") << "q" << s.id << "->" << tokenKindName(s.token);
        first = false;
    }
    o << "}\r\n\r\ndelta (transition table):\r\n";
    for (const DfaTransition& t : transitions) {
        o << "  q" << t.from << " " << states[t.from].name << "  --" << t.label << "-->  q" << t.to
          << " " << states[t.to].name << "\r\n";
    }
    o << "\r\nTokens whose state is WHITESPACE or COMMENT are skipped.\r\n";
    o << "The lexer applies the longest-match rule (Chapter 2, p.123).\r\n";
    return o.str();
}

const char* templateName(AutomatonTemplate t) {
    switch (t) {
        case AutomatonTemplate::MiniPyStandard: return "MiniPy standard";
        case AutomatonTemplate::MiniPyNoComments: return "MiniPy without comments";
        case AutomatonTemplate::MiniPyNoStrings: return "MiniPy without strings";
    }
    return "?";
}

Automaton makeAutomaton(AutomatonTemplate tmpl, int id) {
    const bool withComments = tmpl != AutomatonTemplate::MiniPyNoComments;
    const bool withStrings = tmpl != AutomatonTemplate::MiniPyNoStrings;

    Automaton a;
    a.id = id;
    a.name = templateName(tmpl);
    switch (tmpl) {
        case AutomatonTemplate::MiniPyStandard:
            a.description = "Recognises identifiers/keywords, integers, doubles (3.5), floats "
                            "(2.5f), strings, operators = + - * / // % == != < > <= >= += -= *= "
                            "/= //= %=, ( ) : , newlines, whitespace and # comments.";
            break;
        case AutomatonTemplate::MiniPyNoComments:
            a.description = "Same as the standard automaton but without the '#' comment "
                            "transitions, so a comment is rejected as a lexical error.";
            break;
        case AutomatonTemplate::MiniPyNoStrings:
            a.description = "Same as the standard automaton but without string-literal "
                            "transitions, so a '\"' is rejected as a lexical error.";
            break;
    }

    auto addState = [&a](const std::string& name, bool accepting, TokenKind tok) {
        DfaState s;
        s.id = static_cast<int>(a.states.size());
        s.name = name;
        s.accepting = accepting;
        s.token = tok;
        a.states.push_back(s);
        return s.id;
    };
    auto addEdge = [&a](int from, int to, const CharSet& cs, const std::string& label) {
        a.transitions.push_back(DfaTransition{from, to, cs, label});
    };

    const CharSet letters = charRange('A', 'Z') | charRange('a', 'z') | charsOf("_");
    const CharSet digits = charRange('0', '9');

    const int start = addState("START", false, TokenKind::None);
    const int ident = addState("IDENT", true, TokenKind::Identifier);
    const int integer = addState("INT", true, TokenKind::Integer);
    int strBody = -1, strEsc = -1, strEnd = -1;
    if (withStrings) {
        strBody = addState("STR_BODY", false, TokenKind::None);
        a.states[strBody].errorHint = "unterminated string literal (a string must end with \" "
                                      "on the same line)";
        a.states[strBody].errorAtLexemeStart = true;
        strEsc = addState("STR_ESC", false, TokenKind::None);
        a.states[strEsc].errorHint = "invalid escape sequence in string literal (allowed: \\n "
                                     "\\t \\\\ \\\")";
        strEnd = addState("STR_END", true, TokenKind::String);
    }
    const int assign = addState("ASSIGN", true, TokenKind::Assign);
    const int plus = addState("PLUS", true, TokenKind::Plus);
    const int minus = addState("MINUS", true, TokenKind::Minus);
    const int star = addState("STAR", true, TokenKind::Star);
    const int lparen = addState("LPAREN", true, TokenKind::LParen);
    const int rparen = addState("RPAREN", true, TokenKind::RParen);
    const int newline = addState("NEWLINE", true, TokenKind::Newline);
    const int ws = addState("WS", true, TokenKind::Whitespace);
    int comment = -1;
    if (withComments) comment = addState("COMMENT", true, TokenKind::Comment);
    // Decimal literals: digits . digits [f]   (Chapter 2, p.40 "fraction_opt")
    const int fracDot = addState("FRAC_DOT", false, TokenKind::None);
    a.states[fracDot].errorHint = "a decimal point must be followed by at least one digit";
    const int frac = addState("DOUBLE", true, TokenKind::Double);
    const int floatF = addState("FLOAT", true, TokenKind::Float);
    // More operators and punctuation (states added after the original ones so the
    // numbering q0..q17 above stays the same).
    const int slash = addState("SLASH", true, TokenKind::Slash);
    const int dslash = addState("DSLASH", true, TokenKind::DSlash);
    const int percent = addState("PERCENT", true, TokenKind::Percent);
    const int lt = addState("LT", true, TokenKind::Lt);
    const int gt = addState("GT", true, TokenKind::Gt);
    const int bang = addState("BANG", false, TokenKind::None);
    a.states[bang].errorHint = "'!' must be followed by '=' (use 'not' for logical negation)";
    const int colon = addState("COLON", true, TokenKind::Colon);
    const int comma = addState("COMMA", true, TokenKind::Comma);
    const int eqeq = addState("EQ", true, TokenKind::EqEq);
    const int ne = addState("NE", true, TokenKind::NotEq);
    const int le = addState("LE", true, TokenKind::Le);
    const int ge = addState("GE", true, TokenKind::Ge);
    const int plusEq = addState("PLUS_EQ", true, TokenKind::PlusEq);
    const int minusEq = addState("MINUS_EQ", true, TokenKind::MinusEq);
    const int starEq = addState("STAR_EQ", true, TokenKind::StarEq);
    const int slashEq = addState("SLASH_EQ", true, TokenKind::SlashEq);
    const int dslashEq = addState("DSLASH_EQ", true, TokenKind::DSlashEq);
    const int percentEq = addState("PERCENT_EQ", true, TokenKind::PercentEq);
    // Added for Python compatibility: ';' between statements, single-quoted strings,
    // exponents (1.5e3) and a leading decimal point (.5).
    const int semi = addState("SEMI", true, TokenKind::Semicolon);
    int str1Body = -1, str1Esc = -1, str1End = -1;
    if (withStrings) {
        str1Body = addState("STR1_BODY", false, TokenKind::None);
        a.states[str1Body].errorHint = "unterminated string literal (a string must end with ' "
                                       "on the same line)";
        a.states[str1Body].errorAtLexemeStart = true;
        str1Esc = addState("STR1_ESC", false, TokenKind::None);
        a.states[str1Esc].errorHint = "invalid escape sequence in string literal (allowed: \\n "
                                      "\\t \\\\ \\\" \\')";
        str1End = addState("STR1_END", true, TokenKind::String);
    }
    const int expMark = addState("EXP", false, TokenKind::None);
    a.states[expMark].errorHint = "an exponent needs digits, for example 1e5 or 2.5e-3";
    const int expSign = addState("EXP_SIGN", false, TokenKind::None);
    a.states[expSign].errorHint = "an exponent needs digits, for example 1e5 or 2.5e-3";
    const int expNum = addState("EXP_NUM", true, TokenKind::Double);
    const int leadDot = addState("LEAD_DOT", false, TokenKind::None);
    a.states[leadDot].errorHint = "a decimal point must be followed by a digit, for example .5";
    a.start = start;

    // Identifiers: letter (letter | digit)*   (Chapter 2, p.40/p.42 "id")
    addEdge(start, ident, letters, "[A-Za-z_]");
    addEdge(ident, ident, letters | digits, "[A-Za-z0-9_]");
    // Integers: digit+   (Chapter 2, p.42 "digits")
    addEdge(start, integer, digits, "[0-9]");
    addEdge(integer, integer, digits, "[0-9]");
    // Doubles: digit+ . digit+      Floats: digit+ . digit+ f
    addEdge(integer, fracDot, charsOf("."), ".");
    addEdge(fracDot, frac, digits, "[0-9]");
    addEdge(frac, frac, digits, "[0-9]");
    addEdge(frac, floatF, charsOf("f"), "f");
    // Exponents: (INT | DOUBLE) [eE] [+-]? digit+ [f]     Leading point: . digit+
    addEdge(integer, expMark, charsOf("eE"), "e E");
    addEdge(frac, expMark, charsOf("eE"), "e E");
    addEdge(expMark, expSign, charsOf("+-"), "+ -");
    addEdge(expMark, expNum, digits, "[0-9]");
    addEdge(expSign, expNum, digits, "[0-9]");
    addEdge(expNum, expNum, digits, "[0-9]");
    addEdge(expNum, floatF, charsOf("f"), "f");
    addEdge(start, leadDot, charsOf("."), ".");
    addEdge(leadDot, frac, digits, "[0-9]");
    addEdge(start, semi, charsOf(";"), ";");
    if (withStrings) {
        // Strings: " ( printable-except-quote-and-backslash | \ escape )* "
        //      and ' ( printable-except-apostrophe-and-backslash | \ escape )* '
        CharSet body = charRange(0x20, 0x7E) | charsOf("\t") | charRange(0x80, 0xFF);
        CharSet body1 = body;
        body.reset('"');
        body.reset('\\');
        body1.reset('\'');
        body1.reset('\\');
        addEdge(start, strBody, charsOf("\""), "\"");
        addEdge(strBody, strBody, body, "not \" \\ \\n");
        addEdge(strBody, strEsc, charsOf("\\"), "\\");
        addEdge(strEsc, strBody, charsOf("nt\\\"'"), "n t \\ \" '");
        addEdge(strBody, strEnd, charsOf("\""), "\"");
        addEdge(start, str1Body, charsOf("'"), "'");
        addEdge(str1Body, str1Body, body1, "not ' \\ \\n");
        addEdge(str1Body, str1Esc, charsOf("\\"), "\\");
        addEdge(str1Esc, str1Body, charsOf("nt\\\"'"), "n t \\ \" '");
        addEdge(str1Body, str1End, charsOf("'"), "'");
    }
    addEdge(start, assign, charsOf("="), "=");
    addEdge(start, plus, charsOf("+"), "+");
    addEdge(start, minus, charsOf("-"), "-");
    addEdge(start, star, charsOf("*"), "*");
    addEdge(start, slash, charsOf("/"), "/");
    addEdge(slash, dslash, charsOf("/"), "/");
    addEdge(start, percent, charsOf("%"), "%");
    addEdge(start, lt, charsOf("<"), "<");
    addEdge(start, gt, charsOf(">"), ">");
    addEdge(start, bang, charsOf("!"), "!");
    // Two-character operators: the second character is read from the first
    // operator's accepting state; the longest match picks e.g. "<=" over "<".
    addEdge(assign, eqeq, charsOf("="), "=");
    addEdge(bang, ne, charsOf("="), "=");
    addEdge(lt, le, charsOf("="), "=");
    addEdge(gt, ge, charsOf("="), "=");
    addEdge(plus, plusEq, charsOf("="), "=");
    addEdge(minus, minusEq, charsOf("="), "=");
    addEdge(star, starEq, charsOf("="), "=");
    addEdge(slash, slashEq, charsOf("="), "=");
    addEdge(dslash, dslashEq, charsOf("="), "=");
    addEdge(percent, percentEq, charsOf("="), "=");
    addEdge(start, colon, charsOf(":"), ":");
    addEdge(start, comma, charsOf(","), ",");
    addEdge(start, lparen, charsOf("("), "(");
    addEdge(start, rparen, charsOf(")"), ")");
    addEdge(start, newline, charsOf("\n"), "\\n");
    addEdge(start, ws, charsOf(" \t\r"), "space \\t \\r");
    addEdge(ws, ws, charsOf(" \t\r"), "space \\t \\r");
    if (withComments) {
        CharSet notNewline;
        notNewline.set();
        notNewline.reset('\n');
        addEdge(start, comment, charsOf("#"), "#");
        addEdge(comment, comment, notNewline, "any char except \\n");
    }
    return a;
}

// ---------------------------------------------------------------- store

AutomatonStore::Result AutomatonStore::insert(const Automaton& a, std::string* why) {
    if (a.id <= 0) {
        if (why) *why = "automaton IDs must be positive integers";
        return Result::InvalidId;
    }
    if (indexOf(a.id) >= 0) {
        if (why) *why = "an automaton with ID " + std::to_string(a.id) + " already exists";
        return Result::DuplicateId;
    }
    if (count_ >= kCapacity) {
        if (why) *why = "the store is full (" + std::to_string(kCapacity) + " automata)";
        return Result::Full;
    }
    std::string reason;
    if (!a.validate(&reason)) {
        if (why) *why = reason;
        return Result::InvalidAutomaton;
    }
    items_[count_++] = a;
    return Result::Ok;
}

AutomatonStore::Result AutomatonStore::remove(int id) {
    const int idx = indexOf(id);
    if (idx < 0) return Result::NotFound;
    for (int i = idx; i + 1 < count_; ++i) items_[i] = items_[i + 1];
    --count_;
    items_[count_] = Automaton{};  // release the vacated slot's memory
    return Result::Ok;
}

int AutomatonStore::indexOf(int id) const {
    for (int i = 0; i < count_; ++i) {
        if (items_[i].id == id) return i;
    }
    return -1;
}

const Automaton* AutomatonStore::find(int id) const {
    const int idx = indexOf(id);
    return idx < 0 ? nullptr : &items_[idx];
}

const char* storeResultText(AutomatonStore::Result r) {
    switch (r) {
        case AutomatonStore::Result::Ok: return "ok";
        case AutomatonStore::Result::DuplicateId: return "duplicate ID";
        case AutomatonStore::Result::NotFound: return "ID not found";
        case AutomatonStore::Result::Full: return "store is full";
        case AutomatonStore::Result::InvalidId: return "invalid ID";
        case AutomatonStore::Result::InvalidAutomaton: return "invalid automaton";
    }
    return "?";
}

}  // namespace minipy
