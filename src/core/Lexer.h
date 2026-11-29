// Lexer.h - DFA-driven lexical analysis.
//
// Course link: Chapter 2, p.3 "Role of a Lexical Analyzer" (read characters,
// eliminate spaces/comments, pass lexical units to the parser), Chapter 2, p.8
// "Source reading" (one pointer at the lexeme start, a second pointer scanning
// ahead), and Chapter 2, p.123 "Ambiguous source rules" (the longest match wins).
#pragma once

#include <string>
#include <vector>

#include "Automaton.h"
#include "Diagnostics.h"
#include "Token.h"

namespace minipy {

// Largest MiniPy integer literal (32-bit signed int: 2^31 - 1).
constexpr long long kMaxIntLiteral = 2147483647LL;

struct LexResult {
    bool ok = false;
    std::vector<Token> tokens;  // significant tokens, ending with NEWLINE, DEDENTs, EOF
    Diagnostic error;           // valid when ok == false
};

// Tokenises `source` using only the transitions of `dfa` to find tokens.
// - Whitespace and comment tokens are recognised by the DFA and then dropped.
// - Identifiers that are reserved words (print, if, while, ...) become keyword tokens.
// - Indentation step: a stack of indentation widths turns the leading whitespace
//   of each line into INDENT / DEDENT tokens (as Python does); blank and comment
//   lines are ignored, and newlines inside ( ) do not end a statement.
// - A NEWLINE is appended if the source does not end with one, then the DEDENTs
//   that close open blocks, then EOF.
// Stops at the first lexical error.
LexResult tokenize(const std::string& source, const Automaton& dfa);

}  // namespace minipy
