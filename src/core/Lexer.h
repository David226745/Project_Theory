#pragma once

#include <string>
#include <vector>

#include "Automaton.h"
#include "Diagnostics.h"
#include "Token.h"

namespace minipy {

constexpr long long kMaxIntLiteral = 2147483647LL;

struct LexResult {
    bool ok = false;
    std::vector<Token> tokens;
    Diagnostic error;
};

LexResult tokenize(const std::string& source, const Automaton& dfa);

}
