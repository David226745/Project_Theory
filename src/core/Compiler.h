#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Automaton.h"
#include "CodeGen.h"
#include "Diagnostics.h"
#include "Grammar.h"
#include "Lexer.h"
#include "Parser.h"
#include "Semantic.h"

namespace minipy {

struct CompileResult {
    bool ok = false;
    bool lexOk = false, parseOk = false, semanticOk = false;
    std::vector<Token> tokens;
    std::unique_ptr<ParseNode> tree;
    SymbolTable symbols;
    std::vector<std::string> attributeTrace;
    std::vector<Diagnostic> diagnostics;
    std::string cpp;
};

CompileResult compileMiniPy(const std::string& source, const Automaton* dfa,
                            const std::string& sourceName = "");

const char* demoProgram();

}
