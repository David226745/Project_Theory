// Lexer.cpp - DFA-driven lexical analysis with the longest-match rule, followed
// by an indentation step that produces INDENT/DEDENT tokens.
#include "Lexer.h"

#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace minipy {

namespace {

// "'x'", "end of line", "end of input", "byte 0x01" - for error messages.
std::string describeChar(const std::string& src, size_t i) {
    if (i >= src.size()) return "end of input";
    const unsigned char c = static_cast<unsigned char>(src[i]);
    if (c == '\n') return "end of line";
    if (c >= 0x21 && c <= 0x7E) return std::string("'") + static_cast<char>(c) + "'";
    if (c == ' ') return "a space";
    if (c == '\t') return "a tab";
    char buf[32];
    std::snprintf(buf, sizeof buf, "byte 0x%02X", c);
    return buf;
}

// Decodes the escapes of a string lexeme (including its quotes). The DFA has
// already guaranteed that only \n \t \\ \" occur.
std::string decodeString(const std::string& lexeme) {
    std::string out;
    for (size_t i = 1; i + 1 < lexeme.size(); ++i) {
        char c = lexeme[i];
        if (c == '\\' && i + 2 < lexeme.size()) {
            char e = lexeme[++i];
            switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                default: out += e; break;  // \\ and \"
            }
        } else {
            out += c;
        }
    }
    return out;
}

// Width of a run of leading whitespace: a tab advances to the next multiple of
// `tabSize` (8 is the rule Python uses), a space counts 1, '\r' counts 0.
int indentWidth(const std::string& ws, int tabSize = 8) {
    int w = 0;
    for (char c : ws) {
        if (c == ' ') ++w;
        else if (c == '\t') w = (w / tabSize + 1) * tabSize;
    }
    return w;
}

Token layoutToken(TokenKind k, int line, int col, const char* lexeme) {
    Token t;
    t.kind = k;
    t.lexeme = lexeme;
    t.line = line;
    t.column = col;
    t.synthetic = true;
    return t;
}

}  // namespace

LexResult tokenize(const std::string& src, const Automaton& dfa) {
    LexResult result;
    auto fail = [&](int line, int col, const std::string& msg) {
        result.ok = false;
        result.error = Diagnostic{Phase::Lexical, line, col, msg};
        return result;
    };

    size_t pos = 0;  // first pointer: start of the current lexeme
    int line = 1, col = 1;
    const size_t n = src.size();

    // Indentation step. Block structure is not a regular language (it needs to
    // count nesting, compare Chapter 2, p.77), so it is handled with a stack of
    // indentation widths on top of the DFA's tokens.
    std::vector<int> indents = {0};
    // Python also measures indentation with a tab counted as 1 column and rejects
    // a program where the two measurements disagree (mixing tabs and spaces).
    std::vector<int> indents1 = {0};
    bool lineStart = true;    // no significant token on the current line yet
    int lineIndent = 0;       // width of the current line's leading whitespace
    int lineIndent1 = 0;      // the same width with a tab counted as 1
    int parenDepth = 0;       // newlines inside ( ) do not end a statement

    while (pos < n) {
        // Second pointer `i` scans ahead through the DFA, remembering the last
        // position where the automaton was in an accepting state (longest match).
        int state = dfa.start;
        size_t i = pos;
        int lastAccept = -1;
        size_t lastEnd = pos;
        while (i < n) {
            const int nx = dfa.next(state, static_cast<unsigned char>(src[i]));
            if (nx < 0) break;
            state = nx;
            ++i;
            if (dfa.states[state].accepting) {
                lastAccept = state;
                lastEnd = i;
            }
        }

        if (lastAccept < 0) {
            // No prefix of the remaining input is accepted: lexical error.
            if (state == dfa.start) {
                return fail(line, col, "invalid character " + describeChar(src, pos) +
                                           " (no transition from the start state of automaton #" +
                                           std::to_string(dfa.id) + ")");
            }
            const DfaState& stuck = dfa.states[state];
            std::string msg = stuck.errorHint.empty()
                                  ? "unexpected " + describeChar(src, i) + " in token"
                                  : stuck.errorHint;
            msg += "; found " + describeChar(src, i);
            if (stuck.errorAtLexemeStart) return fail(line, col, msg);
            // Report at the offending character. Tokens never span lines, so the
            // column is the lexeme column plus the distance scanned.
            return fail(line, col + static_cast<int>(i - pos), msg);
        }

        Token tok;
        tok.kind = dfa.states[lastAccept].token;
        tok.lexeme = src.substr(pos, lastEnd - pos);
        tok.line = line;
        tok.column = col;

        // Attribute computation (Chapter 2, p.5): values for literals, reserved words.
        if (tok.kind == TokenKind::Identifier) {
            tok.kind = keywordKind(tok.lexeme);  // reserved-word table
        } else if (tok.kind == TokenKind::Integer) {
            if (tok.lexeme.size() > 1 && tok.lexeme[0] == '0') {
                return fail(line, col, "integer literal " + tok.lexeme +
                                           " has a leading zero (write it without leading zeros)");
            }
            unsigned long long v = 0;
            bool overflow = false;
            for (char d : tok.lexeme) {
                v = v * 10 + static_cast<unsigned>(d - '0');
                // 2147483648 is accepted here only so that -2147483648 (the smallest
                // int) can be written; the semantic phase rejects it without a minus.
                if (v > static_cast<unsigned long long>(kMaxIntLiteral) + 1) {
                    overflow = true;
                    break;
                }
            }
            if (overflow) {
                return fail(line, col, "integer literal " + tok.lexeme +
                                           " is too large for int (maximum is 2147483647)");
            }
            tok.intValue = static_cast<long long>(v);
        } else if (tok.kind == TokenKind::Double || tok.kind == TokenKind::Float) {
            const size_t intEnd = tok.lexeme.find_first_of(".eE");
            if (intEnd != std::string::npos && intEnd > 1 && tok.lexeme[0] == '0') {
                return fail(line, col, "number " + tok.lexeme +
                                           " has a leading zero (write it without leading zeros)");
            }
            std::string digits = tok.lexeme;
            if (tok.kind == TokenKind::Float) digits.pop_back();  // drop the 'f'
            tok.realValue = std::strtod(digits.c_str(), nullptr);
            const double limit = tok.kind == TokenKind::Float ? static_cast<double>(FLT_MAX) : DBL_MAX;
            if (!(tok.realValue <= limit)) {
                return fail(line, col, std::string(tok.kind == TokenKind::Float ? "float" : "double") +
                                           " literal " + tok.lexeme + " is too large");
            }
        } else if (tok.kind == TokenKind::String) {
            if (tok.lexeme.size() == 2 && lastEnd < n && src[lastEnd] == tok.lexeme[0]) {
                return fail(line, col, "triple-quoted strings (\"\"\"...\"\"\" or '''...''') are "
                                       "not supported; use a normal string with \\n for new lines");
            }
            tok.strValue = decodeString(tok.lexeme);
        }

        // ---- indentation step
        if (tok.kind == TokenKind::Whitespace) {
            if (lineStart) {
                lineIndent = indentWidth(tok.lexeme);
                lineIndent1 = indentWidth(tok.lexeme, 1);
            }
        } else if (tok.kind == TokenKind::Comment) {
            // comments never affect layout
        } else if (tok.kind == TokenKind::Newline) {
            // A NEWLINE ends a statement only outside parentheses and only on a
            // line that had a significant token (blank/comment lines are ignored).
            if (parenDepth == 0 && !lineStart) result.tokens.push_back(tok);
            lineStart = true;
            lineIndent = 0;
            lineIndent1 = 0;
        } else {
            if (lineStart && parenDepth == 0) {
                // Both measurements must agree on deeper / same / shallower.
                auto inconsistent = [&]() {
                    return (lineIndent > indents.back()) != (lineIndent1 > indents1.back()) ||
                           (lineIndent == indents.back()) != (lineIndent1 == indents1.back());
                };
                const std::string tabError = "inconsistent use of tabs and spaces in indentation";
                if (inconsistent()) return fail(line, col, tabError);
                if (lineIndent > indents.back()) {
                    indents.push_back(lineIndent);
                    indents1.push_back(lineIndent1);
                    result.tokens.push_back(layoutToken(TokenKind::Indent, line, 1, "INDENT"));
                } else {
                    while (lineIndent < indents.back()) {
                        indents.pop_back();
                        indents1.pop_back();
                        result.tokens.push_back(layoutToken(TokenKind::Dedent, line, 1, "DEDENT"));
                        if (inconsistent()) return fail(line, col, tabError);
                    }
                    if (lineIndent != indents.back()) {
                        return fail(line, col, "unindent does not match any outer indentation level");
                    }
                }
            }
            lineStart = false;
            if (tok.kind == TokenKind::LParen) ++parenDepth;
            if (tok.kind == TokenKind::RParen && parenDepth > 0) --parenDepth;
            result.tokens.push_back(tok);
        }

        // Advance the position counters over the lexeme.
        for (size_t k = pos; k < lastEnd; ++k) {
            if (src[k] == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
        }
        pos = lastEnd;
    }

    // Every statement line ends with NEWLINE, even the last one; then every open
    // block is closed with a DEDENT.
    if (!lineStart || (parenDepth > 0 && !result.tokens.empty() &&
                       result.tokens.back().kind != TokenKind::Newline)) {
        result.tokens.push_back(layoutToken(TokenKind::Newline, line, col, "\\n"));
    }
    while (indents.size() > 1) {
        indents.pop_back();
        result.tokens.push_back(layoutToken(TokenKind::Dedent, line, col, "DEDENT"));
    }
    result.tokens.push_back(layoutToken(TokenKind::EndOfInput, line, col, "$"));
    result.ok = true;
    return result;
}

}  // namespace minipy
