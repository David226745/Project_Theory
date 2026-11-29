// Diagnostics.cpp - formatting of compiler error reports.
#include "Diagnostics.h"

namespace minipy {

const char* phaseName(Phase p) {
    switch (p) {
        case Phase::Setup: return "Setup";
        case Phase::Lexical: return "Lexical";
        case Phase::Syntax: return "Syntax";
        case Phase::Semantic: return "Semantic";
    }
    return "?";
}

std::string formatDiagnostic(const Diagnostic& d) {
    std::string s = std::string(phaseName(d.phase)) + " error";
    if (d.line > 0) {
        s += " at line " + std::to_string(d.line) + ", column " + std::to_string(d.column);
    }
    s += ": " + d.message;
    return s;
}

}  // namespace minipy
