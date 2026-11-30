#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Token.h"

namespace minipy {

// the numbers p1–p76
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
    P_SimpleTail_Semi, P_SimpleTail_Eps, P_SemiRest_Stmt, P_SemiRest_Eps,
    P_Count = P_SemiRest_Eps
};

struct Production {
    int number;
    std::string lhs;
    std::vector<std::string> rhs;
};

const std::vector<Production>& grammarProductions();

std::string productionText(int number);

std::string grammarText();

struct ParseNode {
    std::string label;
    int production = 0;
    bool terminal = false;
    bool epsilon = false;
    Token token;
    std::vector<std::unique_ptr<ParseNode>> children;

    ParseNode* add(std::unique_ptr<ParseNode> child) {
        children.push_back(std::move(child));
        return children.back().get();
    }
    const ParseNode& child(size_t i) const { return *children.at(i); }
};

std::string describeNode(const ParseNode& n);

std::string treeToText(const ParseNode& root);

}
