// CodeGen.h - C++17 generation from the checked (typed) program.
//
// Course link: Chapter 1, p.13 - "The synthesis part constructs the desired target
// program from the intermediate representation and the information in the symbol
// table." The typed AST is our intermediate representation; the symbol table
// supplies each variable's C++ type and safe C++ name.
//
// The generated program uses only the types int, double, float and string for its
// variables, and starts with "using namespace std;".
//   MiniPy int -> int    double -> double    float -> float    str -> string
//   MiniPy bool -> int holding 0 or 1 (printed as True / False)
// Statements:
//   first assignment at the outermost level -> declaration  "int x = ...;"
//   first assignment inside a block         -> declaration placed before the
//                                              enclosing outermost statement, because
//                                              Python variables are visible after the
//                                              block (C++ block scope would hide them)
//   later assignment                        -> "x = ...;"
//   print(a, b)                             -> "cout << a << " " << b << '\n';"
//   if/elif/else, while, for-range          -> if/else if/else, while, for
// Python-specific behaviour (division by zero, // and % rounding toward minus
// infinity, printing of decimals, int()/float() parsing, input()) is implemented by
// small py_* helper functions that are added to the output only when used.
#pragma once

#include <string>

#include "Semantic.h"

namespace minipy {

// `sourceName` only appears in the header comment of the generated file.
std::string generateCpp(const CheckedProgram& program, const std::string& sourceName = "");

// Escapes bytes so that they form a valid C++ string literal body.
std::string cppStringLiteral(const std::string& value);

}  // namespace minipy
