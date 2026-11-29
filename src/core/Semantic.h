// Semantic.h - attribute evaluation, symbol table and the checked program.
//
// Course link: Chapter 5 "Attributed grammars".
//  * p.7-8: a synthesized attribute of the left-hand side is computed from the
//    attributes of the right-hand-side symbols. MiniPy's `type` attribute of every
//    expression nonterminal is synthesized (e.g. Term.type from Unary.type and
//    TermTail.type).
//  * p.17, p.22-24: inherited attributes flow top-down / left-to-right. The left
//    operand of every *Tail nonterminal is an inherited attribute (`left`), which is
//    how the right-recursive grammar still builds LEFT-associative operators:
//    10 - 3 - 2 = (10 - 3) - 2.
//  * p.25-35: the example that finds identifiers "used and not declared" threads an
//    inherited set of declared identifiers d' through Statements. MiniPy threads
//    the set of variables that are *definitely assigned* the same way, and merges
//    the sets where if-branches and loops join, so a variable assigned only inside
//    an if-branch cannot be used after it.
//  * p.36-38: the left-right evaluator LReval visits children left to right and
//    switches on the production applied at each node - analyze() does the same.
//
// The output is a typed abstract syntax tree (CheckedProgram) that the code
// generator consumes; code is never generated from an unchecked tree.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Diagnostics.h"
#include "Grammar.h"

namespace minipy {

// Numeric types are ordered bool < int < float < double; arithmetic widens to the
// larger one (bool takes part in arithmetic as an int, like Python's True == 1).
enum class Type { Bool, Int, Float, Double, Str, Error };
bool isNumeric(Type t);
const char* typeName(Type t);  // "bool", "int", "float", "double", "str", "<error>"

struct Expr {
    enum class Kind {
        BoolLit, IntLit, RealLit, StrLit, Var,
        Unary,    // op "-" or "+"; operand in lhs
        Not,      // operand in lhs
        Binary,   // op + - * / // %
        Logical,  // op "and" / "or"
        Compare,  // operands[0] ops[0] operands[1] ops[1] operands[2] ...
        Group,    // ( lhs )
        Call      // name(args...) for builtins: input int float str abs len min max
    };
    Kind kind = Kind::IntLit;
    Type type = Type::Error;      // synthesized attribute
    bool conditionOnly = false;   // and/or of non-bool values: allowed only as a condition
    bool boolValue = false;       // BoolLit
    long long intValue = 0;       // IntLit
    std::string literal;          // RealLit: source text, e.g. "3.5" or "2.5f"
    std::string strValue;         // StrLit (decoded)
    std::string name;             // Var / Call
    std::string op;               // Unary, Binary, Logical
    std::unique_ptr<Expr> lhs, rhs;
    std::vector<std::unique_ptr<Expr>> operands;  // Compare operands, Call arguments
    std::vector<std::string> ops;                 // Compare operators
    int line = 0, column = 0;
};

struct Stmt {
    enum class Kind { Assign, Print, If, While, For, Pass, Break, Continue };
    Kind kind = Kind::Assign;
    bool declares = false;      // first assignment of `name` (Assign, For)
    std::string name;           // Assign target / For loop variable
    std::string op = "=";       // Assign: "=", "+=", "-=", "*=", "/=", "//=", "%="
    std::unique_ptr<Expr> value;                // Assign value
    std::vector<std::unique_ptr<Expr>> args;    // Print arguments; For: range arguments
    std::vector<std::unique_ptr<Expr>> conds;   // If: one per if/elif; While: one
    std::vector<std::vector<Stmt>> bodies;      // If: one per cond; While/For: one
    bool hasElse = false;
    std::vector<Stmt> elseBody;
    int line = 0, column = 0;
};

struct Symbol {
    std::string name;     // MiniPy identifier
    std::string cppName;  // safe C++ identifier
    Type type = Type::Error;
    int line = 0, column = 0;  // location of the first assignment
    int assignments = 0;
    int uses = 0;
};

struct SymbolTable {
    std::vector<Symbol> entries;  // in order of first assignment
    Symbol* find(const std::string& name);
    const Symbol* find(const std::string& name) const;
};

struct CheckedProgram {
    std::vector<Stmt> statements;
    SymbolTable symbols;
};

struct SemanticResult {
    bool ok = false;
    CheckedProgram program;
    std::vector<Diagnostic> errors;          // all semantic errors, in source order
    std::vector<std::string> attributeTrace; // how attributes were computed
};

// Evaluates the attributes over the derivation tree produced by parseProgram().
SemanticResult analyze(const ParseNode& root);

// Builtin functions MiniPy understands (input, int, float, str, abs, len, min, max).
bool isBuiltinFunction(const std::string& name);

// Maps a MiniPy identifier to a C++ identifier that is not a keyword, reserved
// name or common macro, and is distinct from every other name in `takenNames`.
// Exposed for testing.
std::string safeCppName(const std::string& name, const std::vector<std::string>& takenNames);
bool isCppReservedWord(const std::string& name);

}  // namespace minipy
