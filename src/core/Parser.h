// Parser.h - predictive recursive-descent parser for MiniPy.
//
// Course link: Chapter 4, p.6 (LL parsing builds a leftmost derivation), p.9-11
// (LL(1) / predictive parsing without backtracking), p.46 (one procedure per
// nonterminal; a terminal on an arc is checked with `accept`), and p.59-70
// ("Derivation tree implementation": each procedure records the production it
// applies in the current node and creates one child per right-hand-side symbol).
#pragma once

#include <memory>
#include <vector>

#include "Diagnostics.h"
#include "Grammar.h"
#include "Token.h"

namespace minipy {

struct ParseResult {
    bool ok = false;
    std::unique_ptr<ParseNode> root;  // derivation tree when ok
    Diagnostic error;                 // first syntax error when !ok
};

// Parses the token sequence produced by tokenize() (must end with EOF).
ParseResult parseProgram(const std::vector<Token>& tokens);

// Maximum nesting of parentheses accepted (protects the recursive parser).
constexpr int kMaxNesting = 200;

}  // namespace minipy
