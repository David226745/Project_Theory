// Compiler.h - the full pipeline: lexer -> parser -> semantic analysis -> C++.
//
// Course link: Chapter 1, p.14-15 "Structure of a Compiler" - a sequence of
// phases, each transforming one representation into the next, with the symbol
// table shared between phases. This facade is GUI-independent so it can be
// tested directly (tests/ and the minipyc command-line tool use it).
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
    bool ok = false;               // true only when C++ was generated
    bool lexOk = false, parseOk = false, semanticOk = false;
    std::vector<Token> tokens;     // available when lexOk
    std::unique_ptr<ParseNode> tree;  // available when parseOk
    SymbolTable symbols;           // filled by semantic analysis (even on errors)
    std::vector<std::string> attributeTrace;
    std::vector<Diagnostic> diagnostics;  // empty when ok
    std::string cpp;               // generated C++; EMPTY whenever ok == false
};

// Translates MiniPy `source` using `dfa` for lexical analysis. A null `dfa`
// produces a Setup diagnostic.
CompileResult compileMiniPy(const std::string& source, const Automaton* dfa,
                            const std::string& sourceName = "");

// The demo program from the project specification.
const char* demoProgram();

}  // namespace minipy
