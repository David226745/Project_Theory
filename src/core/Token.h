// Token.h - lexical units produced by the MiniPy lexer.
//
// Course link: Chapter 2, p.5 "Lexemes, lexical units, and attributes" defines a
// token as (lexical unit, lexeme, attribute). Chapter 2, p.7 shows tokens carrying
// line/position information. Our Token records exactly that: kind (lexical unit),
// lexeme (the matched text), line/column, and a decoded attribute value for
// integer, decimal and string literals.
#pragma once

#include <string>

namespace minipy {

// Lexical units of MiniPy. Whitespace and Comment are recognised by the DFA but
// are "insignificant characters" (Chapter 2, p.3) and are dropped before parsing.
// Indent/Dedent are produced by the indentation step that follows the DFA.
enum class TokenKind {
    None,        // not an accepting token (used for non-accepting DFA states)
    Identifier,  // [A-Za-z_][A-Za-z0-9_]*  (not a reserved word)
    Integer,     // [0-9]+  (decimal, no leading zeros, fits in 32-bit signed int)
    Double,      // [0-9]+ . [0-9]+        e.g. 3.5   -> C++ double
    Float,       // [0-9]+ . [0-9]+ f      e.g. 2.5f  -> C++ float
    String,      // "..." or '...' with escapes \n \t \\ \" \'
    // reserved words (recognised as identifiers by the DFA, then looked up)
    KwPrint, KwIf, KwElif, KwElse, KwWhile, KwFor, KwIn, KwAnd, KwOr, KwNot,
    KwTrue, KwFalse, KwPass, KwBreak, KwContinue,
    // operators and punctuation
    Assign,      // =
    Plus,        // +
    Minus,       // -
    Star,        // *
    Slash,       // /
    DSlash,      // //
    Percent,     // %
    PlusEq, MinusEq, StarEq, SlashEq, DSlashEq, PercentEq,  // += -= *= /= //= %=
    EqEq,        // ==
    NotEq,       // !=
    Lt, Gt, Le, Ge,  // < > <= >=
    LParen,      // (
    RParen,      // )
    Colon,       // :
    Comma,       // ,
    Semicolon,   // ;  (separates statements on one line)
    // layout
    Newline,     // end of a logical line
    Indent,      // a line starts deeper than the previous block level
    Dedent,      // a line returns to an outer block level
    EndOfInput,  // $ - end-of-input marker used by the parser
    Whitespace,  // spaces, tabs, carriage returns (skipped)
    Comment      // '#' up to end of line (skipped)
};

// Human-readable token class name, e.g. "IDENT", "INT", "NEWLINE".
const char* tokenKindName(TokenKind k);

// Grammar terminal symbol used in productions, e.g. "id", "int", "NEWLINE", "+".
const char* tokenKindTerminal(TokenKind k);

// True for token kinds that the lexer discards (whitespace, comments).
bool isSkippedKind(TokenKind k);

// Reserved-word lookup: returns the keyword kind for `word`, or Identifier.
TokenKind keywordKind(const std::string& word);

struct Token {
    TokenKind kind = TokenKind::None;
    std::string lexeme;      // exact source text (for strings: including quotes)
    int line = 0;            // 1-based line of first character
    int column = 0;          // 1-based column (byte offset in the line + 1)
    bool synthetic = false;  // NEWLINE/INDENT/DEDENT/EOF added by the lexer
    long long intValue = 0;  // attribute of Integer tokens
    double realValue = 0;    // attribute of Double/Float tokens
    std::string strValue;    // attribute of String tokens (escapes decoded)
};

// Describes a token for error messages: "identifier 'x'", "end of line", "')'".
std::string describeToken(const Token& t);

}  // namespace minipy
