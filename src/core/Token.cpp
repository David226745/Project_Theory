// Token.cpp - names, reserved words and descriptions of MiniPy lexical units.
#include "Token.h"

#include <map>

namespace minipy {

namespace {

struct KindInfo {
    TokenKind kind;
    const char* name;      // token class shown in the token table
    const char* terminal;  // grammar terminal symbol
};

const KindInfo kInfo[] = {
    {TokenKind::None, "NONE", "?"},
    {TokenKind::Identifier, "IDENT", "id"},
    {TokenKind::Integer, "INT", "int"},
    {TokenKind::Double, "DOUBLE", "double"},
    {TokenKind::Float, "FLOAT", "float"},
    {TokenKind::String, "STRING", "string"},
    {TokenKind::KwPrint, "PRINT", "print"},
    {TokenKind::KwIf, "IF", "if"},
    {TokenKind::KwElif, "ELIF", "elif"},
    {TokenKind::KwElse, "ELSE", "else"},
    {TokenKind::KwWhile, "WHILE", "while"},
    {TokenKind::KwFor, "FOR", "for"},
    {TokenKind::KwIn, "IN", "in"},
    {TokenKind::KwAnd, "AND", "and"},
    {TokenKind::KwOr, "OR", "or"},
    {TokenKind::KwNot, "NOT", "not"},
    {TokenKind::KwTrue, "TRUE", "True"},
    {TokenKind::KwFalse, "FALSE", "False"},
    {TokenKind::KwPass, "PASS", "pass"},
    {TokenKind::KwBreak, "BREAK", "break"},
    {TokenKind::KwContinue, "CONTINUE", "continue"},
    {TokenKind::Assign, "ASSIGN", "="},
    {TokenKind::Plus, "PLUS", "+"},
    {TokenKind::Minus, "MINUS", "-"},
    {TokenKind::Star, "STAR", "*"},
    {TokenKind::Slash, "SLASH", "/"},
    {TokenKind::DSlash, "DSLASH", "//"},
    {TokenKind::Percent, "PERCENT", "%"},
    {TokenKind::PlusEq, "PLUS_EQ", "+="},
    {TokenKind::MinusEq, "MINUS_EQ", "-="},
    {TokenKind::StarEq, "STAR_EQ", "*="},
    {TokenKind::SlashEq, "SLASH_EQ", "/="},
    {TokenKind::DSlashEq, "DSLASH_EQ", "//="},
    {TokenKind::PercentEq, "PERCENT_EQ", "%="},
    {TokenKind::EqEq, "EQ", "=="},
    {TokenKind::NotEq, "NE", "!="},
    {TokenKind::Lt, "LT", "<"},
    {TokenKind::Gt, "GT", ">"},
    {TokenKind::Le, "LE", "<="},
    {TokenKind::Ge, "GE", ">="},
    {TokenKind::LParen, "LPAREN", "("},
    {TokenKind::RParen, "RPAREN", ")"},
    {TokenKind::Colon, "COLON", ":"},
    {TokenKind::Comma, "COMMA", ","},
    {TokenKind::Semicolon, "SEMI", ";"},
    {TokenKind::Newline, "NEWLINE", "NEWLINE"},
    {TokenKind::Indent, "INDENT", "INDENT"},
    {TokenKind::Dedent, "DEDENT", "DEDENT"},
    {TokenKind::EndOfInput, "EOF", "$"},
    {TokenKind::Whitespace, "WHITESPACE", "WHITESPACE"},
    {TokenKind::Comment, "COMMENT", "COMMENT"},
};

const KindInfo& info(TokenKind k) {
    for (const KindInfo& i : kInfo)
        if (i.kind == k) return i;
    return kInfo[0];
}

}  // namespace

const char* tokenKindName(TokenKind k) { return info(k).name; }
const char* tokenKindTerminal(TokenKind k) { return info(k).terminal; }

bool isSkippedKind(TokenKind k) {
    return k == TokenKind::Whitespace || k == TokenKind::Comment;
}

TokenKind keywordKind(const std::string& word) {
    static const std::map<std::string, TokenKind> words = {
        {"print", TokenKind::KwPrint}, {"if", TokenKind::KwIf},
        {"elif", TokenKind::KwElif},   {"else", TokenKind::KwElse},
        {"while", TokenKind::KwWhile}, {"for", TokenKind::KwFor},
        {"in", TokenKind::KwIn},       {"and", TokenKind::KwAnd},
        {"or", TokenKind::KwOr},       {"not", TokenKind::KwNot},
        {"True", TokenKind::KwTrue},   {"False", TokenKind::KwFalse},
        {"pass", TokenKind::KwPass},   {"break", TokenKind::KwBreak},
        {"continue", TokenKind::KwContinue}};
    auto it = words.find(word);
    return it == words.end() ? TokenKind::Identifier : it->second;
}

std::string describeToken(const Token& t) {
    switch (t.kind) {
        case TokenKind::Identifier: return "identifier '" + t.lexeme + "'";
        case TokenKind::Integer: return "integer " + t.lexeme;
        case TokenKind::Double: return "double " + t.lexeme;
        case TokenKind::Float: return "float " + t.lexeme;
        case TokenKind::String: return "string " + t.lexeme;
        case TokenKind::Newline: return "end of line";
        case TokenKind::Indent: return "an indented line (unexpected indent)";
        case TokenKind::Dedent: return "the end of the indented block";
        case TokenKind::EndOfInput: return "end of input";
        default:
            if (keywordKind(t.lexeme) != TokenKind::Identifier) return "keyword '" + t.lexeme + "'";
            return "'" + t.lexeme + "'";
    }
}

}  // namespace minipy
