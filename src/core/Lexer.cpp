#include "Lexer.h"

#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace minipy {

namespace {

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

std::string decodeString(const std::string& lexeme) {
    std::string out;
    for (size_t i = 1; i + 1 < lexeme.size(); ++i) {
        char c = lexeme[i];
        if (c == '\\' && i + 2 < lexeme.size()) {
            char e = lexeme[++i];
            switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                default: out += e; break;
            }
        } else {
            out += c;
        }
    }
    return out;
}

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

}

LexResult tokenize(const std::string& src, const Automaton& dfa) {
    LexResult result;
    auto fail = [&](int line, int col, const std::string& msg) {
        result.ok = false;
        result.error = Diagnostic{Phase::Lexical, line, col, msg};
        return result;
    };

    size_t pos = 0;
    int line = 1, col = 1;
    const size_t n = src.size();

    std::vector<int> indents = {0};
    std::vector<int> indents1 = {0};
    bool lineStart = true;
    int lineIndent = 0;
    int lineIndent1 = 0;
    int parenDepth = 0;
    
    // reads one character at a time … groups them into tokens
    while (pos < n) {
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

        // longest match
        if (lastAccept < 0) {
            // lexical error, e.g. $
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
            return fail(line, col + static_cast<int>(i - pos), msg);
        }

        Token tok;
        tok.kind = dfa.states[lastAccept].token;
        tok.lexeme = src.substr(pos, lastEnd - pos);
        tok.line = line;
        tok.column = col;

        if (tok.kind == TokenKind::Identifier) {
            // reserved-word table
            tok.kind = keywordKind(tok.lexeme);
        } else if (tok.kind == TokenKind::Integer) {
            if (tok.lexeme.size() > 1 && tok.lexeme[0] == '0') {
                return fail(line, col, "integer literal " + tok.lexeme +
                                           " has a leading zero (write it without leading zeros)");
            }
            unsigned long long v = 0;
            bool overflow = false;
            for (char d : tok.lexeme) {
                v = v * 10 + static_cast<unsigned>(d - '0');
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
            if (tok.kind == TokenKind::Float) digits.pop_back();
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

        if (tok.kind == TokenKind::Whitespace) {
            if (lineStart) {
                lineIndent = indentWidth(tok.lexeme);
                lineIndent1 = indentWidth(tok.lexeme, 1);
            }
        } else if (tok.kind == TokenKind::Comment) {
        } else if (tok.kind == TokenKind::Newline) {
            if (parenDepth == 0 && !lineStart) result.tokens.push_back(tok);
            lineStart = true;
            lineIndent = 0;
            lineIndent1 = 0;
        } else {
            if (lineStart && parenDepth == 0) {
                auto inconsistent = [&]() {
                    return (lineIndent > indents.back()) != (lineIndent1 > indents1.back()) ||
                           (lineIndent == indents.back()) != (lineIndent1 == indents1.back());
                };
                const std::string tabError = "inconsistent use of tabs and spaces in indentation";
                if (inconsistent()) return fail(line, col, tabError);
                // stack that produces INDENT and DEDENT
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

}
