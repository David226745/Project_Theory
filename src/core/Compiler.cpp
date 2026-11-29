// Compiler.cpp - runs the phases in order and stops at the first failing phase.
#include "Compiler.h"

namespace minipy {

const char* demoProgram() {
    return "item = \"notebooks\"\n"
           "price = 7\n"
           "quantity = 3\n"
           "total = price * quantity + 2\n"
           "print(item)\n"
           "print(total)\n"
           "total = total - 5\n"
           "print(total)\n";
}

CompileResult compileMiniPy(const std::string& source, const Automaton* dfa,
                            const std::string& sourceName) {
    CompileResult r;
    if (!dfa) {
        r.diagnostics.push_back(Diagnostic{Phase::Setup, 0, 0,
                                           "no automaton is selected for lexical analysis"});
        return r;
    }

    // Phase 1: lexical analysis with the selected DFA.
    LexResult lex = tokenize(source, *dfa);
    if (!lex.ok) {
        r.diagnostics.push_back(lex.error);
        return r;
    }
    r.lexOk = true;
    r.tokens = std::move(lex.tokens);

    // Phase 2: syntax analysis -> derivation tree.
    ParseResult parse = parseProgram(r.tokens);
    if (!parse.ok) {
        r.diagnostics.push_back(parse.error);
        return r;
    }
    r.parseOk = true;
    r.tree = std::move(parse.root);

    // Phase 3: semantic analysis -> typed program + symbol table.
    SemanticResult sem = analyze(*r.tree);
    r.symbols = sem.program.symbols;
    r.attributeTrace = std::move(sem.attributeTrace);
    if (!sem.ok) {
        r.diagnostics = std::move(sem.errors);
        return r;
    }
    r.semanticOk = true;

    // Phase 4: code generation from the checked program.
    r.cpp = generateCpp(sem.program, sourceName);
    r.ok = true;
    return r;
}

}  // namespace minipy
