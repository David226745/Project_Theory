// test_main.cpp - automated tests for the MiniPy to C++ translator core.
//
// No external framework: each TEST is a function, CHECK records failures.
// End-to-end tests translate MiniPy, compile the generated C++ with the C++
// compiler given in MINIPY_TEST_CXX (set by the build), run it and compare the
// actual output with the expected lines.
//
// Usage: minipy_tests [work-directory]   (default: current directory)
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "../src/core/Compiler.h"

using namespace minipy;

#ifndef MINIPY_TEST_CXX
#define MINIPY_TEST_CXX ""
#endif

namespace {

int g_failures = 0, g_checks = 0, g_skipped = 0;
std::string g_workDir = ".";
std::string g_current;
std::vector<std::string> g_report;  // one line per test (for the report worksheet)

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++g_failures;                                                                 \
            std::cout << "    FAILED: " #cond "  (" << __FILE__ << ":" << __LINE__ << ")\n"; \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                   \
    do {                                                                                 \
        ++g_checks;                                                                      \
        auto va_ = (a);                                                                  \
        auto vb_ = (b);                                                                  \
        if (!(va_ == vb_)) {                                                             \
            ++g_failures;                                                                \
            std::cout << "    FAILED: " #a " == " #b "\n      actual:   " << va_         \
                      << "\n      expected: " << vb_ << "  (" << __LINE__ << ")\n";      \
        }                                                                                \
    } while (0)

const Automaton& standardDfa() {
    static Automaton a = makeAutomaton(AutomatonTemplate::MiniPyStandard, 1);
    return a;
}

CompileResult compile(const std::string& src) { return compileMiniPy(src, &standardDfa(), "test"); }

std::string firstError(const CompileResult& r) {
    return r.diagnostics.empty() ? "" : formatDiagnostic(r.diagnostics.front());
}

// Translates, compiles with the external C++ compiler and runs the program.
// Returns false (and marks the test skipped) when no compiler is configured.
bool runGenerated(const std::string& name, const std::string& src, std::string* output,
                  std::string* cppOut = nullptr, const std::string& stdinText = "",
                  std::string* errOut = nullptr) {
    CompileResult r = compile(src);
    if (!r.ok) {
        *output = "<translation failed: " + firstError(r) + ">";
        return true;
    }
    if (cppOut) *cppOut = r.cpp;
    const std::string cxx = MINIPY_TEST_CXX;
    if (cxx.empty()) {
        ++g_skipped;
        std::cout << "    SKIPPED end-to-end run (no C++ compiler configured)\n";
        return false;
    }
    const std::string base = g_workDir + "/e2e_" + name;
    {
        std::ofstream f(base + ".cpp", std::ios::binary);
        f << r.cpp;
    }
#ifdef _WIN32
    const std::string exe = base + ".exe";
#else
    const std::string exe = base + ".out";
#endif
    std::string cmd = "\"\"" + cxx + "\" -std=c++17 -Wall -Wextra -Werror -o \"" + exe + "\" \"" +
                      base + ".cpp\" > \"" + base + ".compile.txt\" 2>&1\"";
#ifndef _WIN32
    cmd = cmd.substr(1, cmd.size() - 2);
#endif
    if (std::system(cmd.c_str()) != 0) {
        std::ifstream log(base + ".compile.txt");
        std::stringstream ss;
        ss << log.rdbuf();
        *output = "<C++ compilation failed>\n" + ss.str();
        return true;
    }
    {
        std::ofstream f(base + ".in.txt", std::ios::binary);
        f << stdinText;
    }
    std::string run = "\"\"" + exe + "\" < \"" + base + ".in.txt\" > \"" + base + ".out.txt\" 2> \"" +
                      base + ".err.txt\"\"";
#ifndef _WIN32
    run = run.substr(1, run.size() - 2);
#endif
    std::system(run.c_str());
    auto readClean = [](const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        std::string out;
        for (char c : ss.str())
            if (c != '\r') out += c;
        return out;
    };
    *output = readClean(base + ".out.txt");
    if (errOut) *errOut = readClean(base + ".err.txt");
    return true;
}

// ============================================================ automaton store

void test_store_insert_search_delete() {
    AutomatonStore store;
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 1)) == AutomatonStore::Result::Ok);
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyNoComments, 2)) == AutomatonStore::Result::Ok);
    CHECK_EQ(store.count(), 2);
    CHECK(store.find(2) != nullptr);
    CHECK_EQ(store.find(2)->name, std::string("MiniPy without comments"));
    CHECK_EQ(store.indexOf(2), 1);
    CHECK(store.remove(1) == AutomatonStore::Result::Ok);
    CHECK(store.find(1) == nullptr);
    CHECK_EQ(store.indexOf(2), 0);  // later entries shift left in the array
    CHECK_EQ(store.count(), 1);
}

void test_store_duplicate_id() {
    AutomatonStore store;
    std::string why;
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 7)) == AutomatonStore::Result::Ok);
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyNoStrings, 7), &why) ==
          AutomatonStore::Result::DuplicateId);
    CHECK_EQ(why, std::string("an automaton with ID 7 already exists"));
    CHECK_EQ(store.count(), 1);
    CHECK_EQ(store.find(7)->name, std::string("MiniPy standard"));  // original kept
}

void test_store_missing_id() {
    AutomatonStore store;
    store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 1));
    CHECK(store.find(42) == nullptr);
    CHECK(store.remove(42) == AutomatonStore::Result::NotFound);
    CHECK_EQ(store.count(), 1);
    // Translating with a missing (null) automaton is a Setup error.
    CompileResult r = compileMiniPy("print(1)\n", store.find(42));
    CHECK(!r.ok);
    CHECK(r.diagnostics.size() == 1 && r.diagnostics[0].phase == Phase::Setup);
}

void test_store_invalid_and_full() {
    AutomatonStore store;
    std::string why;
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 0), &why) ==
          AutomatonStore::Result::InvalidId);
    Automaton nd = makeAutomaton(AutomatonTemplate::MiniPyStandard, 5);
    nd.transitions.push_back(DfaTransition{0, 2, charsOf("a"), "a"});  // 'a' already goes to IDENT
    CHECK(store.insert(nd, &why) == AutomatonStore::Result::InvalidAutomaton);
    CHECK(why.find("not deterministic") != std::string::npos);
    for (int id = 1; id <= AutomatonStore::kCapacity; ++id)
        CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, id)) == AutomatonStore::Result::Ok);
    CHECK(store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 99)) == AutomatonStore::Result::Full);
}

void test_builtin_automata_are_valid_dfas() {
    for (AutomatonTemplate t : {AutomatonTemplate::MiniPyStandard, AutomatonTemplate::MiniPyNoComments,
                                AutomatonTemplate::MiniPyNoStrings}) {
        std::string why;
        Automaton a = makeAutomaton(t, 1);
        CHECK(a.validate(&why));
    }
}

// ============================================================ lexer

void test_lexer_demo_tokens() {
    LexResult r = tokenize("total = price * quantity + 2\n", standardDfa());
    CHECK(r.ok);
    std::vector<TokenKind> kinds;
    for (const Token& t : r.tokens) kinds.push_back(t.kind);
    std::vector<TokenKind> expect = {TokenKind::Identifier, TokenKind::Assign, TokenKind::Identifier,
                                     TokenKind::Star, TokenKind::Identifier, TokenKind::Plus,
                                     TokenKind::Integer, TokenKind::Newline, TokenKind::EndOfInput};
    CHECK(kinds == expect);
    CHECK_EQ(r.tokens[4].lexeme, std::string("quantity"));
    CHECK_EQ(r.tokens[4].line, 1);
    CHECK_EQ(r.tokens[4].column, 17);
    CHECK_EQ(r.tokens[6].intValue, 2LL);
}

void test_lexer_hash_inside_string_preserved() {
    LexResult r = tokenize("print(\"#\")  # a real comment\n", standardDfa());
    CHECK(r.ok);
    CHECK_EQ(r.tokens[2].kind == TokenKind::String, true);
    CHECK_EQ(r.tokens[2].lexeme, std::string("\"#\""));
    CHECK_EQ(r.tokens[2].strValue, std::string("#"));
    CHECK_EQ(r.tokens[3].kind == TokenKind::RParen, true);
    CHECK_EQ(r.tokens[4].kind == TokenKind::Newline, true);  // comment dropped
}

void test_lexer_print_is_reserved_word() {
    LexResult r = tokenize("print(printer)\n", standardDfa());
    CHECK(r.ok);
    CHECK(r.tokens[0].kind == TokenKind::KwPrint);
    CHECK(r.tokens[2].kind == TokenKind::Identifier);  // longest match: "printer"
}

void test_lexical_error_invalid_character() {
    CompileResult r = compile("x = 5\ny = x $ 2\n");
    CHECK(!r.ok);
    CHECK_EQ(firstError(r), std::string("Lexical error at line 2, column 7: invalid character '$' "
                                        "(no transition from the start state of automaton #1)"));
    CHECK(r.cpp.empty());
}

void test_lexical_error_unterminated_string_and_escape() {
    CompileResult r1 = compile("s = \"abc\n");
    CHECK(!r1.ok && r1.diagnostics[0].phase == Phase::Lexical);
    CHECK_EQ(r1.diagnostics[0].column, 5);
    CHECK(r1.diagnostics[0].message.find("unterminated string") != std::string::npos);
    CompileResult r2 = compile("s = \"a\\qb\"\n");
    CHECK(!r2.ok && r2.diagnostics[0].phase == Phase::Lexical);
    CHECK(r2.diagnostics[0].message.find("invalid escape") != std::string::npos);
}

void test_lexical_error_integer_literals() {
    CompileResult r1 = compile("x = 007\n");
    CHECK(!r1.ok && r1.diagnostics[0].message.find("leading zero") != std::string::npos);
    CompileResult r2 = compile("x = 2147483648\n");
    CHECK(!r2.ok && r2.diagnostics[0].message.find("too large for int") != std::string::npos);
    CompileResult r3 = compile("x = 2147483647\nprint(x)\n");
    CHECK(r3.ok);
}

void test_lexer_decimal_literals() {
    LexResult r = tokenize("a = 3.25\nb = 0.5f\nc = 10\n", standardDfa());
    CHECK(r.ok);
    CHECK(r.tokens[2].kind == TokenKind::Double);
    CHECK_EQ(r.tokens[2].lexeme, std::string("3.25"));
    CHECK_EQ(r.tokens[2].realValue, 3.25);
    CHECK(r.tokens[6].kind == TokenKind::Float);
    CHECK_EQ(r.tokens[6].lexeme, std::string("0.5f"));
    CHECK(r.tokens[10].kind == TokenKind::Integer);
    // "3." has no digit after the point: INT 3 is matched, then '.' needs a digit.
    CompileResult bad = compile("x = 3.\n");
    CHECK(!bad.ok && bad.diagnostics[0].phase == Phase::Lexical);
    CHECK(bad.diagnostics[0].message.find("decimal point must be followed by a digit") !=
          std::string::npos);
    // Exponents and a leading point are accepted, as in Python.
    LexResult ex = tokenize("a = 1.5e3\nb = 2e-3\nc = .5\nd = 1E2f\n", standardDfa());
    CHECK(ex.ok);
    CHECK(ex.tokens[2].kind == TokenKind::Double && ex.tokens[2].realValue == 1500.0);
    CHECK(ex.tokens[6].kind == TokenKind::Double && ex.tokens[6].realValue == 0.002);
    CHECK(ex.tokens[10].kind == TokenKind::Double && ex.tokens[10].realValue == 0.5);
    CHECK(ex.tokens[14].kind == TokenKind::Float && ex.tokens[14].realValue == 100.0);
    CompileResult lead = compile("x = 00.5\n");
    CHECK(!lead.ok && lead.diagnostics[0].message.find("leading zero") != std::string::npos);
}

void test_semantic_numeric_types() {
    CompileResult r = compile("i = 2\nf = 1.5f\nd = 2.5\na = i * f\nb = f + d\nc = i - d\n");
    CHECK(r.ok);
    CHECK(r.symbols.find("a")->type == Type::Float);   // int * float = float
    CHECK(r.symbols.find("b")->type == Type::Double);  // float + double = double
    CHECK(r.symbols.find("c")->type == Type::Double);  // int - double = double
    CHECK(r.cpp.find("float a = i * f;") != std::string::npos);
    CHECK(r.cpp.find("double b = f + d;") != std::string::npos);
    // Numbers mix as in Python: a variable gets the widest number type it is assigned.
    CompileResult r2 = compile("d = 2.5\nd = 3\n");
    CHECK(r2.ok && r2.symbols.find("d")->type == Type::Double);
    CompileResult w = compile("total = 0\nprint(total)\ntotal = total + 2.5\n");
    CHECK(w.ok);
    CHECK(w.symbols.find("total")->type == Type::Double);
    CHECK(w.cpp.find("double total = 0;") != std::string::npos);
    // ...but a number and a str never mix.
    CompileResult r2b = compile("d = 2.5\nd = \"x\"\n");
    CHECK_EQ(firstError(r2b), std::string("Semantic error at line 2, column 1: incompatible "
                                          "reassignment: 'd' was first assigned a double value at "
                                          "line 1, column 1, but is now assigned a str value"));
    CompileResult r3 = compile("s = \"x\"\nt = s + 1.5\n");
    CHECK(!r3.ok && r3.diagnostics[0].message.find("a str can only be added to another str") !=
                        std::string::npos);
    // '/' always gives a double for ints (Python's true division); comparisons give bool.
    CompileResult r4 = compile("q = 7 / 2\nok = q > 3\n");
    CHECK(r4.ok);
    CHECK(r4.symbols.find("q")->type == Type::Double);
    CHECK(r4.symbols.find("ok")->type == Type::Bool);
    CHECK(r4.cpp.find("int ok = q > 3;") != std::string::npos);  // bool stored in an int
}

void test_codegen_types_and_namespace() {
    CompileResult r = compile("n = 1\nd = 2.5\nf = 0.5f\ns = \"x\"\nprint(d)\n");
    CHECK(r.ok);
    CHECK(r.cpp.find("using namespace std;") != std::string::npos);
    CHECK(r.cpp.find("int n = 1;") != std::string::npos);
    CHECK(r.cpp.find("double d = 2.5;") != std::string::npos);
    CHECK(r.cpp.find("float f = 0.5f;") != std::string::npos);
    CHECK(r.cpp.find("string s = \"x\";") != std::string::npos);
    CHECK(r.cpp.find("long long") == std::string::npos);
    CHECK(r.cpp.find("std::") == std::string::npos);
    // The demo prints no decimals, so its output has no helper function.
    CHECK(compile(demoProgram()).cpp.find("py_str") == std::string::npos);
}

void test_lexer_uses_selected_automaton() {
    Automaton noComments = makeAutomaton(AutomatonTemplate::MiniPyNoComments, 2);
    const std::string src = "x = 1  # comment\nprint(x)\n";
    CHECK(compileMiniPy(src, &standardDfa()).ok);
    CompileResult r = compileMiniPy(src, &noComments);
    CHECK(!r.ok);
    CHECK_EQ(firstError(r), std::string("Lexical error at line 1, column 8: invalid character '#' "
                                        "(no transition from the start state of automaton #2)"));
}

// ============================================================ parser

void test_syntax_error_missing_parenthesis() {
    CompileResult r = compile("x = 1\nprint((x + 2) * 3\n");
    CHECK(!r.ok);
    CHECK(r.lexOk && !r.parseOk);
    // Newlines inside ( ) are joined, so the error points at the '(' that was never closed.
    CHECK_EQ(firstError(r), std::string("Syntax error at line 2, column 6: '(' was never closed "
                                        "(missing ')')"));
    CHECK(r.cpp.empty());
}

void test_syntax_error_other_cases() {
    CHECK_EQ(compile("x = \n").diagnostics.at(0).phase == Phase::Syntax, true);
    CHECK(compile("x = 2 + 3)\n").diagnostics.at(0).message.find("unmatched ')'") != std::string::npos);
    CHECK(compile("print 5\n").diagnostics.at(0).message.find("expected '(' after 'print'") !=
          std::string::npos);
    CHECK(compile("5 = x\n").diagnostics.at(0).message.find("expected a statement") != std::string::npos);
    CHECK(compile("x = 3\nif x = 3:\n    print(x)\n").diagnostics.at(0).message.find("use '=='") !=
          std::string::npos);
    CHECK(compile("print(3 ** 2)\n").diagnostics.at(0).message.find("'**' powers are not supported") !=
          std::string::npos);
}

void test_indentation_errors() {
    CHECK_EQ(firstError(compile("x = 1\n    y = 2\n")),
             std::string("Syntax error at line 2, column 1: unexpected indent (this line is indented "
                         "but no block was opened with ':' on the line before)"));
    CHECK_EQ(firstError(compile("x = 1\nif x > 0:\nprint(x)\n")),
             std::string("Syntax error at line 3, column 1: expected an indented block after 'if' on "
                         "line 2"));
    CHECK_EQ(firstError(compile("x = 5\nif x > 1:\n        y = 1\n    z = 2\n")),
             std::string("Lexical error at line 4, column 5: unindent does not match any outer "
                         "indentation level"));
    CHECK(compile("x = 1\nelse:\n    x = 2\n").diagnostics.at(0).message.find("without a matching 'if'") !=
          std::string::npos);
}

void test_lexer_indent_dedent_tokens() {
    LexResult r = tokenize("if x:\n    y = 1\n\n    # comment\nz = 2\n", standardDfa());
    CHECK(r.ok);
    std::string kinds;
    for (const Token& t : r.tokens) kinds += std::string(tokenKindName(t.kind)) + " ";
    // Blank and comment-only lines produce no tokens; the block is closed by DEDENT.
    CHECK_EQ(kinds, std::string("IF IDENT COLON NEWLINE INDENT IDENT ASSIGN INT NEWLINE DEDENT "
                                "IDENT ASSIGN INT NEWLINE EOF "));
    // Newlines inside parentheses are joined into one logical line.
    LexResult j = tokenize("print(1,\n      2)\n", standardDfa());
    CHECK(j.ok);
    CHECK_EQ(j.tokens.size(), static_cast<size_t>(8));  // print ( 1 , 2 ) NEWLINE EOF
}

void test_grammar_table_matches_enum() {
    const auto& P = grammarProductions();
    CHECK_EQ(P.size(), static_cast<size_t>(P_Count));
    bool ordered = true;
    for (size_t i = 0; i < P.size(); ++i) ordered = ordered && P[i].number == static_cast<int>(i + 1);
    CHECK(ordered);
    CHECK_EQ(productionText(P_Sum), std::string("p49: Sum -> Term SumTail"));
}

void test_derivation_tree_productions() {
    CompileResult r = compile("x = 2 + 3 * 4\n");
    CHECK(r.parseOk);
    const ParseNode& root = *r.tree;
    CHECK_EQ(root.label, std::string("Program"));
    CHECK_EQ(root.production, static_cast<int>(P_Program));
    const ParseNode& stmtList = root.child(0);
    CHECK_EQ(stmtList.production, static_cast<int>(P_StmtList_More));
    const ParseNode& stmt = stmtList.child(0);
    CHECK_EQ(stmt.production, static_cast<int>(P_Stmt_Simple));
    const ParseNode& simple = stmt.child(0);
    CHECK_EQ(simple.production, static_cast<int>(P_Simple_Assign));
    CHECK(simple.child(0).terminal && simple.child(0).token.lexeme == "x");
    // Expr -> AndExpr OrTail -> NotExpr AndTail -> Comparison -> Sum CompTail
    const ParseNode& sum = simple.child(2).child(0).child(0).child(0).child(0);
    CHECK_EQ(sum.label, std::string("Sum"));
    const ParseNode& tail = sum.child(1);
    CHECK_EQ(tail.production, static_cast<int>(P_SumTail_Plus));    // + Term SumTail
    const ParseNode& rightTerm = tail.child(1);                         // the Term for 3 * 4
    CHECK_EQ(rightTerm.child(1).production, static_cast<int>(P_TermTail_More));
    CHECK_EQ(rightTerm.child(1).child(0).production, static_cast<int>(P_MulOp_Star));
    // Last StmtList derives epsilon and has an epsilon leaf.
    const ParseNode& lastList = stmtList.child(1);
    CHECK_EQ(lastList.production, static_cast<int>(P_StmtList_Eps));
    CHECK(lastList.children.size() == 1 && lastList.children[0]->epsilon);
}

// ============================================================ semantic analysis

void test_semantic_undefined_variable_demo_typo() {
    std::string src = demoProgram();
    src.replace(src.find("price * quantity"), 16, "price * quanity");
    CompileResult r = compile(src);
    CHECK(!r.ok && r.parseOk && !r.semanticOk);
    CHECK_EQ(firstError(r), std::string("Semantic error at line 4, column 17: variable 'quanity' is "
                                        "used before it is assigned (did you mean 'quantity'?)"));
    CHECK(r.cpp.empty());
}

void test_semantic_rhs_checked_before_declaration() {
    CompileResult r = compile("x = x + 1\n");
    CHECK(!r.ok);
    CHECK_EQ(firstError(r), std::string("Semantic error at line 1, column 5: variable 'x' is used "
                                        "before it is assigned"));
}

void test_semantic_type_errors() {
    CompileResult r1 = compile("name = \"Ada\"\nn = name - 2\n");
    CHECK(!r1.ok);
    CHECK_EQ(firstError(r1), std::string("Semantic error at line 2, column 10: invalid arithmetic: "
                                         "operator '-' cannot be used with str and int: the left "
                                         "operand is str"));
    CompileResult r2 = compile("x = 1\nx = \"one\"\n");
    CHECK(!r2.ok);
    CHECK_EQ(firstError(r2), std::string("Semantic error at line 2, column 1: incompatible "
                                         "reassignment: 'x' was first assigned an int value at line 1, "
                                         "column 1, but is now assigned a str value"));
}

void test_semantic_symbol_table() {
    CompileResult r = compile(demoProgram());
    CHECK(r.ok);
    CHECK_EQ(r.symbols.entries.size(), static_cast<size_t>(4));
    const Symbol* total = r.symbols.find("total");
    CHECK(total != nullptr);
    CHECK(total->type == Type::Int);
    CHECK_EQ(total->line, 4);
    CHECK_EQ(total->column, 1);
    CHECK_EQ(total->assignments, 2);
    CHECK(r.symbols.find("item")->type == Type::Str);
}

void test_semantic_definite_assignment() {
    // Assigned only inside an if without else: may have no value afterwards.
    CHECK(compile("x = 1\nif x > 0:\n    y = 1\nprint(y)\n").diagnostics.at(0).message.find(
              "might not have a value here") != std::string::npos);
    // Assigned in every branch: fine, and declared before the if in C++.
    CompileResult ok = compile("x = 1\nif x > 0:\n    y = 1\nelse:\n    y = 2\nprint(y)\n");
    CHECK(ok.ok);
    CHECK(ok.cpp.find("    int y = 0;\n    if (x > 0) {") != std::string::npos);
    // while True ... break: the value assigned before the break is available.
    CHECK(compile("while True:\n    n = 3\n    break\nprint(n)\n").ok);
    // A for loop over a non-empty literal range always assigns its variable.
    CHECK(compile("for i in range(3):\n    pass\nprint(i)\n").ok);
    CHECK(!compile("n = 0\nfor i in range(n):\n    pass\nprint(i)\n").ok);
}

void test_semantic_statements_and_builtins() {
    CHECK_EQ(firstError(compile("break\n")),
             std::string("Semantic error at line 1, column 1: 'break' can only be used inside a "
                         "while or for loop"));
    CompileResult div = compile("x = 1\nx /= 2\n");  // x becomes a double, as in Python
    CHECK(div.ok && div.symbols.find("x")->type == Type::Double);
    CHECK(compile("s = \"a\"\ns -= 1\n").diagnostics.at(0).message.find("invalid arithmetic") !=
          std::string::npos);
    CHECK(compile("print(foo(3))\n").diagnostics.at(0).message.find("unknown function 'foo'") !=
          std::string::npos);
    CHECK(compile("x = 5\nprint(x == \"5\")\n").diagnostics.at(0).message.find(
              "cannot compare int with str") != std::string::npos);
    CHECK(compile("a = 1 or 2\n").diagnostics.at(0).message.find("can only be used as a condition") !=
          std::string::npos);
    CHECK(compile("for i in range(1, 9, 0):\n    pass\n").diagnostics.at(0).message.find(
              "step must not be zero") != std::string::npos);
    CompileResult r = compile("s = input(\"name? \")\nn = int(input())\nprint(str(n) + s, len(s))\n");
    CHECK(r.ok);
    CHECK(r.symbols.find("s")->type == Type::Str);
    CHECK(r.symbols.find("n")->type == Type::Int);
}

void test_safe_cpp_names() {
    CHECK_EQ(safeCppName("class", {"class"}), std::string("class_"));
    CHECK_EQ(safeCppName("class", {"class", "class_"}), std::string("class_2"));
    CHECK_EQ(safeCppName("_x", {"_x"}), std::string("v_x"));
    CHECK_EQ(safeCppName("a__b", {"a__b"}), std::string("a_b"));
    CHECK_EQ(safeCppName("price", {"price"}), std::string("price"));
    CHECK_EQ(safeCppName("NULL", {"NULL"}), std::string("NULL_"));
}

// ============================================================ end to end

void test_e2e_demo() {
    std::string out, cpp;
    if (!runGenerated("demo", demoProgram(), &out, &cpp)) return;
    CHECK_EQ(out, std::string("notebooks\n23\n18\n"));
    CHECK(cpp.find("string item = \"notebooks\";") != std::string::npos);
    CHECK(cpp.find("int total = price * quantity + 2;") != std::string::npos);
    CHECK(cpp.find("    total = total - 5;") != std::string::npos);  // assignment, not declaration
}

void test_e2e_left_associative_subtraction() {
    std::string out, cpp;
    if (!runGenerated("subtraction", "print(10 - 3 - 2)\n", &out, &cpp)) return;
    CHECK_EQ(out, std::string("5\n"));
}

void test_e2e_parentheses() {
    std::string out, cpp;
    if (!runGenerated("parentheses", "print((2 + 3) * 4)\nprint(2 + 3 * 4)\n", &out, &cpp)) return;
    CHECK_EQ(out, std::string("20\n14\n"));
    CHECK(cpp.find("(2 + 3) * 4") != std::string::npos);
}

void test_e2e_hash_in_string() {
    std::string out;
    if (!runGenerated("hash", "print(\"#\")  # comment after the call\n", &out)) return;
    CHECK_EQ(out, std::string("#\n"));
}

void test_e2e_cpp_keyword_identifier() {
    std::string out, cpp;
    const std::string src = "class = 5\nint = class * 2\nclass = class + int\nprint(class)\nprint(int)\n";
    if (!runGenerated("keyword", src, &out, &cpp)) return;
    CHECK_EQ(out, std::string("15\n10\n"));
    CHECK(cpp.find("int class_ = 5;") != std::string::npos);
    CHECK(cpp.find("int int_ = class_ * 2;") != std::string::npos);
}

void test_e2e_strings_and_escapes() {
    std::string out;
    const std::string src = "msg = \"say \\\"hi\\\"\\tback\\\\slash\"\nprint(msg)\nmsg = \"line1\\nline2\"\nprint(msg)\n";
    if (!runGenerated("strings", src, &out)) return;
    CHECK_EQ(out, std::string("say \"hi\"\tback\\slash\nline1\nline2\n"));
}

void test_e2e_int_range() {
    std::string out;
    if (!runGenerated("intrange", "big = 2147483647\nprint(big - 7)\nprint(0 - 5 * 3)\n", &out)) return;
    CHECK_EQ(out, std::string("2147483640\n-15\n"));
}

// Decimals are printed by plain cout (6 significant digits, no ".0").
void test_e2e_decimals_plain_cout() {
    std::string out, cpp;
    const std::string src =
        "price = 7.5\nqty = 3\ntotal = price * qty + 2\nprint(total)\n"  // 24.5
        "print(0.1 + 0.2)\n"                                               // 0.3
        "print(7.0 * 3)\n"                                                 // 21
        "print(10000000000000000.0)\n"                                     // 1e+16
        "print(0.0001)\nprint(0.00001)\n"                                  // 0.0001 / 1e-05
        "half = 2.5f * 2\nprint(half)\nprint(0.1f)\n"                      // 5 / 0.1
        "print(7 / 2)\n";                                                  // 3.5 (true division)
    if (!runGenerated("decimals", src, &out, &cpp)) return;
    CHECK_EQ(out, std::string("24.5\n0.3\n21\n1e+16\n0.0001\n1e-05\n5\n0.1\n3.5\n"));
    CHECK(cpp.find("cout << double(7) / 2 << '\\n';") != std::string::npos);
}

// Control flow, comparisons, logic and builtins, translated to plain C++.
void test_e2e_control_flow() {
    std::string out, cpp;
    const std::string src =
        "scores = 0\n"
        "count = 0\n"
        "for i in range(1, 6):\n"
        "    scores += i * 10\n"
        "    count += 1\n"
        "average = scores / count\n"
        "print(\"average:\", average)\n"
        "if average >= 90:\n"
        "    grade = \"A\"\n"
        "elif average >= 25:\n"
        "    grade = \"B\"\n"
        "else:\n"
        "    grade = \"C\"\n"
        "print(\"grade\", grade)\n"
        "n = 10\n"
        "total = 0\n"
        "while n > 0:\n"
        "    if n % 3 == 0:\n"
        "        n -= 1\n"
        "        continue\n"
        "    total += n\n"
        "    n -= 1\n"
        "print(total, 7 // 2, 7 % 2, 7 / 2, 7.5 // 2, 7.5 % 2)\n"
        "done = total > 20 and not (n != 0)\n"
        "print(done, 3 < 5 < 4, \"x\" + str(12) + str(True))\n"
        "for k in range(10, 0, -3):\n"
        "    print(k)\n"
        "print(abs(-4), len(\"hello\"), max(3, 9.5, 2), min(\"pear\", \"apple\"))\n"
        "flag = False\n"
        "if not flag: print(\"not flag\")\n"
        "x = int(\"  42 \") + int(3.9) + int(True)\n"
        "print(x, float(\"2.5\") * 2, 10 / 4, 10 // 4)\n"
        "print()\n"
        "print(0.1 + 0.2 == 0.3, 1 == 1.0)\n";
    if (!runGenerated("control", src, &out, &cpp)) return;
    CHECK_EQ(out, std::string("average: 30\n"
                              "grade B\n"
                              "37 3 1 3.5 3 1.5\n"
                              "True False x12True\n"
                              "10\n7\n4\n1\n"
                              "4 5 9.5 apple\n"
                              "not flag\n"
                              "46 5 2.5 2\n"
                              "\n"
                              "False True\n"));
    // A direct translation: no helper functions, plain C++ loops and operators.
    CHECK(cpp.find("py_") == std::string::npos);
    CHECK(cpp.find("for (int i = 1; i < 6; i++) {") != std::string::npos);
    CHECK(cpp.find("if (n % 3 == 0) {") != std::string::npos);
    CHECK(cpp.find("for (int k = 10; k > 0; k -= 3) {") != std::string::npos);
}

void test_e2e_input() {
    std::string out, cpp;
    const std::string src =
        "name = input(\"Name: \")\n"
        "n = int(input())\n"
        "total = 0\n"
        "while n > 0:\n"
        "    total += n\n"
        "    n -= 1\n"
        "print(\"Hello\", name + \"!\", total)\n";
    if (!runGenerated("input", src, &out, &cpp, "Ada Lovelace\n4\n")) return;
    CHECK_EQ(out, std::string("Name: Hello Ada Lovelace! 10\n"));
    CHECK(cpp.find("getline(cin >> ws, name);") != std::string::npos);
    CHECK(cpp.find("cin >> n;") != std::string::npos);
}

// Inputs a reviewer is likely to try. Each must either translate to C++ that
// compiles cleanly, or be rejected with a clear message - never crash.
void test_robustness_tricky_inputs() {
    // Accepted Python forms
    CHECK(compile("").ok);
    CHECK(compile("# only a comment").ok);
    CHECK(compile("\n\n   \n").ok);
    CHECK(compile("x = 'single'\nprint(x, 'it\\'s')\n").ok);
    CHECK(compile("x = 5;\nprint(x); y = 2; print(y);\n").ok);
    CHECK(compile("if True: a = 1; b = 2\nprint(a + b)\n").ok);   // if True always runs
    CHECK(compile("x = -2147483648\nprint(x)\n").ok);
    CHECK(compile("x = 1\r\nif x == 1:\r\n    print(\"crlf\")\r\n").ok);
    CHECK(compile("for i in range(3):\n    for j in range(2):\n        print(i, j)\n").ok);
    CHECK(compile("main = 1\nstd = 2\ncout = 3\nstring = 4\nprint(main + std + cout + string)\n").ok);
    // Clear rejections
    auto message = [](const std::string& src) {
        CompileResult r = compile(src);
        return r.ok ? std::string("<accepted>") : r.diagnostics.at(0).message;
    };
    CHECK(message("print(1 / 0)\n").find("division by zero") != std::string::npos);
    CHECK(message("x = 5\nx //= 0\n").find("division by zero") != std::string::npos);
    CHECK(message("x = 2147483648\n").find("too large for int") != std::string::npos);
    CHECK(message("x = \"\"\"doc\"\"\"\n").find("triple-quoted strings") != std::string::npos);
    CHECK(message("if True:\n\tx = 1\n        y = 2\n").find("inconsistent use of tabs and spaces") !=
          std::string::npos);
    CHECK(message("def f(x):\n    return x\n") != "<accepted>");
    CHECK(message("nums = [1, 2, 3]\n").find("invalid character '['") != std::string::npos);
    CHECK(message("x = 2 ** 10\n").find("'**' powers are not supported") != std::string::npos);
    CHECK(message("café = 1\n").find("invalid character") != std::string::npos);
    std::string deep = "x = " + std::string(250, '(') + "1" + std::string(250, ')') + "\n";
    CHECK(message(deep).find("nested too deeply") != std::string::npos);
}

// A variable that is only updated with += (never read) must not make g++ -Werror fail.
void test_e2e_write_only_variable_and_widening() {
    std::string out, cpp;
    const std::string src = "a = 1\na += 3\ntotal = 0\nfor i in range(4):\n    total = total + 0.5\n"
                            "print(total)\n";
    if (!runGenerated("writeonly", src, &out, &cpp)) return;
    CHECK_EQ(out, std::string("2\n"));  // cout prints 2.0 as 2
    CHECK(cpp.find("[[maybe_unused]] int a = 1;") != std::string::npos);
    CHECK(cpp.find("double total = 0;") != std::string::npos);
}

void test_semantic_plain_cpp_limits() {
    CHECK(compile("print(input())\n").diagnostics.at(0).message.find("input() can only be used as") !=
          std::string::npos);
    CHECK(compile("s = \"ab\" * 3\n").diagnostics.at(0).message.find("repeating a str") !=
          std::string::npos);
}

struct TestCase {
    const char* name;
    void (*fn)();
};

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) g_workDir = argv[1];
    const TestCase tests[] = {
        {"automaton store: insert, search, delete by ID", test_store_insert_search_delete},
        {"automaton store: duplicate ID rejected", test_store_duplicate_id},
        {"automaton store: missing ID (find/delete/translate)", test_store_missing_id},
        {"automaton store: invalid ID, non-deterministic, full", test_store_invalid_and_full},
        {"built-in automata are valid DFAs", test_builtin_automata_are_valid_dfas},
        {"lexer: demo line tokens, line and column", test_lexer_demo_tokens},
        {"lexer: '#' inside a string is preserved", test_lexer_hash_inside_string_preserved},
        {"lexer: 'print' reserved, longest match", test_lexer_print_is_reserved_word},
        {"lexical error: invalid character", test_lexical_error_invalid_character},
        {"lexical error: unterminated string, bad escape", test_lexical_error_unterminated_string_and_escape},
        {"lexical error: leading zero, integer too large", test_lexical_error_integer_literals},
        {"lexer: double and float literals", test_lexer_decimal_literals},
        {"lexer: INDENT/DEDENT, blank lines, joined lines", test_lexer_indent_dedent_tokens},
        {"lexer uses the selected automaton's transitions", test_lexer_uses_selected_automaton},
        {"syntax error: missing parenthesis", test_syntax_error_missing_parenthesis},
        {"syntax error: other cases", test_syntax_error_other_cases},
        {"indentation errors", test_indentation_errors},
        {"grammar table matches production numbers", test_grammar_table_matches_enum},
        {"derivation tree: productions and epsilon leaves", test_derivation_tree_productions},
        {"semantic: demo typo 'quanity' (undefined variable)", test_semantic_undefined_variable_demo_typo},
        {"semantic: x = x + 1 as first statement fails", test_semantic_rhs_checked_before_declaration},
        {"semantic: type errors (arithmetic, reassignment)", test_semantic_type_errors},
        {"semantic: symbol table contents", test_semantic_symbol_table},
        {"semantic: definitely-assigned variables (if/while/for)", test_semantic_definite_assignment},
        {"semantic: break, augmented ops, builtins, comparisons", test_semantic_statements_and_builtins},
        {"semantic: int/float/double type rules", test_semantic_numeric_types},
        {"codegen: safe C++ names", test_safe_cpp_names},
        {"codegen: int/double/float/string + using namespace std", test_codegen_types_and_namespace},
        {"end-to-end: demo program prints 3 lines", test_e2e_demo},
        {"end-to-end: 10 - 3 - 2 prints 5", test_e2e_left_associative_subtraction},
        {"end-to-end: (2 + 3) * 4 prints 20", test_e2e_parentheses},
        {"end-to-end: print(\"#\") prints #", test_e2e_hash_in_string},
        {"end-to-end: C++ keyword as identifier", test_e2e_cpp_keyword_identifier},
        {"end-to-end: string escapes", test_e2e_strings_and_escapes},
        {"end-to-end: 32-bit int range", test_e2e_int_range},
        {"end-to-end: decimals printed by cout", test_e2e_decimals_plain_cout},
        {"end-to-end: if/elif/else, while, for, // %, builtins", test_e2e_control_flow},
        {"semantic: input() placement, no str * int", test_semantic_plain_cpp_limits},
        {"robustness: tricky inputs a reviewer might try", test_robustness_tricky_inputs},
        {"end-to-end: write-only variable, int widened to double", test_e2e_write_only_variable_and_widening},
        {"end-to-end: input() with cin and getline", test_e2e_input},
    };
    std::cout << "MiniPy to C++ translator - automated tests\n";
    std::cout << "C++ compiler for end-to-end tests: "
              << (std::string(MINIPY_TEST_CXX).empty() ? "(none)" : MINIPY_TEST_CXX) << "\n\n";
    int passed = 0, total = 0;
    for (const TestCase& t : tests) {
        const int before = g_failures, skippedBefore = g_skipped;
        std::cout << "[RUN ] " << t.name << "\n";
        t.fn();
        ++total;
        const bool ok = g_failures == before;
        const bool skipped = g_skipped != skippedBefore;
        if (ok) ++passed;
        std::cout << (ok ? (skipped ? "[SKIP] " : "[ OK ] ") : "[FAIL] ") << t.name << "\n";
    }
    std::cout << "\n" << passed << " of " << total << " tests passed, " << g_checks << " checks, "
              << g_failures << " failed checks, " << g_skipped << " end-to-end runs skipped.\n";
    return g_failures == 0 ? 0 : 1;
}
