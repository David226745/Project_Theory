#pragma once

#include <string>

namespace minipy {

enum class Phase {
    Setup,
    Lexical,
    Syntax,
    Semantic
};

const char* phaseName(Phase p);

// phase, line, column and reason
struct Diagnostic {
    Phase phase = Phase::Setup;
    int line = 0;
    int column = 0;
    std::string message;
};

std::string formatDiagnostic(const Diagnostic& d);

}
