#pragma once

#include <memory>
#include <vector>

#include "Diagnostics.h"
#include "Grammar.h"
#include "Token.h"

namespace minipy {

struct ParseResult {
    bool ok = false;
    std::unique_ptr<ParseNode> root;
    Diagnostic error;
};

ParseResult parseProgram(const std::vector<Token>& tokens);

constexpr int kMaxNesting = 200;

}
