// minipyc.cpp - command-line front end for the MiniPy to C++ translator.
//
// Usage:
//   minipyc <input.minipy> [-o output.cpp] [--tokens] [--tree] [--symbols]
//           [--grammar] [--automaton] [--automaton-id N]
//   minipyc --demo              (translate the built-in demo program)
//
// Exit code 0 on success, 1 on a translation error, 2 on a usage/file error.
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "../core/Compiler.h"

#ifdef _WIN32
#include <windows.h>
#endif

using namespace minipy;

namespace {

std::string escapeLexeme(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else out += c;
    }
    return out;
}

void usage() {
    std::cerr << "usage: minipyc <input.minipy> [-o output.cpp] [--tokens] [--tree] [--symbols]\n"
                 "               [--grammar] [--automaton] [--automaton-id 1|2|3]\n"
                 "       minipyc --demo [...]\n"
                 "automaton ids: 1 = MiniPy standard, 2 = without comments, 3 = without strings\n";
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);  // the tree uses UTF-8 for the epsilon symbol
#endif
    std::string input, output;
    bool demo = false, showTokens = false, showTree = false, showSymbols = false;
    bool showGrammar = false, showAutomaton = false;
    int automatonId = 1;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-o" && i + 1 < argc) output = argv[++i];
        else if (a == "--demo") demo = true;
        else if (a == "--tokens") showTokens = true;
        else if (a == "--tree") showTree = true;
        else if (a == "--symbols") showSymbols = true;
        else if (a == "--grammar") showGrammar = true;
        else if (a == "--automaton") showAutomaton = true;
        else if (a == "--automaton-id" && i + 1 < argc) automatonId = std::atoi(argv[++i]);
        else if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (!a.empty() && a[0] == '-') { usage(); return 2; }
        else input = a;
    }
    if (input.empty() && !demo && !showGrammar && !showAutomaton) {
        usage();
        return 2;
    }

    // The same automaton store the GUI uses, with the three built-in automata.
    AutomatonStore store;
    store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 1));
    store.insert(makeAutomaton(AutomatonTemplate::MiniPyNoComments, 2));
    store.insert(makeAutomaton(AutomatonTemplate::MiniPyNoStrings, 3));
    const Automaton* dfa = store.find(automatonId);

    if (showGrammar) std::cout << grammarText() << "\n";
    if (showAutomaton) {
        if (!dfa) { std::cerr << "no automaton with ID " << automatonId << "\n"; return 2; }
        std::string def = dfa->formalDefinition();
        std::string clean;
        for (char c : def) if (c != '\r') clean += c;
        std::cout << clean << "\n";
    }
    if (input.empty() && !demo) return 0;

    std::string source;
    std::string sourceName = demo ? "demo" : input;
    if (demo) {
        source = demoProgram();
    } else {
        std::ifstream in(input, std::ios::binary);
        if (!in) { std::cerr << "cannot open " << input << "\n"; return 2; }
        std::ostringstream ss;
        ss << in.rdbuf();
        source = ss.str();
    }

    CompileResult r = compileMiniPy(source, dfa, sourceName);

    if (showTokens && r.lexOk) {
        std::cout << "# Tokens\n";
        for (size_t i = 0; i < r.tokens.size(); ++i) {
            const Token& t = r.tokens[i];
            std::cout << i + 1 << "\t" << tokenKindName(t.kind) << "\t" << escapeLexeme(t.lexeme)
                      << "\t" << t.line << ":" << t.column << (t.synthetic ? "\t(added)" : "") << "\n";
        }
        std::cout << "\n";
    }
    if (showTree && r.parseOk) std::cout << "# Derivation tree\n" << treeToText(*r.tree) << "\n";
    if (showSymbols && r.parseOk) {
        std::cout << "# Symbol table\nname\ttype\tfirst assigned\tC++ name\tassignments\n";
        for (const Symbol& s : r.symbols.entries) {
            std::cout << s.name << "\t" << typeName(s.type) << "\t" << s.line << ":" << s.column
                      << "\t" << s.cppName << "\t" << s.assignments << "\n";
        }
        std::cout << "\n# Attribute evaluation\n";
        for (const std::string& line : r.attributeTrace) std::cout << line << "\n";
        std::cout << "\n";
    }

    if (!r.ok) {
        for (const Diagnostic& d : r.diagnostics) std::cerr << formatDiagnostic(d) << "\n";
        return 1;
    }
    if (output.empty()) {
        if (showTokens || showTree || showSymbols) std::cout << "# Generated C++\n";
        std::cout << r.cpp;
    } else {
        std::ofstream out(output, std::ios::binary);
        if (!out) { std::cerr << "cannot write " << output << "\n"; return 2; }
        out << r.cpp;
        std::cerr << "wrote " << output << "\n";
    }
    return 0;
}
