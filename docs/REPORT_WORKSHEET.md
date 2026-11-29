# Report worksheet: MiniPy to C++ Translator

Use this worksheet to collect material for the report template
(`Theory of computation_Project_Report_Template.docx`). It does **not** contain report
prose: the questions are for you to answer in your own words. The template has three
content sections (Problem Description, Methodology, Experimentations and Results) after
the Team Composition block (project title, student names and IDs). The project brief also
asks the report to cover: objectives and scope, design and implementation details, the
automata and grammars used, algorithms and data structures, and test cases and results.

> **Reminder (from the template):** the use of AI tools must be clearly acknowledged in
> the report. Such tools may be used for assistance, inspiration or fixing grammar, but not
> for the full redaction of the report. This project's code and documents were produced
> with an AI coding assistant (Claude), so say so explicitly. Describe what it did
> (for example: generated the C++ source, tests and these notes) and what you did yourself
> (design decisions you checked, tests you ran, the report text you wrote).

---

## 0. Team Composition

- [ ] Project title (suggestion: *MiniPy to C++: a translator built from a DFA, an LL(1) grammar and an attributed grammar*)
- [ ] Student full names and IDs (maximum two students, Brief "Project Constraints")

## 1. Problem Description

Template prompt: *describe the theory of computation problem addressed in the project and the motivation.*

Questions to answer:
1. In one paragraph, what does the translator take as input and what does it produce? (Hint: Ch.1 p.1, the definition of a compiler.)
2. Which theory-of-computation models does the project connect, and why do they fit each phase? (DFA → regular token language, Ch.2 p.31/p.57; CFG → program structure, Ch.3 p.12; attributed grammar → context rules a CFG cannot express, Ch.3 p.34 "Semantic Problem".)
3. Why can't a regular expression or DFA check that parentheses balance, so that a grammar is needed? (Ch.2 p.77 "Non-Regular Languages", {0ⁿ1ⁿ}.)
4. Why can't the context-free grammar alone reject `x = x + 1`, `"a" - 2`, or using a variable that was assigned only inside an `if`? What extra information is needed?
5. Scope: which Python features does MiniPy support, and which are deliberately left out (README, "The MiniPy language")? Why stop there?
6. Why did you choose C++ as the target language and Python-like syntax as the source?

## 2. Methodology

Template prompt: *describe the models used, such as the automaton, the grammar, the lexical analyzer and the semantic analyzer.*
Material: `docs/DESIGN.md` sections 2–6.

### 2.1 Automaton and lexical analyzer
1. Write the 5-tuple (E, Σ, δ, e0, F) of automaton #1 (Ch.2 p.69). Copy the transition table from DESIGN.md §2, or from the *Automaton* tab's definition box.
2. Why is it deterministic? How does `Automaton::validate()` enforce this?
3. Explain the longest-match rule with an example (`printer` is IDENT, not PRINT followed by `er`) (Ch.2 p.123).
4. Why is `#` inside `"..."` not a comment? Point to state q3.
5. Data structure: why a fixed array of 16 structures? How do insert, delete (shift left) and search (linear) behave, and what is each one's complexity?
6. How does choosing automaton #2 (*without comments*) show that the lexer really uses the selected automaton?
7. Two-character operators: how do the states LT → LE show the longest-match rule for `<=`?
8. Indentation: why can't the DFA produce INDENT/DEDENT by itself (Ch.2 p.77)? Describe the stack of indentation widths and the error "unindent does not match any outer indentation level".

### 2.2 Grammar and parser
1. Give G = (VT, VN, P, S) with the 76 numbered productions (DESIGN.md §3, or `minipyc --grammar`). You may group them by part: statements and blocks, expressions.
2. Show the step from the ambiguous `E → E + E | E * E | …` (Ch.4 p.18) to precedence levels (Ch.4 p.19) and then to the left-recursion-free form (Ch.4 p.29). MiniPy has eight levels: `or`, `and`, `not`, comparisons, `+ -`, `* / // %`, unary, primary.
2b. How does `ElsePart → elif … | else … | ε` relate to left factoring of if/then/else (Ch.4 p.32–33)?
3. Fill in the look-ahead table: for each nonterminal, which token selects which production? Why does this make the parser predictive (no backtracking, Ch.4 p.9–11)?
4. Give the leftmost derivation of `x = 2 + 3 * 4` (Ch.3 p.27) and compare it with the tree in the GUI.
5. How is a derivation-tree node represented (`ParseNode`, compare Ch.4 p.61)? How are ε leaves made?

### 2.3 Semantic analyzer
1. List the attributes (`type` synthesized, `left` inherited, symbol table and `assigned` set threaded) and say which kind each one is (Ch.5 p.17).
2. Write the type equation for p54/p50 and the rule for p64 (DESIGN.md §5). Show the computation for `price * quantity + 2` using the *Symbol table* tab's evaluation trace.
3. Explain why `10 - 3 - 2` is grouped as `(10 - 3) - 2` even though `SumTail` is right-recursive.
4. Compare the symbol table and the `assigned` set with Ch.5's `d'`/`und` example (p.25–35). What is the same? What does MiniPy add (types, first location, merging the sets after if/else and loops)?
5. Why must the right-hand side be checked before the new variable is added?
6. Work through `examples/errors/semantic_maybe_unassigned.minipy`: what is `assigned` before the `if`, at the end of the `then` branch, and after the `if`?

### 2.4 Code generation
1. Give the type mapping (only int, double, float and string, with `using namespace std;`) and the declaration-versus-assignment rule.
2. How are C++ keywords handled (`class` becomes `class_`)? Why are names starting with `_` or containing `__` also renamed?
3. The translation is direct: `cout` prints `21.0` as `21` and `0.1 + 0.2` as `0.3`, while Python prints `21.0` and `0.30000000000000004`. Why is this difference accepted (README, "Plain-C++ differences")?
4. Why does int + float give float, and float + double give double? Compare with C++'s usual arithmetic conversions.
5. Why are variables first assigned inside an `if` or loop declared before that statement in C++ (Python vs C++ scope)?
6. Python and C++ differ for `-7 // 2` and `-7 % 2` (C++ rounds toward zero). Why is `7 / 2` translated as `double(7) / 2`? Which results stay the same as Python for non-negative numbers?
7. Why is MiniPy `bool` stored in a C++ `int`, and how is it printed as `True`/`False`?

## 3. Experimentations and Results

Template prompt: *present the algorithms used and the results obtained.*

### 3.1 Algorithms to describe (pseudo-code or short explanation)
- [ ] Longest-match DFA scanning loop (`Lexer.cpp`, `tokenize`)
- [ ] Determinism check (`Automaton::validate`)
- [ ] Predictive recursive descent with tree construction (`Parser.cpp`)
- [ ] Left-to-right attribute evaluation (`Semantic.cpp`, `Evaluator`)
- [ ] Code emission (`CodeGen.cpp`)

### 3.2 Actual test results (from `run_tests.bat`, 27 Nov 2026)

Build: `build.bat` with WinLibs MinGW-w64 GCC 16.2.0 (UCRT), Windows 11. Also built with CMake 4.4 + CTest (`100% tests passed out of 1`).

```
MiniPy to C++ translator - automated tests
C++ compiler for end-to-end tests: <WinLibs>/mingw64/bin/g++.exe

[ OK ] automaton store: insert, search, delete by ID
[ OK ] automaton store: duplicate ID rejected
[ OK ] automaton store: missing ID (find/delete/translate)
[ OK ] automaton store: invalid ID, non-deterministic, full
[ OK ] built-in automata are valid DFAs
[ OK ] lexer: demo line tokens, line and column
[ OK ] lexer: '#' inside a string is preserved
[ OK ] lexer: 'print' reserved, longest match
[ OK ] lexical error: invalid character
[ OK ] lexical error: unterminated string, bad escape
[ OK ] lexical error: leading zero, integer too large
[ OK ] lexer: double and float literals
[ OK ] lexer: INDENT/DEDENT, blank lines, joined lines
[ OK ] lexer uses the selected automaton's transitions
[ OK ] syntax error: missing parenthesis
[ OK ] syntax error: other cases
[ OK ] indentation errors
[ OK ] grammar table matches production numbers
[ OK ] derivation tree: productions and epsilon leaves
[ OK ] semantic: demo typo 'quanity' (undefined variable)
[ OK ] semantic: x = x + 1 as first statement fails
[ OK ] semantic: type errors (arithmetic, reassignment)
[ OK ] semantic: symbol table contents
[ OK ] semantic: definitely-assigned variables (if/while/for)
[ OK ] semantic: break, augmented ops, builtins, comparisons
[ OK ] semantic: int/float/double type rules
[ OK ] codegen: safe C++ names
[ OK ] codegen: int/double/float/string + using namespace std
[ OK ] end-to-end: demo program prints 3 lines
[ OK ] end-to-end: 10 - 3 - 2 prints 5
[ OK ] end-to-end: (2 + 3) * 4 prints 20
[ OK ] end-to-end: print("#") prints #
[ OK ] end-to-end: C++ keyword as identifier
[ OK ] end-to-end: string escapes
[ OK ] end-to-end: 32-bit int range
[ OK ] end-to-end: decimals printed by cout
[ OK ] end-to-end: if/elif/else, while, for, // %, builtins
[ OK ] semantic: input() placement, no str * int
[ OK ] robustness: tricky inputs a reviewer might try
[ OK ] end-to-end: write-only variable, int widened to double
[ OK ] end-to-end: input() with cin and getline

41 of 41 tests passed, 233 checks, 0 failed checks, 0 end-to-end runs skipped.
```

Re-run `run_tests.bat` on your own machine before submitting, and paste your own
`build\test_results.txt` if anything differs.

### 3.3 Test-case table (actual outputs, copied from the CLI and the tests)

| # | Input | Expected | Actual result |
|---|---|---|---|
| 1 | demo program (`examples/demo.minipy`) | prints `notebooks`, `23`, `18` | generated C++ compiled with g++ and printed `notebooks` / `23` / `18` |
| 2 | `print(10 - 3 - 2)` | `5` | `5` (C++: `cout << 10 - 3 - 2 << '\n';`) |
| 3 | `print((2 + 3) * 4)` | `20` | `20` (C++ keeps `(2 + 3) * 4`) |
| 4 | `print("#")  # comment` | `#` | `#` (string token `"#"`, comment dropped) |
| 5 | `class = 5` … `print(class)` | valid, uses a safe C++ name | C++ `int class_ = 5;`, program printed `15` / `10` |
| 6 | `y = x $ 2` (line 2) | lexical error | `Lexical error at line 2, column 7: invalid character '$' (no transition from the start state of automaton #1)` |
| 7 | `print((x + 2) * 3` (line 2) | syntax error | `Syntax error at line 2, column 6: '(' was never closed (missing ')')` |
| 8 | demo with `quanity` on line 4 | semantic error | `Semantic error at line 4, column 17: variable 'quanity' is used before it is assigned (did you mean 'quantity'?)` |
| 9 | `x = x + 1` (first line) | semantic error | `Semantic error at line 1, column 5: variable 'x' is used before it is assigned` |
| 10 | `n = name - 2` (name is str) | type error | `Semantic error at line 2, column 10: invalid arithmetic: operator '-' cannot be used with str and int: the left operand is str` |
| 11 | `x = 1` then `x = "one"` | type error | `Semantic error at line 2, column 1: incompatible reassignment: 'x' was first assigned an int value at line 1, column 1, but is now assigned a str value` |
| 12 | insert automaton with ID 7 twice | duplicate rejected | `an automaton with ID 7 already exists`, store keeps the original |
| 13 | find / delete ID 42 (absent) | not found | `find` returns null, `remove` returns NotFound; translating with no automaton gives a Setup error |
| 14 | `x = 1  # comment` with automaton #2 | lexical error at `#` | `Lexical error at line 1, column 8: invalid character '#' (no transition from the start state of automaton #2)` |
| 15 | `examples/decimals.minipy` (`price = 7.5`, `qty = 3`, `total = price * qty + 2`, …) | decimals printed by `cout` | C++ `double price = 7.5;`, `int qty = 3;`, `double total = ...;`, `float half = 2.5f * 2;`; program printed `24.5` / `0.3` / `21` / `5` / `12` |
| 16 | `total = 0` then `total = total + 2.5` | numbers mix as in Python | `total` is declared `double total = 0;`; the program prints `2.5` |
| 17 | `x = 2147483648` (and `x = -2147483648`) | rejected / accepted | `Semantic error at line 1, column 5: integer literal 2147483648 is too large for int (maximum is 2147483647)`; `-2147483648` translates and prints `-2147483648` |
| 18 | `examples/control_flow.minipy` (if/elif/else, while + continue, for with step -3, `//` `%`, chained comparison) | plain C++ loops and operators | C++ `for (int i = 1; i < 6; i++)`, `if (n % 3 == 0)`, `for (int k = 10; k > 0; k -= 3)`; printed `average: 30` / `grade B` / `37 3 1` / `True False` / `10` `7` `4` `1` |
| 19 | `examples/input_sum.minipy` with input `Ada`, `5` | reads with `getline` / `cin >>` | `Your name: A whole number: Hello Ada! The sum 1..n is 15` / `That sum is odd.` / `Average: 3` |
| 20 | `print(input())` and `s = "ab" * 3` | semantic errors | `input() can only be used as 'x = input(...)', 'x = int(input(...))' or 'x = float(input(...))'`; `repeating a str with '*' is not supported (C++ has no such operator)` |
| 21 | `examples/errors/semantic_maybe_unassigned.minipy` | semantic error | `Semantic error at line 6, column 7: variable 'bonus' might not have a value here: it is only assigned on some paths (for example inside an if without else, or inside a loop that may not run)` |
| 22 | `examples/errors/syntax_missing_indent.minipy` | syntax error | `Syntax error at line 3, column 1: expected an indented block after 'if' on line 2` |
| 23 | lines indented 8 spaces, then 4 | lexical error | `Lexical error at line 4, column 5: unindent does not match any outer indentation level` |
| 24 | `if x = 3:` | syntax error | `... expected an operator, ')', ':', ',' or end of line after the expression but found '=' (use '==' to compare values)` |
| 25 | `print(1 / 0)` | semantic error | `Semantic error at line 1, column 11: division by zero (Python raises ZeroDivisionError here)` |
| 26 | `x = 'single'` / `x = 5; y = 2` / `print(1.5e3, .5)` | accepted (Python forms) | translate and print `single`, `5`, `2`, `1500 0.5` |
| 27 | `x = """doc"""` | lexical error | `triple-quoted strings ("""...""" or '''...''') are not supported; use a normal string with \n for new lines` |
| 28 | a tab-indented line followed by an 8-space line in the same block | lexical error | `inconsistent use of tabs and spaces in indentation` (Python's TabError) |
| 29 | 1500 random token programs (fuzzing) | never crash | 20 translated, 1480 rejected with an error, 0 crashes |
| 30 | 150 random valid programs (fuzzing) | C++ compiles | 150 of 150 compiled with `g++ -Wall -Wextra -Werror` |

Questions:
1. Which tests show each phase (lexical, syntax, semantic, generation) working, and which show it rejecting bad input?
2. What does the end-to-end test prove that the unit tests do not? (It compiles and runs the generated C++ and compares the real output with the expected lines.)
3. Known limitations: int overflow is not detected (Python ints never overflow), functions/lists are not supported, `and`/`or` with non-bool values only work as conditions, and columns count characters, not tab stops. What would you add next?
4. How did you test that the translator does not break on unexpected input (rows 25–30: tricky inputs and fuzzing)? Why is "rejected with a clear message" an acceptable result for unsupported Python?

### 3.4 Screenshots to capture
Take these from `build\minipy_gui.exe` (use Windows+Shift+S):
- [ ] **S1** Main window after *Translate* on the demo, with the *Generated C++* tab open.
- [ ] **S2** A terminal compiling and running the saved `demo.cpp` and showing `notebooks / 23 / 18`.
- [ ] **S3** *Tokens* tab for the demo (show the line/column columns).
- [ ] **S4** *Derivation tree* tab, compact drawing of the demo, scrolled to line 4 (`total = price * quantity + 2`), showing SimpleStmt p8, Sum p49, TermTail p54 (`*`) and SumTail p50 (`+`).
- [ ] **S4a** The same tree with *Compact* unticked (full derivation with every ε), and with *Show as list*.
- [ ] **S4b** *Derivation tree* for `examples/control_flow.minipy`, showing an IfStmt with its Block (NEWLINE INDENT … DEDENT) and ElsePart.
- [ ] **S5** *Symbol table* tab, including the attribute-evaluation box.
- [ ] **S6** *Automaton* tab showing the diagram of automaton #1 (start state on the left, double-border accepting states, the INT → FRAC_DOT → DOUBLE → FLOAT chain, labelled edges) and the formal definition.
- [ ] **S7** *Automaton* tab after inserting ID 2 (*MiniPy without comments*) and after trying to insert ID 2 again (duplicate message), and after *Find* for an absent ID.
- [ ] **S8** Error demo: `quantity` → `quanity` on line 4, *Diagnostics* tab showing Semantic / 4 / 17 and an empty *Generated C++* tab.
- [ ] **S9** One lexical error and one syntax error (for example the files in `examples/errors/`).
- [ ] **S10** Console output of `run_tests.bat` showing `41 of 41 tests passed`.

## 4. AI acknowledgment (required)
- [ ] State which AI tool was used and for what (code, tests, documentation drafts).
- [ ] State what you verified yourself (ran the build and tests, checked the citations against the chapter PDFs, ran the demo).
- [ ] Confirm that the report text itself is your own writing.
