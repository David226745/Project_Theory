// Grammar.h - the context-free grammar of MiniPy and the derivation-tree node.
//
// Course link: Chapter 3, p.4 "Grammar: Formal Definition" - G = (VT, VN, P, S).
// Chapter 3, p.12 - MiniPy's grammar is Type 2 (context-free): every left-hand
// side is a single nonterminal. Chapter 4, p.19 and p.29 - precedence is encoded
// with one nonterminal per level and left recursion is eliminated
// (E -> T E', E' -> + T E' | eps, ...), which makes the grammar suitable for a
// predictive recursive-descent parser (Chapter 4, p.11 "Predictive parser").
//
// The full list of numbered productions is in Grammar.cpp (grammarProductions)
// and in docs/DESIGN.md. The constants below name each production number so the
// parser and the semantic analyzer refer to the same rules.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Token.h"

namespace minipy {

// Production numbers p1..p76.
enum Prod : int {
    P_Program = 1,
    P_StmtList_More, P_StmtList_Eps,
    P_Stmt_Simple, P_Stmt_If, P_Stmt_While, P_Stmt_For,
    P_Simple_Assign, P_Simple_Print, P_Simple_Pass, P_Simple_Break, P_Simple_Continue,
    P_AssignOp_Eq, P_AssignOp_Plus, P_AssignOp_Minus, P_AssignOp_Star, P_AssignOp_Slash,
    P_AssignOp_DSlash, P_AssignOp_Percent,
    P_Block_Indented, P_Block_Inline,
    P_If,
    P_Else_Elif, P_Else_Else, P_Else_Eps,
    P_While,
    P_For,
    P_ArgList_Some, P_ArgList_Eps,
    P_ArgTail_More, P_ArgTail_Eps,
    P_Expr,
    P_OrTail_More, P_OrTail_Eps,
    P_AndExpr,
    P_AndTail_More, P_AndTail_Eps,
    P_Not_Not, P_Not_Comparison,
    P_Comparison,
    P_CompTail_More, P_CompTail_Eps,
    P_CompOp_Eq, P_CompOp_Ne, P_CompOp_Lt, P_CompOp_Gt, P_CompOp_Le, P_CompOp_Ge,
    P_Sum,
    P_SumTail_Plus, P_SumTail_Minus, P_SumTail_Eps,
    P_Term,
    P_TermTail_More, P_TermTail_Eps,
    P_MulOp_Star, P_MulOp_Slash, P_MulOp_DSlash, P_MulOp_Percent,
    P_Unary_Minus, P_Unary_Plus, P_Unary_Primary,
    P_Primary_Group, P_Primary_Id, P_Primary_Int, P_Primary_Double, P_Primary_Float,
    P_Primary_String, P_Primary_True, P_Primary_False,
    P_CallOpt_Call, P_CallOpt_Eps,
    // p73-p76 (added later, so the numbers above stay the same): ";" between statements
    P_SimpleTail_Semi, P_SimpleTail_Eps, P_SemiRest_Stmt, P_SemiRest_Eps,
    P_Count = P_SemiRest_Eps  // number of productions (76)
};

struct Production {
    int number;                    // p1..p76
    std::string lhs;               // nonterminal
    std::vector<std::string> rhs;  // empty vector = epsilon
};

// All productions, index i holds production number i+1.
const std::vector<Production>& grammarProductions();

// "p32: Expr -> AndExpr OrTail"
std::string productionText(int number);

// The whole grammar as text (VT, VN, S, numbered P) for documentation/GUI.
std::string grammarText();

// Derivation (parse) tree node. Mirrors Chapter 4, p.61 "Declaration of a node"
// (label, production name, children) and Chapter 5, p.13 "Node declaration".
struct ParseNode {
    std::string label;      // nonterminal name, terminal symbol, or "ε"
    int production = 0;     // production applied at an internal node (0 for leaves)
    bool terminal = false;  // leaf holding a matched token
    bool epsilon = false;   // leaf standing for the empty string
    Token token;            // valid when terminal == true
    std::vector<std::unique_ptr<ParseNode>> children;

    ParseNode* add(std::unique_ptr<ParseNode> child) {
        children.push_back(std::move(child));
        return children.back().get();
    }
    const ParseNode& child(size_t i) const { return *children.at(i); }
};

// One-line description of a node: "Sum  [p49: Sum -> Term SumTail]",
// "id 'price'  (line 3, col 9)" or "ε".
std::string describeNode(const ParseNode& n);

// Indented multi-line rendering of the whole tree (CLI --tree).
std::string treeToText(const ParseNode& root);

}  // namespace minipy
