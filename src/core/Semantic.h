#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Diagnostics.h"
#include "Grammar.h"

namespace minipy {

enum class Type { Bool, Int, Float, Double, Str, Error };
bool isNumeric(Type t);
const char* typeName(Type t);

struct Expr {
    enum class Kind {
        BoolLit, IntLit, RealLit, StrLit, Var,
        Unary,
        Not,
        Binary,
        Logical,
        Compare,
        Group,
        Call
    };
    Kind kind = Kind::IntLit;
    Type type = Type::Error;
    bool conditionOnly = false;
    bool boolValue = false;
    long long intValue = 0;
    std::string literal;
    std::string strValue;
    std::string name;
    std::string op;
    std::unique_ptr<Expr> lhs, rhs;
    std::vector<std::unique_ptr<Expr>> operands;
    std::vector<std::string> ops;
    int line = 0, column = 0;
};

struct Stmt {
    enum class Kind { Assign, Print, If, While, For, Pass, Break, Continue };
    Kind kind = Kind::Assign;
    bool declares = false;
    std::string name;
    std::string op = "=";
    std::unique_ptr<Expr> value;
    std::vector<std::unique_ptr<Expr>> args;
    std::vector<std::unique_ptr<Expr>> conds;
    std::vector<std::vector<Stmt>> bodies;
    bool hasElse = false;
    std::vector<Stmt> elseBody;
    int line = 0, column = 0;
};

// the symbol table (one row)
struct Symbol {
    std::string name;
    std::string cppName;
    Type type = Type::Error;
    int line = 0, column = 0;
    int assignments = 0;
    int uses = 0;
};

// the symbol table
struct SymbolTable {
    std::vector<Symbol> entries;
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
    std::vector<Diagnostic> errors;
    std::vector<std::string> attributeTrace;
};

SemanticResult analyze(const ParseNode& root);

bool isBuiltinFunction(const std::string& name);

std::string safeCppName(const std::string& name, const std::vector<std::string>& takenNames);
bool isCppReservedWord(const std::string& name);

}
