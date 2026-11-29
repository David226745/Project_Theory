// Diagnostics.h - error reports produced by every compiler phase.
//
// Course link: Chapter 1, p.1 and p.12 - the compiler must "report any errors in
// the source program" and "provide informative messages, so the user can take
// corrective action". Each diagnostic names the phase, line, column and reason.
#pragma once

#include <string>

namespace minipy {

enum class Phase {
    Setup,     // e.g. no automaton selected for the lexer
    Lexical,   // Chapter 2 - invalid character, unterminated string, ...
    Syntax,    // Chapter 4 - token sequence not derivable from the grammar
    Semantic   // Chapter 5 - use before assignment, type errors, ...
};

const char* phaseName(Phase p);

struct Diagnostic {
    Phase phase = Phase::Setup;
    int line = 0;
    int column = 0;
    std::string message;
};

// "Semantic error at line 4, column 17: variable 'quanity' is used before ..."
std::string formatDiagnostic(const Diagnostic& d);

}  // namespace minipy
