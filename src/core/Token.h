#pragma once

#include <string>

namespace minipy {

enum class TokenKind {
    None,
    Identifier,
    Integer,
    Double,
    Float,
    String,
    KwPrint, KwIf, KwElif, KwElse, KwWhile, KwFor, KwIn, KwAnd, KwOr, KwNot,
    KwTrue, KwFalse, KwPass, KwBreak, KwContinue,
    Assign,
    Plus,
    Minus,
    Star,
    Slash,
    DSlash,
    Percent,
    PlusEq, MinusEq, StarEq, SlashEq, DSlashEq, PercentEq,
    EqEq,
    NotEq,
    Lt, Gt, Le, Ge,
    LParen,
    RParen,
    Colon,
    Comma,
    Semicolon,
    Newline,
    Indent,
    Dedent,
    EndOfInput,
    Whitespace,
    Comment
};

const char* tokenKindName(TokenKind k);

const char* tokenKindTerminal(TokenKind k);

bool isSkippedKind(TokenKind k);

TokenKind keywordKind(const std::string& word);

struct Token {
    TokenKind kind = TokenKind::None;
    std::string lexeme;
    int line = 0;
    int column = 0;
    bool synthetic = false;
    long long intValue = 0;
    double realValue = 0;
    std::string strValue;
};

std::string describeToken(const Token& t);

}
