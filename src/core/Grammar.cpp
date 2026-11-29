// Grammar.cpp - production table and derivation-tree printing.
#include "Grammar.h"

#include <sstream>

namespace minipy {

const std::vector<Production>& grammarProductions() {
    // The order must match enum Prod in Grammar.h (checked by the tests).
    static const std::vector<Production> P = {
        {P_Program, "Program", {"StmtList"}},
        {P_StmtList_More, "StmtList", {"Stmt", "StmtList"}},
        {P_StmtList_Eps, "StmtList", {}},
        {P_Stmt_Simple, "Stmt", {"SimpleStmt", "SimpleTail", "NEWLINE"}},
        {P_Stmt_If, "Stmt", {"IfStmt"}},
        {P_Stmt_While, "Stmt", {"WhileStmt"}},
        {P_Stmt_For, "Stmt", {"ForStmt"}},
        {P_Simple_Assign, "SimpleStmt", {"id", "AssignOp", "Expr"}},
        {P_Simple_Print, "SimpleStmt", {"print", "(", "ArgList", ")"}},
        {P_Simple_Pass, "SimpleStmt", {"pass"}},
        {P_Simple_Break, "SimpleStmt", {"break"}},
        {P_Simple_Continue, "SimpleStmt", {"continue"}},
        {P_AssignOp_Eq, "AssignOp", {"="}},
        {P_AssignOp_Plus, "AssignOp", {"+="}},
        {P_AssignOp_Minus, "AssignOp", {"-="}},
        {P_AssignOp_Star, "AssignOp", {"*="}},
        {P_AssignOp_Slash, "AssignOp", {"/="}},
        {P_AssignOp_DSlash, "AssignOp", {"//="}},
        {P_AssignOp_Percent, "AssignOp", {"%="}},
        {P_Block_Indented, "Block", {"NEWLINE", "INDENT", "Stmt", "StmtList", "DEDENT"}},
        {P_Block_Inline, "Block", {"SimpleStmt", "SimpleTail", "NEWLINE"}},
        {P_If, "IfStmt", {"if", "Expr", ":", "Block", "ElsePart"}},
        {P_Else_Elif, "ElsePart", {"elif", "Expr", ":", "Block", "ElsePart"}},
        {P_Else_Else, "ElsePart", {"else", ":", "Block"}},
        {P_Else_Eps, "ElsePart", {}},
        {P_While, "WhileStmt", {"while", "Expr", ":", "Block"}},
        {P_For, "ForStmt", {"for", "id", "in", "id", "(", "ArgList", ")", ":", "Block"}},
        {P_ArgList_Some, "ArgList", {"Expr", "ArgTail"}},
        {P_ArgList_Eps, "ArgList", {}},
        {P_ArgTail_More, "ArgTail", {",", "Expr", "ArgTail"}},
        {P_ArgTail_Eps, "ArgTail", {}},
        {P_Expr, "Expr", {"AndExpr", "OrTail"}},
        {P_OrTail_More, "OrTail", {"or", "AndExpr", "OrTail"}},
        {P_OrTail_Eps, "OrTail", {}},
        {P_AndExpr, "AndExpr", {"NotExpr", "AndTail"}},
        {P_AndTail_More, "AndTail", {"and", "NotExpr", "AndTail"}},
        {P_AndTail_Eps, "AndTail", {}},
        {P_Not_Not, "NotExpr", {"not", "NotExpr"}},
        {P_Not_Comparison, "NotExpr", {"Comparison"}},
        {P_Comparison, "Comparison", {"Sum", "CompTail"}},
        {P_CompTail_More, "CompTail", {"CompOp", "Sum", "CompTail"}},
        {P_CompTail_Eps, "CompTail", {}},
        {P_CompOp_Eq, "CompOp", {"=="}},
        {P_CompOp_Ne, "CompOp", {"!="}},
        {P_CompOp_Lt, "CompOp", {"<"}},
        {P_CompOp_Gt, "CompOp", {">"}},
        {P_CompOp_Le, "CompOp", {"<="}},
        {P_CompOp_Ge, "CompOp", {">="}},
        {P_Sum, "Sum", {"Term", "SumTail"}},
        {P_SumTail_Plus, "SumTail", {"+", "Term", "SumTail"}},
        {P_SumTail_Minus, "SumTail", {"-", "Term", "SumTail"}},
        {P_SumTail_Eps, "SumTail", {}},
        {P_Term, "Term", {"Unary", "TermTail"}},
        {P_TermTail_More, "TermTail", {"MulOp", "Unary", "TermTail"}},
        {P_TermTail_Eps, "TermTail", {}},
        {P_MulOp_Star, "MulOp", {"*"}},
        {P_MulOp_Slash, "MulOp", {"/"}},
        {P_MulOp_DSlash, "MulOp", {"//"}},
        {P_MulOp_Percent, "MulOp", {"%"}},
        {P_Unary_Minus, "Unary", {"-", "Unary"}},
        {P_Unary_Plus, "Unary", {"+", "Unary"}},
        {P_Unary_Primary, "Unary", {"Primary"}},
        {P_Primary_Group, "Primary", {"(", "Expr", ")"}},
        {P_Primary_Id, "Primary", {"id", "CallOpt"}},
        {P_Primary_Int, "Primary", {"int"}},
        {P_Primary_Double, "Primary", {"double"}},
        {P_Primary_Float, "Primary", {"float"}},
        {P_Primary_String, "Primary", {"string"}},
        {P_Primary_True, "Primary", {"True"}},
        {P_Primary_False, "Primary", {"False"}},
        {P_CallOpt_Call, "CallOpt", {"(", "ArgList", ")"}},
        {P_CallOpt_Eps, "CallOpt", {}},
        {P_SimpleTail_Semi, "SimpleTail", {";", "SemiRest"}},
        {P_SimpleTail_Eps, "SimpleTail", {}},
        {P_SemiRest_Stmt, "SemiRest", {"SimpleStmt", "SimpleTail"}},
        {P_SemiRest_Eps, "SemiRest", {}},
    };
    return P;
}

std::string productionText(int number) {
    const auto& P = grammarProductions();
    if (number < 1 || number > static_cast<int>(P.size())) return "?";
    const Production& p = P[number - 1];
    std::string s = "p" + std::to_string(p.number) + ": " + p.lhs + " ->";
    if (p.rhs.empty()) s += " ε";
    for (const std::string& sym : p.rhs) s += " " + sym;
    return s;
}

std::string grammarText() {
    std::ostringstream o;
    o << "G = (VT, VN, P, S)\n";
    o << "VT = { id, int, double, float, string, print, if, elif, else, while, for, in, and, or,\n"
         "       not, True, False, pass, break, continue, = += -= *= /= //= %=, + - * / // %,\n"
         "       == != < > <= >=, ( ) : , ;, NEWLINE, INDENT, DEDENT }   ($ = end of input)\n";
    o << "VN = { Program, StmtList, Stmt, SimpleStmt, AssignOp, Block, IfStmt, ElsePart,\n"
         "       WhileStmt, ForStmt, ArgList, ArgTail, Expr, OrTail, AndExpr, AndTail, NotExpr,\n"
         "       Comparison, CompTail, CompOp, Sum, SumTail, Term, TermTail, MulOp, Unary,\n"
         "       Primary, CallOpt, SimpleTail, SemiRest }\n";
    o << "S  = Program\n";
    o << "P:\n";
    for (const Production& p : grammarProductions()) o << "  " << productionText(p.number) << "\n";
    return o.str();
}

std::string describeNode(const ParseNode& n) {
    if (n.epsilon) return "ε";
    if (n.terminal) {
        std::string s = n.label;
        const Token& t = n.token;
        if (t.kind == TokenKind::Identifier || t.kind == TokenKind::Integer ||
            t.kind == TokenKind::Double || t.kind == TokenKind::Float ||
            t.kind == TokenKind::String) {
            s += "  " + t.lexeme;
        }
        if (t.synthetic) {
            s += "  (added by the lexer)";
        } else {
            s += "  (line " + std::to_string(t.line) + ", col " + std::to_string(t.column) + ")";
        }
        return s;
    }
    return n.label + "   [" + productionText(n.production) + "]";
}

namespace {
void treeLines(const ParseNode& n, const std::string& indent, std::ostringstream& o) {
    o << indent << describeNode(n) << "\n";
    for (const auto& c : n.children) treeLines(*c, indent + "  ", o);
}
}  // namespace

std::string treeToText(const ParseNode& root) {
    std::ostringstream o;
    treeLines(root, "", o);
    return o.str();
}

}  // namespace minipy
