# MiniPy to C++ Translator

A Theory of Computation course project. MiniPy programs (a small language with
Python-like syntax) are translated into complete C++17 programs. Each translation
goes through a deterministic finite automaton (lexer), a context-free grammar
(predictive recursive-descent parser that builds a derivation tree) and an
attributed semantic analysis, and then the C++ is generated. The compiler and the
native Win32 GUI are both written in C++17.

```
Project_Theory/
  src/core/      compiler core (no GUI code): Automaton, Lexer, Grammar, Parser,
                 Semantic, CodeGen, Compiler (pipeline facade)
  src/gui/       Win32 desktop window (main_gui.cpp) + manifest/resource
  src/cli/       minipyc command-line translator
  tests/         automated tests (test_main.cpp)
  examples/      demo and example programs; examples/errors/ has one per error kind
  docs/          DESIGN.md (grammar, automaton, attributes, chapter links)
                 REPORT_WORKSHEET.md (guide for writing the report)
  build.bat      one-step build with MinGW-w64 g++
  run_tests.bat  runs the tests and saves build\test_results.txt
  CMakeLists.txt alternative CMake build (+ CTest)
```

## Build and launch on Windows

Requirements: MinGW-w64 `g++` (C++17) and `windres` on `PATH`. The project was
built and tested with WinLibs GCC 16.2.0 (UCRT). Check that the tools are available:

```bash
g++ --version
```

Build. Open **Command Prompt** in the `Project_Theory` folder and run:

```bash
build.bat
```

This produces `build\minipy_gui.exe` (GUI), `build\minipyc.exe` (command line) and
`build\minipy_tests.exe`. The GUI and CLI are linked statically, so they also run
when double-clicked from Explorer.

Launch the GUI:

```bash
build\minipy_gui.exe
```

Run the automated tests (end-to-end tests compile and run the generated C++ with g++):

```bash
run_tests.bat
```

Optional CMake build (same targets, tests through CTest):

```bash
cmake -S . -B build-cmake -G "MinGW Makefiles"
```

```bash
cmake --build build-cmake
```

```bash
ctest --test-dir build-cmake --output-on-failure
```

Command-line translator examples:

```bash
build\minipyc.exe examples\demo.minipy -o demo.cpp
```

```bash
build\minipyc.exe examples\demo.minipy --tokens --tree --symbols
```

```bash
build\minipyc.exe --grammar --automaton
```

Then compile and run the generated program:

```bash
g++ -std=c++17 demo.cpp -o demo.exe && demo.exe
```

## The GUI

* **Left:** the source editor, preloaded with the demo program. The status line below it shows
  the caret's line and column and which automaton the lexer is using.
* **Top:** *Open...*, *Load demo*, *Translate (F5)*, *Run (F6)*, *Save C++... (Ctrl+S)*, plus a
  status message.
* **Tabs:**
  * **Generated C++**: output of the last successful translation. It is cleared when a
    translation fails, and *Save C++* is disabled then.
  * **Run output**: *Run (F6)* translates the program, compiles the generated C++ with g++
    (`g++ -std=c++17`, found on PATH), runs it and shows what it printed. The box at the top is
    the program's input: one value per line, read by `input()`. A program is stopped after 5
    seconds (e.g. `while True:`) or 1 MB of output. Run is not a compiler phase; it only shows
    that the generated C++ works. Files go to `%TEMP%\minipy_run`. Without g++, Run reports
    that and everything else still works.
  * **Tokens**: number, token type, lexeme, line, column.
  * **Derivation tree**: a **drawing** of the tree, with `Program` at the top and lines down
    to each child. Blue boxes are nonterminals labelled with the production used (e.g.
    `Sum` / `p49`), green boxes are tokens (e.g. `id` / `price`), and grey boxes are ε. Use
    the mouse wheel to scroll, with Shift held to scroll sideways.
    * *Compact* (on by default) hides ε, NEWLINE/INDENT/DEDENT and chains where a rule has a
      single child (Expr → … → Sum is drawn as Sum). Untick it to see the full derivation.
    * *Show as list* switches to an expandable list. There, each node shows its full
      production (`Sum [p49: Sum -> Term SumTail]`) and each token shows its line and column.
  * **Symbol table**: name, type, first assignment (line, col), C++ name, number of
    assignments, uses. Below it, the step-by-step attribute evaluation.
  * **Diagnostics**: phase, line, column, message. Double-click a row to jump to it in the editor.
  * **Automaton**: list of automata in the store (click one to use it for the lexer), plus an ID
    box, a template choice and the *Insert*, *Find* and *Delete* buttons. The formal
    5-tuple and transition table appear on the left, and the diagram is drawn on the right from
    the same transition data the lexer uses. The start state q0 is the tall blue bar on the
    left, and each arrow leaving it starts one lane. The lanes are grouped on coloured bands by
    kind of token (names, numbers, strings, operators, punctuation, spacing). Green with a
    double border = accepting state; an arc on top = self-loop; a dashed box = the same state
    drawn again, so a backward arrow (e.g. STR_ESC → STR_BODY) stays short and nothing crosses.
    Scroll with the mouse wheel (Shift = sideways).

## The MiniPy language

MiniPy is a subset of Python 3, translated **directly** into plain C++. The output uses C++
operators, `cout`, `cin` and `getline`, with no helper functions. For ints and strings the
C++ program prints what Python prints. The cases where C++ behaves differently are listed
under "Plain-C++ differences" below.

```python
name = input("Your name: ")
n = int(input("A whole number: "))
total = 0
for i in range(1, n + 1):
    if i % 3 == 0 or i % 5 == 0:
        continue
    total += i
print("Hello", name + "!", "total =", total, "average =", total / n)
```

| Feature | Rule |
|---|---|
| Layout | One statement per line, or several separated by `;` (`x = 1; y = 2`). Blocks are introduced by `:` and indented with spaces or tabs, exactly as in Python. Mixing tabs and spaces inconsistently is an error, as in Python. A simple statement may also follow the `:` on the same line (`if x: print(x)`). Blank and comment-only lines are ignored. Lines inside parentheses continue on the next line. |
| Statements | `x = e`, `x += e` (also `-=`, `*=`, `/=`, `//=`, `%=`), `print(a, b, ...)`, `if ...: / elif ...: / else:`, `while ...:`, `for x in range(stop)` / `range(start, stop)` / `range(start, stop, step)`, `pass`, `break`, `continue`. |
| Comments | `#` to end of line. A `#` inside a string literal is text, not a comment. |
| Identifiers | `[A-Za-z_][A-Za-z0-9_]*`. Reserved: `print if elif else while for in and or not True False pass break continue`. C++ keywords such as `class` are valid MiniPy names. |
| `int` | Decimal digits, no leading zeros (`0` is fine, `007` is a lexical error). Range -2 147 483 648 to 2 147 483 647 (32-bit C++ `int`). Overflow during arithmetic is **not** detected (Python integers never overflow). |
| `double`, `float` | `3.5`, `.5`, `1.5e3`, `2e-3` are **doubles**; add `f` for a **float** (`2.5f`, `1e3f`). `3.` is an error. `float(x)` returns a double, like Python's `float`. |
| `str` | Double- or single-quoted (`"hi"`, `'hi'`), on one line. Escapes: `\n`, `\t`, `\\`, `\"`, `\'`. Triple-quoted strings are not supported. |
| `bool` | `True`, `False` and every comparison. Stored in C++ as an `int` (0/1), printed as `True` / `False`. |
| Arithmetic | `+ - * / // %` and unary `-` / `+`, with Python's precedence. `/` always gives a double (`7 / 2` becomes `double(7) / 2` = 3.5), or a float if a float is involved. `//` becomes C++ `/` on ints and `floor(a / b)` on decimals; `%` becomes `%` on ints and `fmod` on decimals. Mixed numbers widen: bool < int < float < double. `str + str` joins. |
| Comparisons | `== != < > <= >=` on two numbers or two strings, including chains (`0 < x < 10`). Comparing a number with a str is an error. |
| Logic | `not x` works on any value (its Python truth value). `and` / `or` give a bool when both sides are bools. With other operands they may only be used as a condition, because Python would return one of the operands instead of a bool. |
| Conditions | `if` / `while` accept any type, using Python's truth value: 0, 0.0 and `""` are false. |
| Input | `x = input(prompt)` becomes `cout << prompt; getline(cin >> ws, x);`. `x = int(input(...))` and `x = float(input(...))` become `cin >> x;`. `input()` is only allowed in these three forms. |
| Typing | A variable keeps one kind of value: a number or a str. Numbers mix as in Python, and the variable gets the widest number type it is ever assigned. So `total = 0` followed by `total = total + 2.5` makes `total` a C++ `double`. A number and a str never mix (`x = 1` then `x = "one"` is an error). The right-hand side is checked **before** a new variable is introduced, so `x = x + 1` as a first statement is an error. A variable must have a value on every path that reaches its use: one assigned only inside an `if` without `else`, or only inside a loop that might not run, cannot be used after it (`if True:` always runs). Dividing by a literal `0` is an error. |
| Typing | A variable's first assignment fixes its type. Later assignments, including `+=` and the like, must keep the same type (`x = 1` then `x /= 2` is an error, since `/` gives a double). The right-hand side is checked **before** a new variable is introduced, so `x = x + 1` as a first statement is an error. A variable must have a value on every path that reaches its use: one assigned only inside an `if` without `else`, or only inside a loop that might not run, cannot be used after it. |
| Printing | `print(a, b)` becomes `cout << a << " " << b << '\n';` and `print()` prints an empty line. Values are printed by `cout`; a bool is printed as `True` / `False`. |
| Not supported | `def`/functions, lists, dicts, tuples, `**`, `str * int`, `else` on loops, `for` over anything but `range(...)`, f-strings, `print(..., end=...)`, imports, classes. These give a clear lexical, syntax or semantic error. |

**Plain-C++ differences.** These are places where the translated program prints something
different from Python, because the C++ is kept as a direct translation:

| Python | Python prints | C++ prints |
|---|---|---|
| `print(7.0 * 3)` | `21.0` | `21` (cout drops `.0`) |
| `print(0.1 + 0.2)` | `0.30000000000000004` | `0.3` (cout shows 6 significant digits) |
| `print(-7 // 2)`, `print(-7 % 2)` | `-4`, `1` | `-3`, `-1` (C++ rounds toward zero; same as Python for non-negative numbers) |
| `str(2.5)` | `2.5` | `2.500000` (`to_string`) |
| `x / n` with `n` equal to 0 at run time | `ZeroDivisionError` | `inf` (decimals) or a crash (ints). A literal `x / 0` is rejected by the translator. |
| `int("abc")` | `ValueError` | an exception from `stoi` |
| ints beyond 2 147 483 647 | exact big integers | overflow (32-bit `int`) |

C++ mapping: the generated program uses only the types **`int`, `double`, `float` and
`string`** for variables, and starts with `using namespace std;`. MiniPy `bool` is stored in an
`int`. The first assignment at the outermost level becomes a declaration (`int total = ...;`).
A variable first assigned inside a block is declared just before the outermost statement that
contains it, so it stays visible after the block (Python scoping). `print("total:", t)`
becomes `cout << "total: " << t << '\n';`. `if/elif/else`, `while` and `for` become
`if/else if/else`, `while` and `for`. `for i in range(1, 6)` becomes
`for (int i = 1; i < 6; i++)` when `i` is only used inside the loop. There are no helper
functions: the output is `#include` lines, `using namespace std;` and `main()`. For example,
the program above becomes:

```cpp
int main() {
    string name;
    cout << "Your name: ";
    getline(cin >> ws, name);
    int n;
    cout << "A whole number: ";
    cin >> n;
    int total = 0;
    for (int i = 1; i < n + 1; i++) {
        if (i % 3 == 0 || i % 5 == 0) {
            continue;
        }
        total += i;
    }
    cout << "Hello " << name + "!" << " total = " << total << " average = " << double(total) / n << '\n';
    return 0;
}
```

Names that are not safe in C++ are renamed, and the renaming is listed in a comment at the
top of the generated file. This covers:
- keywords
- names the generated code uses (`main`, `std`, `cout`, `cin`, `string`, `getline`, `stoi`, …)
- common macros (`NULL`, `EOF`, …)
- names starting with `_` or containing `__`

For example `class` becomes `class_`.

Error reports always name the **phase, line, column and reason**, e.g.
`Semantic error at line 4, column 17: variable 'quanity' is used before it is assigned (did you mean 'quantity'?)`.
Columns count characters from 1 (a tab counts as one column).

## Two-minute demo walkthrough

1. **(0:00) Launch** `build\minipy_gui.exe`. The demo program is already in the editor. Say
   what MiniPy is: a Python subset with `int`/`double`/`float`/`str`/`bool`, `if`/`while`/`for`,
   indented blocks and `print`/`input`.
2. **(0:15) Translate (F5).** The *Generated C++* tab shows the program: `using namespace std;`,
   `string item`, `int price/quantity/total`, a declaration for `total` on line 4 and a plain
   assignment `total = total - 5;` on line 7. Press *Run (F6)*: the *Run output* tab shows g++
   compiling it and the program printing `notebooks`, `23`, `18`.
3. **(0:40) Tokens tab.** Point at the token type, lexeme, line and column columns, e.g.
   `quantity` at line 4, column 17.
4. **(0:50) Automaton tab.** Show the start state q0 on the left, the accepting states
   (double border), and the chain INT → FRAC_DOT → DOUBLE → FLOAT. Also show the two-character
   operators: `<` then `=` gives LE. Say that the lexer walks these exact transitions, longest
   match first. Optional: with ID `2` and template *MiniPy without comments*, click *Insert*.
   Automaton #2 becomes the lexer's automaton. Add `# hi` to the source and translate: you get a
   lexical error at the `#`. Click `#1` in the list to switch back.
5. **(1:10) Derivation tree tab.** In the compact drawing, scroll to line 4. `Sum p49`
   splits into the `Term` holding `price * quantity` (`TermTail p54` with `*`) and the
   `SumTail p50` that adds `2`. So `*` is grouped below `+` (precedence). Untick *Compact*
   to show the full chain Expr → AndExpr → … → Sum and the `ε` leaves that end each tail.
6. **(1:25) Symbol table tab.** Four variables, their types and first-assignment locations.
   In the attribute evaluation, show `left.type = int, right.type = int => type of '*' node = int`.
7. **(1:40) Error demo.** On line 4, change `quantity` to `quanity` and press F5. The
   *Diagnostics* tab opens with **Semantic, line 4, column 17: variable 'quanity' is used before
   it is assigned (did you mean 'quantity'?)**. The *Generated C++* tab is now empty and *Save
   C++* is disabled. Double-click the row to jump to the typo. Fix it and translate again.
8. **(Optional, if time allows)** *Open...* `examples\control_flow.minipy` and translate. Show
   the `if`/`else if`/`else`, the `while` with `continue`, and `string grade = "";`, which is
   declared before the `if` because Python variables outlive their block.

## Tests
`run_tests.bat` runs 41 tests (233 checks). They cover:
`run_tests.bat` runs 39 tests (201 checks). They cover:
- **Automaton store:** insert, search and delete; duplicate, missing and invalid IDs; a
  non-deterministic automaton being rejected; a full store.
- **Lexer:** tokens and positions, `#` inside a string, reserved words, invalid characters,
  unterminated strings and bad escapes, leading zeros, oversized integers, double/float
  literals, INDENT/DEDENT tokens with blank lines and lines joined inside parentheses, and
  the selected automaton actually being used.
- **Parser:** a missing parenthesis, `=` used instead of `==`, `**`, indentation errors
  (unexpected indent, missing block, inconsistent dedent, `else` without `if`), the grammar
  table, and the tree's productions/ε leaves.
- **Semantics:** the `quanity` typo, `x = x + 1`, invalid arithmetic, incompatible
  reassignment, int/float/double widening, definitely-assigned variables through
  `if`/`while`/`for`, `break` outside a loop, `/=` widening an int to a double, unknown functions,
  comparing int with str, `or` used as a value, a zero range step, builtins, `input()` used
  outside an assignment, and `str * int`.
- **Robustness:** inputs a reviewer is likely to try. Accepted: empty programs, single quotes, `;`, `-2147483648`, CRLF line endings, C++ names like `main`/`cout`, and `if True:`. Rejected with a clear message: `1 / 0`, `"""docs"""`, mixed tabs/spaces, `def`, lists, `**`, non-ASCII names, and 250 nested parentheses. A fuzz run of 1500 random programs crashed the translator 0 times, and 150 random valid programs all compiled with `-Werror`.
- **Code generation:** safe names, and output limited to `int`/`double`/`float`/`string`
  with `using namespace std;` and no helper functions.

Twelve end-to-end tests translate a program, compile the generated C++ with g++
(`-Wall -Wextra -Werror`), run it and compare the real output with the expected lines:
- the demo (`notebooks/23/18`)
- `10 - 3 - 2` → `5`, `(2 + 3) * 4` → `20`, `print("#")` → `#`
- `class`/`int` as identifiers, string escapes, the 32-bit int range
- decimals printed by `cout` (`24.5`, `0.3`, `21`, `1e+16`, `3.5` for `7 / 2`)
- a control-flow program with `if`/`elif`/`else`, `while` with `continue`, negative `range`
  steps, `//` and `%`, chained comparisons and builtins
- a program that reads its input from stdin with `getline` and `cin >>`
- a write-only variable (`a += 3`, never read) and `total = 0` widened to a double

## Course references

Design decisions are tied to sections of Chapters 1–5 in [docs/DESIGN.md](docs/DESIGN.md).
hello