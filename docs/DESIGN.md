# MiniPy to C++: design notes

This document describes the automaton, the grammar, the parser, the attributes and the
code generator, and links each one to the course material. Page numbers are the
PDF page/slide numbers of the course files in `Downloads`. Each citation was checked
against the extracted text of that file:

* Ch.1 = `Chapter 1 (Introduction) (1).pdf`
* Ch.2 = `Chapter 2 (Lexical Analysis) (2).pdf`
* Ch.3 = `Chapter 3 (Algebraic grammar).pdf`
* Ch.4 = `Chapter 4 (Syntax Analysis).pdf`
* Ch.5 = `Chapter 5 Semantic Analysis.pdf`
* Brief = `Project theory of computation (2).pdf`

The source language (a Python subset), the C++ mapping and the GUI layout are project
design choices. The chapters supply the theory they are based on.

## 1. Pipeline

```
source text --[Lexer: DFA + indentation stack]--> tokens --[Parser: LL(1)]--> derivation tree
            --[Semantic: attribute evaluation + symbol table]--> typed AST
            --[CodeGen]--> C++17 program
```

The phases follow "Structure of a Compiler" (Ch.1 p.12–15): the analysis part (front end)
reports errors, and the symbol table is shared between phases. Each phase stops the
pipeline on error. If anything fails, `CompileResult::cpp` stays empty (`src/core/Compiler.cpp`).

## 2. Automaton and lexical analysis

**Theory.** The DFA 5-tuple (E, Σ, δ, e0, F), where each table entry is a single
state (Ch.2 p.69 "Deterministic Finite Automaton (DFA)"). Final states carry an action (the
token to return) (Ch.2 p.53 "NFA with Actions on Final States"). Identifier, digit and
fraction patterns: `id → letter (letter | digit)*`, `digits → digit+`, `fraction_opt → . digits`
(Ch.2 p.40, p.42). The longest match wins and keywords take precedence over identifiers
(Ch.2 p.123 "Ambiguous source rules"). The lexer uses a start pointer and a look-ahead
pointer (Ch.2 p.8 "Source reading"). Spaces and comments are eliminated (Ch.2 p.3 "Role of
a Lexical Analyzer"). Lexical error kinds include invalid character, end of file in a
string and errors in a numeric constant (Ch.2 p.14).

**Implementation** (`src/core/Automaton.*`, `src/core/Lexer.*`).

* `struct Automaton { id, name, states, transitions, start }`, where each `DfaState` has
  `accepting` and `token`, and each `DfaTransition` is `(from, to, set of bytes, label)`.
  `validate()` rejects any automaton where two transitions leave the same state on the same
  byte, so every stored automaton is deterministic.
* `AutomatonStore` holds a fixed **array of 16 `Automaton` structures** with
  `insert` (rejects IDs ≤ 0, duplicate IDs, a full array, and invalid/non-deterministic
  automata), `remove(id)` (shifts later entries left) and `find(id)`/`indexOf(id)`
  (linear search) (Brief §4.1).
* `tokenize(source, dfa)` uses **only** `dfa.next(state, byte)` to find tokens. From each
  position it follows transitions while they exist, remembers the last accepting state
  (longest match), and emits that state's token. An identifier that is a reserved word
  (`print if elif else while for in and or not True False pass break continue`) is
  reclassified by a reserved-word table. Integer literals are checked for leading zeros and
  the 32-bit `int` range. Double/float literals are checked for leading zeros and range.
  String escapes are decoded.
* If no prefix is accepted, the error message comes from the state where the automaton got
  stuck: no transition from START gives "invalid character", STR_BODY gives "unterminated
  string literal", STR_ESC gives "invalid escape sequence", and BANG gives "'!' must be
  followed by '='".

**Built-in automaton #1 "MiniPy standard"** (44 states). States q0–q17 keep the numbers
they had in the first version, and the operator states were added after them.

| From | Input (label) | To | Token of the target state |
|---|---|---|---|
| q0 START | `[A-Za-z_]` | q1 IDENT | IDENT (or a keyword, by table lookup) |
| q1 IDENT | `[A-Za-z0-9_]` | q1 IDENT | |
| q0 START | `[0-9]` | q2 INT | INT |
| q2 INT | `[0-9]` | q2 INT | |
| q2 INT | `.` | q15 FRAC_DOT | (non-accepting) |
| q15 FRAC_DOT | `[0-9]` | q16 DOUBLE | DOUBLE |
| q16 DOUBLE | `[0-9]` | q16 DOUBLE | |
| q16 DOUBLE | `f` | q17 FLOAT | FLOAT |
| q0 START | `"` | q3 STR_BODY | (non-accepting) |
| q3 STR_BODY | printable/tab/non-ASCII except `"` and `\` | q3 STR_BODY | |
| q3 STR_BODY | `\` | q4 STR_ESC | (non-accepting) |
| q4 STR_ESC | `n t \ "` | q3 STR_BODY | |
| q3 STR_BODY | `"` | q5 STR_END | STRING |
| q0 START | `=` `+` `-` `*` `/` `%` `<` `>` | q6 ASSIGN, q7 PLUS, q8 MINUS, q9 STAR, q18 SLASH, q20 PERCENT, q21 LT, q22 GT | same names |
| q18 SLASH | `/` | q19 DSLASH | DSLASH (`//`) |
| q0 START | `!` | q23 BANG | (non-accepting) |
| q6 ASSIGN, q23 BANG, q21 LT, q22 GT | `=` | q26 EQ, q27 NE, q28 LE, q29 GE | `==` `!=` `<=` `>=` |
| q7 PLUS, q8 MINUS, q9 STAR, q18 SLASH, q19 DSLASH, q20 PERCENT | `=` | q30 PLUS_EQ, q31 MINUS_EQ, q32 STAR_EQ, q33 SLASH_EQ, q34 DSLASH_EQ, q35 PERCENT_EQ | `+=` `-=` `*=` `/=` `//=` `%=` |
| q0 START | `(` `)` `:` `,` | q10 LPAREN, q11 RPAREN, q24 COLON, q25 COMMA | same names |
| q0 START | `\n` | q12 NEWLINE | NEWLINE |
| q0 START | space `\t` `\r` | q13 WS | WHITESPACE (skipped) |
| q13 WS | space `\t` `\r` | q13 WS | |
| q0 START | `#` | q14 COMMENT | COMMENT (skipped) |
| q14 COMMENT | any byte except `
` | q14 COMMENT | |
| q0 START | `;` | q36 SEMI | `;` (several statements on one line) |
| q0 START | `'` | q37 STR1_BODY → q38 STR1_ESC → q39 STR1_END | STRING (single-quoted; same structure as q3–q5) |
| q2 INT, q16 DOUBLE | `e E` | q40 EXP → (`+ -` → q41 EXP_SIGN) → `[0-9]` → q42 EXP_NUM | DOUBLE (`1e5`, `2.5e-3`); EXP_NUM `f` → FLOAT |
| q0 START | `.` | q43 LEAD_DOT → `[0-9]` → q16 DOUBLE | DOUBLE (`.5`) |

Two-character operators show the longest-match rule: after `<` the DFA is in the accepting
state LT, but if `=` follows it continues to LE, and the longer token wins. `3.5f` is one
FLOAT token. `3.` stops in the non-accepting FRAC_DOT, so the last accepting state (INT `3`)
is used and the `.` is then an invalid character. A `#` inside a string never reaches
COMMENT, because in STR_BODY it is just another body character. The templates *without
comments* and *without strings* remove those transitions. Selecting one in the GUI changes
which inputs are accepted, which shows that the lexer is driven by the selected automaton.

**Indentation step.** Python's blocks are defined by indentation. Matching nested indentation
levels needs unbounded memory, so it is not a regular language (compare Ch.2 p.77
"Non-Regular Languages", {0ⁿ1ⁿ}). It is therefore done after the DFA with a **stack of
indentation widths**, the way Python's own tokenizer works:
* At the first token of each line, the width of its leading whitespace is compared with the
  top of the stack (a tab advances to the next multiple of 8).
  * Wider: push the width and emit INDENT.
  * Narrower: pop, emitting DEDENT, until the widths match. If no level matches, report
    "unindent does not match any outer indentation level".
* Blank and comment-only lines produce no tokens.
* Newlines inside `( )` are ignored, which joins the lines into one.
* At the end of the input, a final NEWLINE is added if needed, plus one DEDENT per open
  level, then EOF.

## 3. Grammar

**Theory.** A grammar is G = (VT, VN, P, S) (Ch.3 p.4). MiniPy's grammar is Type 2 /
context-free (Ch.3 p.12). The unambiguous expression grammar uses one nonterminal per
precedence level, `E → E + T | T`, `T → T * F | F`, `F → (E) | number` (Ch.4 p.19
"Arithmetic Expressions: Equivalent Unambiguous Grammar"). Left recursion is then
eliminated into `E → T E'`, `E' → + T E' | ε`, … (Ch.4 p.24 "Elimination of direct left
recursion", Ch.4 p.29 "Left recursion elimination: Example"). Ch.4 p.17 notes that
subtraction is not associative, which is why grouping matters. `if … else` is left-factored
(Ch.4 p.32–33, the example `S → if E then S S'`, `S' → else S | ε`). MiniPy's `ElsePart`
nonterminal is the same idea.

```
VT = { id, int, double, float, string, print, if, elif, else, while, for, in, and, or, not,
       True, False, pass, break, continue, = += -= *= /= //= %=, + - * / // %,
       == != < > <= >=, ( ) : , ;, NEWLINE, INDENT, DEDENT }   ($ = end of input)
VN = { Program, StmtList, Stmt, SimpleStmt, AssignOp, Block, IfStmt, ElsePart, WhileStmt,
       ForStmt, ArgList, ArgTail, Expr, OrTail, AndExpr, AndTail, NotExpr, Comparison,
       CompTail, CompOp, Sum, SumTail, Term, TermTail, MulOp, Unary, Primary, CallOpt,
       SimpleTail, SemiRest }
S  = Program
P:
  p1:  Program    -> StmtList
  p2:  StmtList   -> Stmt StmtList                p3:  StmtList -> ε
  p4:  Stmt       -> SimpleStmt SimpleTail NEWLINE   p5:  Stmt -> IfStmt
  p6:  Stmt       -> WhileStmt                    p7:  Stmt -> ForStmt
  p8:  SimpleStmt -> id AssignOp Expr             p9:  SimpleStmt -> print ( ArgList )
  p10: SimpleStmt -> pass   p11: SimpleStmt -> break   p12: SimpleStmt -> continue
  p13-p19: AssignOp -> = | += | -= | *= | /= | //= | %=
  p20: Block      -> NEWLINE INDENT Stmt StmtList DEDENT
  p21: Block      -> SimpleStmt SimpleTail NEWLINE
  p22: IfStmt     -> if Expr : Block ElsePart
  p23: ElsePart   -> elif Expr : Block ElsePart   p24: ElsePart -> else : Block
  p25: ElsePart   -> ε
  p26: WhileStmt  -> while Expr : Block
  p27: ForStmt    -> for id in id ( ArgList ) : Block
  p28: ArgList    -> Expr ArgTail                 p29: ArgList -> ε
  p30: ArgTail    -> , Expr ArgTail               p31: ArgTail -> ε
  p32: Expr       -> AndExpr OrTail
  p33: OrTail     -> or AndExpr OrTail            p34: OrTail -> ε
  p35: AndExpr    -> NotExpr AndTail
  p36: AndTail    -> and NotExpr AndTail          p37: AndTail -> ε
  p38: NotExpr    -> not NotExpr                  p39: NotExpr -> Comparison
  p40: Comparison -> Sum CompTail
  p41: CompTail   -> CompOp Sum CompTail          p42: CompTail -> ε
  p43-p48: CompOp -> == | != | < | > | <= | >=
  p49: Sum        -> Term SumTail
  p50: SumTail    -> + Term SumTail   p51: SumTail -> - Term SumTail   p52: SumTail -> ε
  p53: Term       -> Unary TermTail
  p54: TermTail   -> MulOp Unary TermTail         p55: TermTail -> ε
  p56-p59: MulOp  -> * | / | // | %
  p60: Unary      -> - Unary   p61: Unary -> + Unary   p62: Unary -> Primary
  p63: Primary    -> ( Expr )                     p64: Primary -> id CallOpt
  p65-p70: Primary -> int | double | float | string | True | False
  p71: CallOpt    -> ( ArgList )                  p72: CallOpt -> ε
  p73: SimpleTail -> ; SemiRest                   p74: SimpleTail -> ε
  p75: SemiRest   -> SimpleStmt SimpleTail        p76: SemiRest -> ε
```

(`grammarText()` in `src/core/Grammar.cpp` produces the same list, one production per line.)

* **Precedence** (lowest to highest): `or`, `and`, `not`, comparisons, `+ -`, `* / // %`,
  unary `- +`, primary. Each level is one nonterminal, as in Ch.4 p.19, so a higher level is
  always grouped first.
* **No left recursion:** every recursive production starts with a terminal (`+`, `or`,
  `not`, `-`, …) or with a different nonterminal.
* **LL(1):** alternatives of the same nonterminal start with different tokens, so one token
  of look-ahead picks the production:

| Nonterminal | Look-ahead → production |
|---|---|
| StmtList | `$` or DEDENT → p3, anything else → p2 |
| Stmt | `if` → p5, `while` → p6, `for` → p7, anything else → p4 |
| SimpleStmt | id → p8, `print` → p9, `pass` → p10, `break` → p11, `continue` → p12 |
| AssignOp | the operator token itself → p13–p19 |
| Block | NEWLINE → p20, otherwise p21 |
| SimpleTail / SemiRest | `;` → p73, otherwise ε (p74) / a simple statement → p75, otherwise ε (p76, a trailing `;`) |
| ElsePart | `elif` → p23, `else` → p24, anything else → p25 |
| ArgList / ArgTail | `)` → ε (p29), otherwise p28 / `,` → p30, otherwise ε (p31) |
| OrTail / AndTail | `or` → p33 / `and` → p36, otherwise ε |
| NotExpr | `not` → p38, otherwise p39 |
| CompTail | a comparison operator → p41, otherwise ε |
| SumTail | `+` → p50, `-` → p51, otherwise ε |
| TermTail | `* / // %` → p54; ε (p55) only before a token that can follow an expression (`+ - == != < > <= >= and or ) : ,` NEWLINE); anything else is a syntax error |
| Unary | `-` → p60, `+` → p61, otherwise p62 |
| Primary | `(` → p63, id → p64, int → p65, double → p66, float → p67, string → p68, `True` → p69, `False` → p70 |
| CallOpt | `(` → p71, otherwise ε |

(The ε choices use the tokens that can follow the nonterminal. Compare the FOLLOW
definition, Ch.4 p.84.)

## 4. Parser and derivation tree

**Theory.** LL parsing builds a leftmost derivation top-down (Ch.4 p.6). A predictive
parser needs no backtracking when the grammar is unambiguous, not left-recursive and
left-factored (Ch.4 p.11, p.35–36). Each nonterminal becomes one procedure, and a terminal
on an arc is checked by `accept` (Ch.4 p.46, p.48, p.51–56). Building the tree: each
procedure stores its production in the current node and creates one child per right-hand-side
symbol, with an empty-label child for ε (Ch.4 p.59–70, node structure p.61). A word is in
L(G) iff it has a syntax tree whose leaves spell it (Ch.3 p.38).

**Implementation** (`src/core/Parser.cpp`, `src/core/Grammar.*`). `ParseNode { label,
production, terminal, epsilon, token, children }`. The production numbers are named
constants (`P_Sum`, `P_If`, …) shared by the parser and the semantic analyzer. There is one
procedure per nonterminal. The right-recursive lists (StmtList, ElsePart, the `*Tail`
nonterminals) are written as loops that build exactly the same nested nodes, which avoids
deep C++ recursion on long input. The first syntax error stops the parser (as in Ch.4 p.48)
with a message naming what was expected. Examples:
* "expected an indented block after 'if' on line 2"
* "'(' was never closed", reported at the `(` itself, because the newline inside the
  parentheses was joined
* "use '==' to compare values"
* "'**' powers are not supported"

Nesting of parentheses, `not` and unary operators is limited to 200 levels.

## 5. Semantic analysis (attributed grammar)

**Theory.** Synthesized attributes are computed from the children of the left-hand side
(Ch.5 p.7–8). The evaluator `eval(n)` switches on the rule applied at node n and visits the
children (Ch.5 p.11–12). Inherited attributes flow top-down and left to right (Ch.5 p.17,
p.22–24). The left-right evaluator `LReval` computes a child's inherited attributes, visits
it, and then computes the node's synthesized attributes (Ch.5 p.36–38). The worked example
threads the inherited set of declared identifiers `d'` through `Statements` and reports
"used and not declared" identifiers (Ch.5 p.25–35, rule p4 on p.34). Ch.1 p.27 and p.43
describe type checking.

**Attributes used** (`src/core/Semantic.cpp`, same switch-on-production structure):

| Attribute | Kind | On | Meaning |
|---|---|---|---|
| `type` | synthesized | every expression nonterminal | `bool`, `int`, `float`, `double`, `str` or `<error>` |
| `left` | inherited | OrTail, AndTail, CompTail, SumTail, TermTail | the expression built so far (left operand) |
| symbol table | threaded left to right | statements | each variable's type, first-assignment location, C++ name |
| `assigned` | inherited/synthesized through statements, merged at joins | statements, blocks | the variables that **definitely** have a value here |

**Type rules** (bool < int < float < double; "num" = any of these):

```
num + - * num      -> the wider type (bool counts as int)
num / num          -> double, or float if a float is involved and no double
num // % num       -> int for int/bool operands, otherwise the wider type
str + str -> str   (str * int is rejected: C++ has no such operator)
- num, + num       -> num (bool becomes int)
a <,>,==,... b     -> bool, if both are num or both are str
not x              -> bool, x of any type (its Python truth value)
a and/or b         -> bool if both are bool; otherwise usable only as a condition
anything else      -> <error>, reported once, e.g. "cannot compare int with str"
```

**Concrete rule: an expression's type is computed from its children.**

```
p54 TermTail -> MulOp Unary TermTail1
      TermTail1.left = Binary(op, TermTail.left, Unary)        (inherited)
      Binary.type    = type rule(op, TermTail.left.type, Unary.type)
p64 Primary -> id CallOpt(ε)
      Primary.type = table(id).type
      error "used before it is assigned" if id is not in the table
      error "might not have a value here" if id is not in `assigned`
p8  SimpleStmt -> id AssignOp Expr
      evaluate Expr FIRST with the current attributes, then
      '='   : if id not in the table : add (id, Expr.type, line, col)   (declaration)
              else if both are numbers: the variable gets the wider type (a second
                                        pass declares it with that type: x = 0 ... x = x + 0.5)
              else if types differ   : error "incompatible reassignment"
      'op=' : id must be assigned already; a wider number result widens the variable
      assigned := assigned ∪ {id}
p22-p25 if/elif/else : assigned after = ∩ of what each branch assigns ("if True:" runs its branch)
                       (a missing else counts as a branch that assigns nothing)
p26 while            : assigned after = assigned before (the body may not run);
                       for 'while True', the intersection of the states at each 'break'
p27 for x in range() : x is an int; same as while, but a range with literal bounds that is
                       not empty (range(3)) always runs, so x is assigned afterwards
```

`break` and `continue` outside a loop are errors. Code after them in the same block is
unreachable, which counts as "everything assigned" when branches are merged. `input()` is
translated to a C++ read statement, so it is accepted only as `x = input(...)`,
`x = int(input(...))` or `x = float(input(...))`.

For `total = price * quantity + 2` the Symbol-table tab shows the evaluation:

```
line 4: p64 Primary -> id: Primary.type = type of 'price' in the symbol table = int
line 4: p64 Primary -> id: Primary.type = type of 'quantity' in the symbol table = int
line 4: p54: left.type = int, right.type = int => type of '*' node = int
line 4: p50: left.type = int, right.type = int => type of '+' node = int
line 4: p8 SimpleStmt -> id AssignOp Expr: Expr.type = int, so 'total' enters the symbol table as int (declaration)
```

**Why `left` is inherited.** The grammar is right-recursive (`SumTail → - Term SumTail`),
but `10 - 3 - 2` must mean `(10 - 3) - 2`. Passing the expression built so far down as the
inherited `left` attribute, then combining it with each new `Term` before recursing, builds
the left-associative tree `Binary(-, Binary(-, 10, 3), 2)`.

Every semantic error is collected (not only the first) and they are sorted by position.
The analysis output is a typed AST plus the symbol table (`CheckedProgram`). It is the only
input to code generation.

## 6. Code generation

Ch.1 p.13: "The synthesis part constructs the desired target program from the intermediate
representation and the information in the symbol table." `generateCpp` walks the typed AST:

* **Types:** the output uses only the C++ types `int`, `double`, `float` and `string` for
  variables, and starts with `using namespace std;`. MiniPy `bool` is stored in an `int`
  (0/1, with a `// bool` comment on its declaration).
* **Declarations:** a first assignment at the outermost level becomes `T name = e;`.
  Variables first assigned inside a block are declared (with 0 / 0.0 / 0.0f / "") just before
  the outermost statement that contains them, because Python variables remain visible after
  their block and C++ block scope would hide them. `[[maybe_unused]]` is added to variables
  that are never read, so the C++ compiles cleanly with `-Wall -Wextra -Werror`.
* **Control flow:** `if/elif/else` becomes `if/else if/else`, and `while` stays `while`.
  `for x in range(a, b)` becomes `for (int x = a; x < b; x++)` (or `x > b; x -= 3` for a
  negative step). This form is used when it behaves exactly like Python:
  * `x` is used only inside its loop(s) and assigned nowhere else
  * the step is a literal
  * the body cannot change the end value (C++ re-evaluates it each time; Python computes it
    once)

  Otherwise a separate counter is used,
  `for (int x_it = a, x_end = b; x_it < x_end; x_it++) { x = x_it; ... }`, so the end value
  is computed once and `x` keeps its last value after the loop. If the step is not a literal,
  its sign is tested at run time.
* **Expressions:** C++ precedence decides where parentheses are needed. Source parentheses
  are kept. A chained comparison `a < b < c` becomes `(a < b) && (b < c)`. Truth values of
  strings use `!s.empty()`.
* **print:** literal text and the separating spaces are merged into one C++ string:
  `print("total:", t)` becomes `cout << "total: " << t << '\n';`.
* **A direct translation, no helper functions.** Each construct maps to plain C++:

  | MiniPy | C++ |
  |---|---|
  | `a / b` (both int) | `double(a) / b` (Python's `/` always gives a decimal) |
  | `a / b` (a decimal involved) | `a / b` |
  | `a // b`, `a % b` (ints) | `a / b`, `a % b` |
  | `a // b`, `a % b` (decimals) | `floor(a / b)`, `fmod(a, b)` |
  | `int(s)`, `float(s)`, `str(x)` | `stoi(s)`, `stod(s)`, `to_string(x)` |
  | `x = input("p")` | `cout << "p"; getline(cin >> ws, x);` |
  | `x = int(input("p"))` | `cout << "p"; cin >> x;` |
  | `print(x)` | `cout << x << '\n';` (a bool as `True`/`False`) |

  Where C++ behaves differently from Python, the C++ behaviour is kept, and README lists
  these cases. Examples: `-7 // 2` is `-3`, `21.0` prints as `21`, and dividing by zero is
  not caught. Casts are written as `double(x)` / `int(x)`.
* **Strings:** decoded values are re-escaped (`\n \t \\ \"`). Non-ASCII bytes are emitted as
  octal escapes. Where a string literal needs to be a C++ `string` (`"a" + "b"`, `len("x")`),
  it is wrapped in `string(...)`.
* **Safe names:** `safeCppName` keeps a name unless it is one of these:
  * a C++ keyword or alternative token
  * a name the generated code uses (`main`, `std`, `cout`, `cin`, `string`, `getline`, `stoi`, …)
  * a common macro (`NULL`, `EOF`, `INT_MAX`, …)
  * a name that starts with `_` or contains `__`

  Renamed names get a trailing `_`, or a numeric suffix if that is taken. The mapping is
  listed in a comment at the top of the generated file.

## 7. GUI

Native Win32 (`src/gui/main_gui.cpp`), which only calls `compileMiniPy()` and displays
`CompileResult`. The automaton diagram is laid out from the automaton's own data:
* Column k holds the states whose shortest path from the start state reads k characters
  (breadth-first depth).
* The start state is on the left, and states are drawn as boxes "q<id> NAME".
* Accepting states have a double border.
* Self-loops sit on top of their state.
* Two-way edge pairs (STR_BODY ↔ STR_ESC) are curved.
* Each column is as wide as its widest box, and the layout is scaled to the panel.

Hidden test helper: `minipy_gui.exe --capture <folder>` saves a PNG of each tab (used during
development to check the layout).
