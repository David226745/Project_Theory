// Semantic.cpp - left-to-right attribute evaluator over the derivation tree.
//
// Attribute equations (in the style of Chapter 5, p.14 and p.31-35). Production
// numbers refer to Grammar.cpp / docs/DESIGN.md.
//
//   p8  SimpleStmt -> id AssignOp Expr
//         evaluate Expr FIRST with the current attributes (so "x = x + 1" fails
//         when x is new), then:
//         AssignOp '=' : if id not in the table : add (id, Expr.type, line, col)
//                        else if types differ   : error "incompatible reassignment"
//         AssignOp '+=' etc.: id must already be assigned and type(id op Expr) = type(id)
//         assigned' := assigned U {id}
//   p22-p25 if/elif/else : assigned after = intersection of every branch's result
//   p26 while            : assigned after = assigned before (the body may not run),
//                          or the states at 'break' for 'while True'
//   p27 for              : the loop variable is an int; same rule as while
//   p32-p62 expressions  : the inherited attribute `left` carries the expression built
//                          so far into each *Tail; `type` is synthesized:
//
//   Type rules (bool < int < float < double; "num" = any of these):
//     num + - * num       -> the wider type (bool counts as int)
//     num / num           -> double, or float if a float is involved and no double
//     num // % num        -> int for int/bool operands, otherwise the wider type
//     str + str -> str
//     - num, + num        -> num (bool becomes int)
//     a < b, a == b ...   -> bool; operands both num or both str
//     not x               -> bool (x of any type: its truth value is used)
//     a and b, a or b     -> bool if both are bool; with other operands the result
//                            may only be used as a condition (Python would return
//                            one of the operands, not a bool)
//     anything else       -> <error>, reported once
#include "Semantic.h"

#include <algorithm>
#include <map>
#include <set>

namespace minipy {

const char* typeName(Type t) {
    switch (t) {
        case Type::Bool: return "bool";
        case Type::Int: return "int";
        case Type::Float: return "float";
        case Type::Double: return "double";
        case Type::Str: return "str";
        case Type::Error: return "<error>";
    }
    return "?";
}

bool isNumeric(Type t) {
    return t == Type::Bool || t == Type::Int || t == Type::Float || t == Type::Double;
}

bool isBuiltinFunction(const std::string& n) {
    static const std::set<std::string> builtins = {"input", "int", "float", "str",
                                                   "abs",   "len", "min",   "max"};
    return builtins.count(n) > 0;
}

Symbol* SymbolTable::find(const std::string& name) {
    for (Symbol& s : entries)
        if (s.name == name) return &s;
    return nullptr;
}

const Symbol* SymbolTable::find(const std::string& name) const {
    for (const Symbol& s : entries)
        if (s.name == name) return &s;
    return nullptr;
}

// ------------------------------------------------------------ safe C++ names

bool isCppReservedWord(const std::string& n) {
    static const std::set<std::string> reserved = {
        // C++ keywords (C++20 list, which includes all C++17 keywords)
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break",
        "case", "catch", "char", "char8_t", "char16_t", "char32_t", "class", "compl", "concept",
        "const", "consteval", "constexpr", "constinit", "const_cast", "continue", "co_await",
        "co_return", "co_yield", "decltype", "default", "delete", "do", "double",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "float", "for",
        "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new",
        "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private",
        "protected", "public", "register", "reinterpret_cast", "requires", "return", "short",
        "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "switch",
        "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid",
        "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t",
        "while", "xor", "xor_eq",
        // identifiers with special meaning in some contexts
        "final", "override", "import", "module",
        // std names the generated program uses (visible through "using namespace std;")
        "main", "std", "cout", "cin", "cerr", "string", "getline", "to_string", "abs", "min",
        "max", "stoi", "stod", "floor", "fmod", "ws",
        // object-like macros that <iostream>/<string> may pull in
        "NULL", "EOF", "WEOF", "errno", "stdin", "stdout", "stderr", "BUFSIZ", "FILENAME_MAX",
        "FOPEN_MAX", "TMP_MAX", "L_tmpnam", "SEEK_SET", "SEEK_CUR", "SEEK_END", "EXIT_SUCCESS",
        "EXIT_FAILURE", "RAND_MAX", "MB_CUR_MAX", "MB_LEN_MAX", "CHAR_BIT", "CHAR_MIN",
        "CHAR_MAX", "SCHAR_MIN", "SCHAR_MAX", "UCHAR_MAX", "SHRT_MIN", "SHRT_MAX", "USHRT_MAX",
        "INT_MIN", "INT_MAX", "UINT_MAX", "LONG_MIN", "LONG_MAX", "ULONG_MAX", "LLONG_MIN",
        "LLONG_MAX", "ULLONG_MAX", "WCHAR_MIN", "WCHAR_MAX", "CLOCKS_PER_SEC", "EDOM", "ERANGE",
        "EILSEQ", "HUGE_VAL", "INFINITY", "NAN"};
    return reserved.count(n) > 0;
}

namespace {

// Names beginning with '_' or containing "__" are reserved for the C++
// implementation, so they are renamed too.
bool needsRename(const std::string& n) {
    return isCppReservedWord(n) || n.empty() || n[0] == '_' || n.find("__") != std::string::npos;
}

std::string collapseUnderscores(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '_' && !out.empty() && out.back() == '_') continue;
        out += c;
    }
    return out;
}

std::string withArticle(Type t) { return std::string(t == Type::Int ? "an " : "a ") + typeName(t); }

int editDistance(const std::string& a, const std::string& b) {
    std::vector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = static_cast<int>(j);
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = static_cast<int>(i);
        for (size_t j = 1; j <= b.size(); ++j) {
            const int sub = prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, sub});
        }
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

// Wider of two numeric types; bool behaves as int in arithmetic.
Type widen(Type a, Type b) {
    Type w = std::max(a, b);
    return w == Type::Bool ? Type::Int : w;
}

}  // namespace

std::string safeCppName(const std::string& name, const std::vector<std::string>& takenNames) {
    if (!needsRename(name)) return name;
    std::string base = (!name.empty() && name[0] == '_') ? "v" + name : name;
    base = collapseUnderscores(base);
    if (isCppReservedWord(base)) base += "_";  // class -> class_
    auto taken = [&](const std::string& c) {
        return isCppReservedWord(c) ||
               std::find(takenNames.begin(), takenNames.end(), c) != takenNames.end();
    };
    if (!taken(base)) return base;
    for (int k = 2;; ++k) {
        std::string cand = base + (base.back() == '_' ? "" : "_") + std::to_string(k);
        if (!taken(cand)) return cand;
    }
}

// ------------------------------------------------------------ evaluator

namespace {

// The "definitely assigned" attribute: which variables certainly have a value at
// this point. `unreachable` marks code after break/continue (it joins as "all").
struct Flow {
    std::set<std::string> assigned;
    bool unreachable = false;
};

Flow meet(const Flow& a, const Flow& b) {
    if (a.unreachable) return b;
    if (b.unreachable) return a;
    Flow r;
    std::set_intersection(a.assigned.begin(), a.assigned.end(), b.assigned.begin(),
                          b.assigned.end(), std::inserter(r.assigned, r.assigned.begin()));
    return r;
}

using ExprPtr = std::unique_ptr<Expr>;

class Evaluator {
public:
    SemanticResult run(const ParseNode& root) {
        // p1: Program -> StmtList
        result_.program.statements = stmtList(root.child(0));
        for (const Expr* call : inputCalls_) {  // e.g. input() in the last if/while condition
            error(call->line, call->column,
                  "input() can only be used as 'x = input(...)', 'x = int(input(...))' or "
                  "'x = float(input(...))'");
        }
        assignCppNames();
        std::stable_sort(result_.errors.begin(), result_.errors.end(),
                         [](const Diagnostic& a, const Diagnostic& b) {
                             return a.line != b.line ? a.line < b.line : a.column < b.column;
                         });
        result_.ok = result_.errors.empty();
        return std::move(result_);
    }

    explicit Evaluator(std::map<std::string, Type> forced) : forced_(std::move(forced)) {}

    // Variables that must be declared with a wider numeric type than their first
    // assignment (found during run(); analyze() then runs again with them).
    const std::map<std::string, Type>& widened() const { return widened_; }

private:
    SemanticResult result_;
    Flow cur_;                              // inherited/synthesized "assigned" attribute
    std::vector<std::vector<Flow>> breaks_; // states at 'break', one list per open loop
    std::vector<const Expr*> inputCalls_;   // input() calls not yet matched to an assignment
    std::map<std::string, Type> forced_;    // declared types decided by an earlier pass
    std::map<std::string, Type> widened_;   // wider types needed (for the next pass)
    bool minusContext_ = false;             // the next int literal is preceded by '-'

    Type declaredType(const std::string& name, Type firstValue) const {
        auto it = forced_.find(name);
        return (it != forced_.end() && isNumeric(firstValue)) ? it->second : firstValue;
    }

    void needWider(const Token& id, Type t) {
        Type& w = widened_[id.lexeme];
        w = isNumeric(w) && w != Type::Bool ? widen(w, t) : t;
        trace(id.line, "'" + id.lexeme + "' is assigned " + withArticle(t) +
                           " value here, so it is declared as " + typeName(t));
    }

    SymbolTable& table() { return result_.program.symbols; }

    void error(int line, int col, const std::string& msg) {
        result_.errors.push_back(Diagnostic{Phase::Semantic, line, col, msg});
    }
    void trace(int line, const std::string& msg) {
        result_.attributeTrace.push_back("line " + std::to_string(line) + ": " + msg);
    }
    static std::string p(int production) { return "p" + std::to_string(production); }

    // -------------------------------------------------------------- statements

    // p2/p3: walk the StmtList chain left to right.
    std::vector<Stmt> stmtList(const ParseNode& first) {
        std::vector<Stmt> out;
        const ParseNode* list = &first;
        while (list->production == P_StmtList_More) {
            stmt(list->child(0), out);
            list = &list->child(1);
        }
        return out;
    }

    void stmt(const ParseNode& nd, std::vector<Stmt>& out) {
        switch (nd.production) {
            case P_Stmt_If: out.push_back(ifStmt(nd.child(0))); break;
            case P_Stmt_While: out.push_back(whileStmt(nd.child(0))); break;
            case P_Stmt_For: out.push_back(forStmt(nd.child(0))); break;
            default: simpleStatements(nd.child(0), nd.child(1), out);  // P_Stmt_Simple
        }
    }

    // SimpleStmt SimpleTail: one or more simple statements separated by ';' (p73-p76).
    void simpleStatements(const ParseNode& first, const ParseNode& tailNode, std::vector<Stmt>& out) {
        out.push_back(simpleStmt(first));
        const ParseNode* tail = &tailNode;
        while (tail->production == P_SimpleTail_Semi) {
            const ParseNode& rest = tail->child(1);
            if (rest.production != P_SemiRest_Stmt) break;
            out.push_back(simpleStmt(rest.child(0)));
            tail = &rest.child(1);
        }
    }

    // p20: Block -> NEWLINE INDENT Stmt StmtList DEDENT | p21: Block -> SimpleStmt SimpleTail NEWLINE
    std::vector<Stmt> block(const ParseNode& nd) {
        std::vector<Stmt> out;
        if (nd.production == P_Block_Indented) {
            stmt(nd.child(2), out);
            for (Stmt& s : stmtList(nd.child(3))) out.push_back(std::move(s));
        } else {
            simpleStatements(nd.child(0), nd.child(1), out);
        }
        return out;
    }

    Stmt simpleStmt(const ParseNode& nd) {
        Stmt s;
        const Token& first = nd.child(0).token;
        s.line = first.line;
        s.column = first.column;
        switch (nd.production) {
            case P_Simple_Assign: assign(nd, s); break;
            case P_Simple_Print: {
                s.kind = Stmt::Kind::Print;
                s.args = args(nd.child(2));
                for (const ExprPtr& a : s.args) requireValue(*a);
                std::string types;
                for (const ExprPtr& a : s.args) types += (types.empty() ? "" : ", ") + std::string(typeName(a->type));
                trace(first.line, p(P_Simple_Print) + " print: argument types (" + types + ")");
                break;
            }
            case P_Simple_Pass: s.kind = Stmt::Kind::Pass; break;
            case P_Simple_Break:
            case P_Simple_Continue: {
                const bool isBreak = nd.production == P_Simple_Break;
                s.kind = isBreak ? Stmt::Kind::Break : Stmt::Kind::Continue;
                if (breaks_.empty()) {
                    error(first.line, first.column,
                          "'" + first.lexeme + "' can only be used inside a while or for loop");
                } else {
                    if (isBreak) breaks_.back().push_back(cur_);
                    cur_.unreachable = true;  // the rest of this block never runs
                }
                break;
            }
        }
        // input() becomes a C++ read statement (getline / cin >>), so it may only be
        // the whole value of an assignment: x = input(...), x = int(input(...)) or
        // x = float(input(...)).
        if (s.kind == Stmt::Kind::Assign && s.op == "=" && s.value) {
            const Expr* v = s.value.get();
            if (v->kind == Expr::Kind::Call && (v->name == "int" || v->name == "float") &&
                v->operands.size() == 1)
                v = v->operands[0].get();
            if (v->kind == Expr::Kind::Call && v->name == "input")
                inputCalls_.erase(std::remove(inputCalls_.begin(), inputCalls_.end(), v),
                                  inputCalls_.end());
        }
        for (const Expr* call : inputCalls_) {
            error(call->line, call->column,
                  "input() can only be used as 'x = input(...)', 'x = int(input(...))' or "
                  "'x = float(input(...))'");
        }
        inputCalls_.clear();
        return s;
    }

    void assign(const ParseNode& nd, Stmt& s) {
        const Token& id = nd.child(0).token;
        const ParseNode& opNode = nd.child(1);
        s.kind = Stmt::Kind::Assign;
        s.name = id.lexeme;
        s.op = opNode.child(0).token.lexeme;
        // Right-hand side first: a new variable is NOT yet in the table.
        s.value = expr(nd.child(2));
        requireValue(*s.value);
        Type rhs = s.value->type;
        Symbol* sym = table().find(id.lexeme);

        if (s.op != "=") {
            // x op= e  is  x = x op e : x must already have a value.
            if (!useVariable(id, sym)) return;
            const std::string binOp = s.op.substr(0, s.op.size() - 1);
            const Type result = binaryType(binOp, sym->type, rhs, id, /*report=*/true);
            sym->assignments++;
            if ((binOp == "/" || binOp == "//" || binOp == "%") && isZeroLiteral(*s.value)) {
                error(s.value->line, s.value->column,
                      "division by zero (Python raises ZeroDivisionError here)");
            }
            if (result != Type::Error && result != sym->type && isNumeric(result) &&
                isNumeric(sym->type)) {
                needWider(id, result);  // e.g. total = 0 ... total /= 2 makes total a double
            } else if (result != Type::Error && result != sym->type) {
                error(id.line, id.column,
                      "'" + id.lexeme + " " + s.op + " ...' would make '" + id.lexeme + "' " +
                          withArticle(result) + ", but it was first assigned " +
                          withArticle(sym->type) + " value at line " + std::to_string(sym->line));
            } else if (result != Type::Error) {
                trace(id.line, p(P_Simple_Assign) + " '" + id.lexeme + " " + s.op + "': " +
                                   typeName(sym->type) + " " + binOp + " " + typeName(rhs) +
                                   " => " + typeName(result) + " (type unchanged)");
            }
            cur_.assigned.insert(id.lexeme);
            return;
        }

        if (!sym) {
            if (isBuiltinFunction(id.lexeme)) {
                trace(id.line, "note: '" + id.lexeme + "' is now a variable, so " + id.lexeme +
                                   "(...) can no longer be called");
            }
            Symbol ns;
            ns.name = id.lexeme;
            ns.type = declaredType(id.lexeme, rhs);
            ns.line = id.line;
            ns.column = id.column;
            ns.assignments = 1;
            table().entries.push_back(ns);
            s.declares = true;
            trace(id.line, p(P_Simple_Assign) + " SimpleStmt -> id AssignOp Expr: Expr.type = " +
                               typeName(rhs) + ", so '" + id.lexeme +
                               "' enters the symbol table as " + typeName(ns.type) +
                               (ns.type != rhs ? " (it is assigned a wider number later)" : "") +
                               " (declaration)");
        } else {
            sym->assignments++;
            if (rhs != Type::Error && sym->type != Type::Error && rhs != sym->type &&
                isNumeric(rhs) && isNumeric(sym->type)) {
                // Numbers mix freely, as in Python: the variable gets the widest type
                // it is ever assigned (x = 0 ... x = x + 0.5 makes x a double).
                if (widen(sym->type, rhs) != sym->type) needWider(id, widen(sym->type, rhs));
                else trace(id.line, p(P_Simple_Assign) + " '" + id.lexeme + "' : " +
                                        typeName(sym->type) + " is assigned " + typeName(rhs) +
                                        " (converted)");
            } else if (rhs != Type::Error && sym->type != Type::Error && rhs != sym->type) {
                error(id.line, id.column,
                      "incompatible reassignment: '" + id.lexeme + "' was first assigned " +
                          withArticle(sym->type) + " value at line " + std::to_string(sym->line) +
                          ", column " + std::to_string(sym->column) + ", but is now assigned " +
                          withArticle(rhs) + " value");
            } else {
                trace(id.line, p(P_Simple_Assign) + " SimpleStmt -> id AssignOp Expr: Expr.type = " +
                                   typeName(rhs) + " matches '" + id.lexeme + "' : " +
                                   typeName(sym->type) + " (reassignment)");
            }
        }
        cur_.assigned.insert(id.lexeme);
    }

    // p22: IfStmt -> if Expr : Block ElsePart ; p23-p25
    Stmt ifStmt(const ParseNode& nd) {
        Stmt s;
        s.kind = Stmt::Kind::If;
        s.line = nd.child(0).token.line;
        s.column = nd.child(0).token.column;
        const Flow before = cur_;
        std::vector<Flow> ends;

        s.conds.push_back(condition(nd.child(1)));
        s.bodies.push_back(block(nd.child(3)));
        ends.push_back(cur_);

        const ParseNode* part = &nd.child(4);
        while (part->production == P_Else_Elif) {
            cur_ = before;
            s.conds.push_back(condition(part->child(1)));
            s.bodies.push_back(block(part->child(3)));
            ends.push_back(cur_);
            part = &part->child(4);
        }
        if (part->production == P_Else_Else) {
            cur_ = before;
            s.hasElse = true;
            s.elseBody = block(part->child(2));
            ends.push_back(cur_);
        } else {
            ends.push_back(before);  // no else: the if may be skipped entirely
        }
        Flow after = ends[0];
        // "if True:" (or another always-true literal) always runs its first branch.
        if (!isAlwaysTrue(*s.conds[0]))
            for (size_t i = 1; i < ends.size(); ++i) after = meet(after, ends[i]);
        cur_ = after;
        trace(s.line, p(P_If) + " if: variables assigned on every path afterwards = " +
                          describeFlow(after));
        return s;
    }

    // p26: WhileStmt -> while Expr : Block
    Stmt whileStmt(const ParseNode& nd) {
        Stmt s;
        s.kind = Stmt::Kind::While;
        s.line = nd.child(0).token.line;
        s.column = nd.child(0).token.column;
        s.conds.push_back(condition(nd.child(1)));
        const bool forever = isAlwaysTrue(*s.conds[0]);
        const Flow before = cur_;
        breaks_.emplace_back();
        s.bodies.push_back(block(nd.child(3)));
        cur_ = loopExit(before, forever);
        return s;
    }

    // p27: ForStmt -> for id in id ( ArgList ) : Block
    Stmt forStmt(const ParseNode& nd) {
        Stmt s;
        s.kind = Stmt::Kind::For;
        const Token& var = nd.child(1).token;
        const Token& fn = nd.child(3).token;
        s.line = nd.child(0).token.line;
        s.column = nd.child(0).token.column;
        s.name = var.lexeme;
        if (fn.lexeme != "range") {
            error(fn.line, fn.column, "only 'for " + var.lexeme + " in range(...)' loops are "
                                      "supported, not '" + fn.lexeme + "(...)'");
        }
        s.args = args(nd.child(5));
        if (s.args.empty() || s.args.size() > 3) {
            error(fn.line, fn.column, "range() takes 1 to 3 arguments, got " +
                                          std::to_string(s.args.size()));
        }
        for (const ExprPtr& a : s.args) {
            requireValue(*a);
            if (a->type != Type::Error && a->type != Type::Int && a->type != Type::Bool) {
                error(a->line, a->column, "range() arguments must be int, not " +
                                              std::string(typeName(a->type)));
            }
        }
        if (s.args.size() == 3 && isZeroLiteral(*s.args[2])) {
            error(s.args[2]->line, s.args[2]->column, "range() step must not be zero");
        }
        // The loop variable is an int assigned at every iteration.
        Symbol* sym = table().find(var.lexeme);
        if (!sym) {
            Symbol ns;
            ns.name = var.lexeme;
            ns.type = declaredType(var.lexeme, Type::Int);
            ns.line = var.line;
            ns.column = var.column;
            ns.assignments = 1;
            table().entries.push_back(ns);
            s.declares = true;
        } else {
            sym->assignments++;
            if (sym->type == Type::Str) {
                error(var.line, var.column,
                      "loop variable '" + var.lexeme + "' is an int here, but it was first "
                      "assigned " + withArticle(sym->type) + " value at line " +
                      std::to_string(sym->line));
            }
        }
        trace(var.line, p(P_For) + " for: '" + var.lexeme + "' : int (loop variable)");
        Flow before = cur_;
        cur_.assigned.insert(var.lexeme);
        breaks_.emplace_back();
        s.bodies.push_back(block(nd.child(8)));
        // A range with literal bounds that is not empty runs at least once, so the
        // loop variable certainly has a value afterwards (as in Python).
        if (literalRangeRuns(s.args)) before.assigned.insert(var.lexeme);
        cur_ = loopExit(before, false);
        return s;
    }

    static bool literalValue(const Expr& e, long long* v) {
        if (e.kind == Expr::Kind::IntLit) { *v = e.intValue; return true; }
        if (e.kind == Expr::Kind::Group) return literalValue(*e.lhs, v);
        if (e.kind == Expr::Kind::Unary && literalValue(*e.lhs, v)) {
            if (e.op == "-") *v = -*v;
            return true;
        }
        return false;
    }

    static bool literalRangeRuns(const std::vector<ExprPtr>& a) {
        long long start = 0, stop = 0, step = 1;
        if (a.empty() || a.size() > 3) return false;
        if (a.size() == 1) return literalValue(*a[0], &stop) && stop > 0;
        if (!literalValue(*a[0], &start) || !literalValue(*a[1], &stop)) return false;
        if (a.size() == 3 && !literalValue(*a[2], &step)) return false;
        return step > 0 ? start < stop : step < 0 && start > stop;
    }

    // After a loop: either the condition was false (state before the loop, since
    // the body may not run at all) or a 'break' happened.
    Flow loopExit(const Flow& before, bool forever) {
        Flow after;
        after.unreachable = true;  // neutral element of meet()
        if (!forever) after = before;
        for (const Flow& b : breaks_.back()) after = meet(after, b);
        breaks_.pop_back();
        return after;
    }

    static std::string describeFlow(const Flow& f) {
        if (f.unreachable) return "(unreachable)";
        std::string s = "{";
        for (const std::string& n : f.assigned) s += (s.size() > 1 ? ", " : "") + n;
        return s + "}";
    }

    std::vector<ExprPtr> args(const ParseNode& nd) {
        std::vector<ExprPtr> out;
        if (nd.production == P_ArgList_Eps) return out;
        out.push_back(expr(nd.child(0)));
        const ParseNode* tail = &nd.child(1);
        while (tail->production == P_ArgTail_More) {
            out.push_back(expr(tail->child(1)));
            tail = &tail->child(2);
        }
        return out;
    }

    // A condition may have any type: its Python truth value is used.
    ExprPtr condition(const ParseNode& nd) { return expr(nd); }

    // A value that is stored, printed, passed or computed with must not be an
    // and/or of non-bool operands.
    void requireValue(const Expr& e) {
        if (e.conditionOnly) {
            error(e.line, e.column,
                  "'" + e.op + "' with non-bool operands can only be used as a condition (in "
                  "Python it would return one of the operands); compare the values first, "
                  "e.g. 'x != 0 " + e.op + " y != 0'");
        }
    }

    static bool isAlwaysTrue(const Expr& e) {
        return (e.kind == Expr::Kind::BoolLit && e.boolValue) ||
               (e.kind == Expr::Kind::IntLit && e.intValue != 0);
    }

    static bool isZeroLiteral(const Expr& e) {
        if (e.kind == Expr::Kind::IntLit) return e.intValue == 0;
        if (e.kind == Expr::Kind::RealLit) return e.literal.find_first_of("123456789") == std::string::npos && e.literal.find_first_of("eE") == std::string::npos;
        if (e.kind == Expr::Kind::Unary || e.kind == Expr::Kind::Group) return isZeroLiteral(*e.lhs);
        return false;
    }

    // -------------------------------------------------------------- expressions

    static ExprPtr node(Expr::Kind k, const Token& at) {
        auto e = std::make_unique<Expr>();
        e->kind = k;
        e->line = at.line;
        e->column = at.column;
        return e;
    }

    // p32: Expr -> AndExpr OrTail ; p33/p34 (left is inherited along the tail)
    ExprPtr expr(const ParseNode& nd) {
        ExprPtr left = andExpr(nd.child(0));
        const ParseNode* tail = &nd.child(1);
        while (tail->production == P_OrTail_More) {
            ExprPtr right = andExpr(tail->child(1));
            left = logical(tail->child(0).token, std::move(left), std::move(right));
            tail = &tail->child(2);
        }
        return left;
    }

    // p35: AndExpr -> NotExpr AndTail ; p36/p37
    ExprPtr andExpr(const ParseNode& nd) {
        ExprPtr left = notExpr(nd.child(0));
        const ParseNode* tail = &nd.child(1);
        while (tail->production == P_AndTail_More) {
            ExprPtr right = notExpr(tail->child(1));
            left = logical(tail->child(0).token, std::move(left), std::move(right));
            tail = &tail->child(2);
        }
        return left;
    }

    ExprPtr logical(const Token& op, ExprPtr l, ExprPtr r) {
        ExprPtr e = node(Expr::Kind::Logical, op);
        e->op = op.lexeme;
        e->type = Type::Bool;
        if (l->type == Type::Error || r->type == Type::Error) e->type = Type::Error;
        else if (l->type != Type::Bool || r->type != Type::Bool) e->conditionOnly = true;
        trace(op.line, std::string(op.lexeme == "or" ? p(P_OrTail_More) : p(P_AndTail_More)) +
                           ": " + typeName(l->type) + " " + op.lexeme + " " + typeName(r->type) +
                           " => bool" + (e->conditionOnly ? " (condition only)" : ""));
        e->lhs = std::move(l);
        e->rhs = std::move(r);
        return e;
    }

    // p38: NotExpr -> not NotExpr | p39: NotExpr -> Comparison
    ExprPtr notExpr(const ParseNode& nd) {
        if (nd.production == P_Not_Not) {
            ExprPtr e = node(Expr::Kind::Not, nd.child(0).token);
            e->lhs = notExpr(nd.child(1));
            e->type = e->lhs->type == Type::Error ? Type::Error : Type::Bool;
            return e;
        }
        return comparison(nd.child(0));
    }

    // p40: Comparison -> Sum CompTail ; p41/p42
    ExprPtr comparison(const ParseNode& nd) {
        ExprPtr first = sum(nd.child(0));
        const ParseNode* tail = &nd.child(1);
        if (tail->production == P_CompTail_Eps) return first;
        const Token& firstOp = tail->child(0).child(0).token;
        ExprPtr e = node(Expr::Kind::Compare, firstOp);
        e->type = Type::Bool;
        requireValue(*first);
        e->operands.push_back(std::move(first));
        while (tail->production == P_CompTail_More) {
            const Token& op = tail->child(0).child(0).token;
            ExprPtr right = sum(tail->child(1));
            requireValue(*right);
            const Type lt = e->operands.back()->type, rt = right->type;
            if (lt == Type::Error || rt == Type::Error) {
                e->type = Type::Error;
            } else if (!((isNumeric(lt) && isNumeric(rt)) || (lt == Type::Str && rt == Type::Str))) {
                error(op.line, op.column, "cannot compare " + std::string(typeName(lt)) + " with " +
                                              typeName(rt) + " using '" + op.lexeme + "'");
                e->type = Type::Error;
            } else {
                trace(op.line, p(P_CompTail_More) + ": " + typeName(lt) + " " + op.lexeme + " " +
                                   typeName(rt) + " => bool");
            }
            e->ops.push_back(op.lexeme);
            e->operands.push_back(std::move(right));
            tail = &tail->child(2);
        }
        return e;
    }

    // p49: Sum -> Term SumTail ; p50-p52
    ExprPtr sum(const ParseNode& nd) {
        ExprPtr left = term(nd.child(0));
        const ParseNode* tail = &nd.child(1);
        while (tail->production != P_SumTail_Eps) {
            const Token& op = tail->child(0).token;
            ExprPtr right = term(tail->child(1));
            left = binary(op, tail->production, std::move(left), std::move(right));
            tail = &tail->child(2);
        }
        return left;
    }

    // p53: Term -> Unary TermTail ; p54/p55
    ExprPtr term(const ParseNode& nd) {
        ExprPtr left = unary(nd.child(0));
        const ParseNode* tail = &nd.child(1);
        while (tail->production == P_TermTail_More) {
            const Token& op = tail->child(0).child(0).token;
            ExprPtr right = unary(tail->child(1));
            left = binary(op, tail->production, std::move(left), std::move(right));
            tail = &tail->child(2);
        }
        return left;
    }

    // Type of `l op r` for an arithmetic operator; reports an error when invalid.
    Type binaryType(const std::string& op, Type lt, Type rt, const Token& at, bool report) {
        if (lt == Type::Error || rt == Type::Error) return Type::Error;
        if (isNumeric(lt) && isNumeric(rt)) {
            if (op == "/") {
                const Type w = widen(lt, rt);
                return w == Type::Float ? Type::Float : Type::Double;
            }
            return widen(lt, rt);
        }
        if (op == "+" && lt == Type::Str && rt == Type::Str) return Type::Str;
        if (report) {
            std::string why;
            if (op == "+" && (lt == Type::Str || rt == Type::Str))
                why = "a str can only be added to another str (use str(...) to convert)";
            else if (op == "*" && (lt == Type::Str || rt == Type::Str))
                why = "repeating a str with '*' is not supported (C++ has no such operator)";
            else if (op == "%" && lt == Type::Str)
                why = "string formatting with '%' is not supported";
            else
                why = std::string(!isNumeric(lt) ? "the left operand is " + std::string(typeName(lt))
                                                 : "the right operand is " + std::string(typeName(rt)));
            error(at.line, at.column, "invalid arithmetic: operator '" + op + "' cannot be used "
                                      "with " + typeName(lt) + " and " + typeName(rt) + ": " + why);
        }
        return Type::Error;
    }

    ExprPtr binary(const Token& op, int production, ExprPtr l, ExprPtr r) {
        ExprPtr e = node(Expr::Kind::Binary, op);
        e->op = op.lexeme;
        requireValue(*l);
        requireValue(*r);
        e->type = binaryType(op.lexeme, l->type, r->type, op, true);
        if ((op.lexeme == "/" || op.lexeme == "//" || op.lexeme == "%") && isZeroLiteral(*r)) {
            error(r->line, r->column, "division by zero (Python raises ZeroDivisionError here)");
            e->type = Type::Error;
        }
        if (e->type != Type::Error) {
            trace(op.line, p(production) + ": left.type = " + typeName(l->type) +
                               ", right.type = " + typeName(r->type) + " => type of '" + op.lexeme +
                               "' node = " + typeName(e->type));
        }
        e->lhs = std::move(l);
        e->rhs = std::move(r);
        return e;
    }

    // p60: Unary -> - Unary | p61: + Unary | p62: Primary
    ExprPtr unary(const ParseNode& nd) {
        if (nd.production == P_Unary_Primary) return primary(nd.child(0));
        const Token& op = nd.child(0).token;
        ExprPtr e = node(Expr::Kind::Unary, op);
        e->op = op.lexeme;
        minusContext_ = op.lexeme == "-";  // allows the literal in -2147483648
        e->lhs = unary(nd.child(1));
        minusContext_ = false;
        requireValue(*e->lhs);
        const Type t = e->lhs->type;
        if (t == Type::Error) {
            e->type = Type::Error;
        } else if (!isNumeric(t)) {
            error(op.line, op.column, "unary '" + op.lexeme + "' needs a number, not " +
                                          std::string(typeName(t)));
            e->type = Type::Error;
        } else {
            e->type = t == Type::Bool ? Type::Int : t;
        }
        return e;
    }

    // p63-p72
    ExprPtr primary(const ParseNode& nd) {
        const Token& t = nd.child(0).token;
        const bool negated = minusContext_;
        minusContext_ = false;
        if (nd.production == P_Primary_Int && t.intValue > 2147483647 && !negated) {
            error(t.line, t.column, "integer literal " + t.lexeme +
                                        " is too large for int (maximum is 2147483647)");
        }
        switch (nd.production) {
            case P_Primary_Group: {
                ExprPtr e = node(Expr::Kind::Group, t);
                e->lhs = expr(nd.child(1));
                e->type = e->lhs->type;
                e->conditionOnly = e->lhs->conditionOnly;
                e->op = e->lhs->op;
                return e;
            }
            case P_Primary_Id:
                if (nd.child(1).production == P_CallOpt_Call) return call(t, nd.child(1).child(1));
                return variable(t);
            case P_Primary_Int: {
                ExprPtr e = node(Expr::Kind::IntLit, t);
                e->intValue = t.intValue;
                e->type = Type::Int;
                return e;
            }
            case P_Primary_Double:
            case P_Primary_Float: {
                ExprPtr e = node(Expr::Kind::RealLit, t);
                e->literal = t.lexeme;
                e->type = nd.production == P_Primary_Double ? Type::Double : Type::Float;
                return e;
            }
            case P_Primary_String: {
                ExprPtr e = node(Expr::Kind::StrLit, t);
                e->strValue = t.strValue;
                e->type = Type::Str;
                return e;
            }
            default: {  // True / False
                ExprPtr e = node(Expr::Kind::BoolLit, t);
                e->boolValue = nd.production == P_Primary_True;
                e->type = Type::Bool;
                return e;
            }
        }
    }

    // Checks that `id` names a variable with a value here; returns false on error.
    bool useVariable(const Token& id, Symbol* sym) {
        if (!sym) {
            std::string msg = "variable '" + id.lexeme + "' is used before it is assigned";
            if (std::string s = suggestion(id.lexeme); !s.empty())
                msg += " (did you mean '" + s + "'?)";
            else if (isBuiltinFunction(id.lexeme))
                msg = "'" + id.lexeme + "' is a function; call it like " + id.lexeme + "(...)";
            error(id.line, id.column, msg);
            return false;
        }
        sym->uses++;
        if (!cur_.unreachable && !cur_.assigned.count(id.lexeme)) {
            error(id.line, id.column,
                  "variable '" + id.lexeme + "' might not have a value here: it is only "
                  "assigned on some paths (for example inside an if without else, or inside a "
                  "loop that may not run)");
            return false;
        }
        return true;
    }

    ExprPtr variable(const Token& id) {
        ExprPtr e = node(Expr::Kind::Var, id);
        e->name = id.lexeme;
        Symbol* sym = table().find(id.lexeme);
        if (useVariable(id, sym)) {
            e->type = sym->type;
            trace(id.line, p(P_Primary_Id) + " Primary -> id: Primary.type = type of '" +
                               id.lexeme + "' in the symbol table = " + typeName(sym->type));
        }
        return e;
    }

    // Builtin calls: input([prompt]) int(x) float(x) str(x) abs(x) len(s) min(...) max(...)
    ExprPtr call(const Token& fn, const ParseNode& argNode) {
        ExprPtr e = node(Expr::Kind::Call, fn);
        e->name = fn.lexeme;
        e->operands = args(argNode);
        for (const ExprPtr& a : e->operands) requireValue(*a);
        const std::string& f = fn.lexeme;
        auto fail = [&](const std::string& msg) {
            error(fn.line, fn.column, msg);
            e->type = Type::Error;
            return std::move(e);
        };
        if (table().find(f)) {
            return fail("'" + f + "' is a variable in this program, so it cannot be called");
        }
        if (f == "range") {
            return fail("range(...) can only be used in 'for ... in range(...)'");
        }
        if (!isBuiltinFunction(f)) {
            return fail("unknown function '" + f + "' (supported: input, int, float, str, abs, "
                        "len, min, max; defining functions with def is not supported)");
        }
        for (const ExprPtr& a : e->operands)
            if (a->type == Type::Error) {
                e->type = Type::Error;
                return e;
            }
        const size_t n = e->operands.size();
        auto argType = [&](size_t i) { return e->operands[i]->type; };
        if (f == "input") {
            if (n > 1) return fail("input() takes at most 1 argument");
            e->type = Type::Str;
            inputCalls_.push_back(e.get());  // checked by the statement that contains it
        } else if (f == "int" || f == "float" || f == "str") {
            if (n != 1) return fail(f + "() takes exactly 1 argument here");
            if (f != "str" && !isNumeric(argType(0)) && argType(0) != Type::Str)
                return fail(f + "() cannot convert " + std::string(typeName(argType(0))));
            e->type = f == "int" ? Type::Int : f == "float" ? Type::Double : Type::Str;
        } else if (f == "abs") {
            if (n != 1 || !isNumeric(argType(0))) return fail("abs() takes exactly 1 number");
            e->type = argType(0) == Type::Bool ? Type::Int : argType(0);
        } else if (f == "len") {
            if (n != 1 || argType(0) != Type::Str) return fail("len() takes exactly 1 str here");
            e->type = Type::Int;
        } else {  // min / max
            if (n < 2) return fail(f + "() needs at least 2 arguments here");
            Type t = argType(0);
            for (size_t i = 1; i < n; ++i) {
                const Type a = argType(i);
                if (isNumeric(t) && isNumeric(a)) t = widen(t, a);
                else if (!(t == Type::Str && a == Type::Str))
                    return fail(f + "() arguments must be all numbers or all str");
            }
            e->type = t == Type::Bool ? Type::Int : t;
        }
        trace(fn.line, p(P_CallOpt_Call) + " " + f + "(...) : " + typeName(e->type));
        return e;
    }

    std::string suggestion(const std::string& name) {
        std::string best;
        int bestD = 3;  // suggest only close names (distance <= 2)
        for (const Symbol& s : table().entries) {
            const int d = editDistance(name, s.name);
            if (d < bestD) {
                bestD = d;
                best = s.name;
            }
        }
        return best;
    }

    void assignCppNames() {
        std::vector<std::string> taken;
        for (const Symbol& s : table().entries) taken.push_back(s.name);
        for (Symbol& s : table().entries) {
            s.cppName = safeCppName(s.name, taken);
            if (s.cppName != s.name) taken.push_back(s.cppName);
        }
    }
};

}  // namespace

SemanticResult analyze(const ParseNode& root) {
    // A variable that is later assigned a wider number (x = 0 ... x = x + 0.5) must be
    // declared with that wider type, so the analysis is repeated with those types
    // until nothing changes (at most a few passes, since types only get wider).
    std::map<std::string, Type> forced;
    for (int pass = 0;; ++pass) {
        Evaluator ev(forced);
        SemanticResult r = ev.run(root);
        bool changed = false;
        for (const auto& w : ev.widened()) {
            Type& f = forced[w.first];
            if (f != w.second && (!isNumeric(f) || f == Type::Bool || widen(f, w.second) != f)) {
                f = isNumeric(f) && f != Type::Bool ? widen(f, w.second) : w.second;
                changed = true;
            }
        }
        if (!changed || pass == 5) return r;
    }
}

}  // namespace minipy
