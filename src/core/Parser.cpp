// Parser.cpp - one procedure per nonterminal; the lookahead token selects the
// production (LL(1)), and every procedure builds its derivation-tree node.
//
// Production choice by lookahead (see docs/DESIGN.md for the full table):
//   StmtList  : $ or DEDENT -> eps       otherwise -> Stmt StmtList
//   Stmt      : if / while / for -> compound statement, otherwise SimpleStmt NEWLINE
//   SimpleStmt: id -> assignment, print -> print(...), pass / break / continue
//   Block     : NEWLINE -> indented block, otherwise a simple statement on the same line
//   ElsePart  : elif / else / anything else -> eps
//   *Tail     : the tail's operator -> repeat, otherwise eps
//   Unary     : - / + / Primary
//   Primary   : ( id int double float string True False
//   CallOpt   : ( -> call, otherwise eps
// The right-recursive lists (StmtList, ElsePart, the operator tails) are written
// as loops that build exactly the same nested nodes, so long inputs do not need
// deep C++ recursion.
#include "Parser.h"

#include <stdexcept>

namespace minipy {

namespace {

// Thrown at the first syntax error; the parser stops there (Chapter 4, p.48:
// accept() prints "erreur" and exits when the expected symbol is not found).
struct SyntaxError : std::runtime_error {
    Diagnostic diag;
    explicit SyntaxError(Diagnostic d) : std::runtime_error(d.message), diag(std::move(d)) {}
};

bool isAssignOp(TokenKind k) {
    switch (k) {
        case TokenKind::Assign: case TokenKind::PlusEq: case TokenKind::MinusEq:
        case TokenKind::StarEq: case TokenKind::SlashEq: case TokenKind::DSlashEq:
        case TokenKind::PercentEq:
            return true;
        default:
            return false;
    }
}

bool isCompOp(TokenKind k) {
    switch (k) {
        case TokenKind::EqEq: case TokenKind::NotEq: case TokenKind::Lt:
        case TokenKind::Gt: case TokenKind::Le: case TokenKind::Ge:
            return true;
        default:
            return false;
    }
}

bool isMulOp(TokenKind k) {
    return k == TokenKind::Star || k == TokenKind::Slash || k == TokenKind::DSlash ||
           k == TokenKind::Percent;
}

bool startsSimpleStmt(TokenKind k) {
    return k == TokenKind::Identifier || k == TokenKind::KwPrint || k == TokenKind::KwPass ||
           k == TokenKind::KwBreak || k == TokenKind::KwContinue;
}

// Tokens that may follow a complete expression (FOLLOW set of the tails).
bool canFollowExpr(TokenKind k) {
    switch (k) {
        case TokenKind::Plus: case TokenKind::Minus: case TokenKind::KwAnd: case TokenKind::KwOr:
        case TokenKind::RParen: case TokenKind::Colon: case TokenKind::Comma: case TokenKind::Semicolon:
        case TokenKind::Newline:
            return true;
        default:
            return isCompOp(k);
    }
}

class Parser {
public:
    explicit Parser(const std::vector<Token>& toks) : toks_(toks) {}

    std::unique_ptr<ParseNode> parse() {
        auto root = nt("Program");
        root->production = P_Program;
        stmtList(*root->add(nt("StmtList")), false);
        if (peek().kind != TokenKind::EndOfInput) {
            error(peek(), "unexpected " + describeToken(peek()) + " after the end of the program");
        }
        return root;
    }

private:
    const std::vector<Token>& toks_;
    size_t pos_ = 0;
    int depth_ = 0;
    std::vector<Token> openParens_;  // '(' tokens not yet closed

    const Token& peek() const { return toks_[pos_]; }
    TokenKind kind() const { return toks_[pos_].kind; }

    [[noreturn]] void error(const Token& at, const std::string& msg) const {
        // An error on a later line than an unclosed '(' is almost always caused by
        // the missing ')' (newlines inside parentheses are joined), so report that.
        if (!openParens_.empty() && at.line > openParens_.back().line) {
            const Token& open = openParens_.back();
            throw SyntaxError(Diagnostic{Phase::Syntax, open.line, open.column,
                                         "'(' was never closed (missing ')')"});
        }
        throw SyntaxError(Diagnostic{Phase::Syntax, at.line, at.column, msg});
    }

    struct DepthGuard {
        Parser& p;
        explicit DepthGuard(Parser& parser) : p(parser) {
            if (++p.depth_ > kMaxNesting) {
                p.error(p.peek(), "expression is nested too deeply (more than " +
                                      std::to_string(kMaxNesting) + " levels)");
            }
        }
        ~DepthGuard() { --p.depth_; }
    };

    static std::unique_ptr<ParseNode> nt(const std::string& label) {
        auto n = std::make_unique<ParseNode>();
        n->label = label;
        return n;
    }

    static void epsilon(ParseNode& parent) {
        auto e = std::make_unique<ParseNode>();
        e->label = "ε";
        e->epsilon = true;
        parent.add(std::move(e));
    }

    // accept(): the current token must be `k`; it becomes a leaf of `parent`.
    const Token& accept(ParseNode& parent, TokenKind k, const std::string& whatIsExpected) {
        const Token& t = peek();
        if (t.kind != k) error(t, "expected " + whatIsExpected + " but found " + describeToken(t));
        auto leaf = std::make_unique<ParseNode>();
        leaf->label = tokenKindTerminal(k);
        leaf->terminal = true;
        leaf->token = t;
        parent.add(std::move(leaf));
        if (k == TokenKind::LParen) openParens_.push_back(t);
        if (k == TokenKind::RParen && !openParens_.empty()) openParens_.pop_back();
        ++pos_;
        return toks_[pos_ - 1];
    }

    void acceptClose(ParseNode& nd, const Token& open) {
        if (kind() != TokenKind::RParen) {
            if (kind() == TokenKind::Newline || kind() == TokenKind::EndOfInput) {
                throw SyntaxError(Diagnostic{Phase::Syntax, open.line, open.column,
                                             "'(' was never closed (missing ')')"});
            }
            error(peek(), "expected ',' or ')' but found " + describeToken(peek()));
        }
        accept(nd, TokenKind::RParen, "')'");
    }

    // ---------------------------------------------------------- statements

    // p2: StmtList -> Stmt StmtList | p3: StmtList -> eps
    void stmtList(ParseNode& first, bool inBlock) {
        ParseNode* nd = &first;
        while (true) {
            const TokenKind k = kind();
            if (k == TokenKind::EndOfInput || (inBlock && k == TokenKind::Dedent)) {
                nd->production = P_StmtList_Eps;
                epsilon(*nd);
                return;
            }
            nd->production = P_StmtList_More;
            stmt(*nd->add(nt("Stmt")));
            nd = nd->add(nt("StmtList"));
        }
    }

    // p4-p7
    void stmt(ParseNode& nd) {
        switch (kind()) {
            case TokenKind::KwIf:
                nd.production = P_Stmt_If;
                ifStmt(*nd.add(nt("IfStmt")));
                return;
            case TokenKind::KwWhile:
                nd.production = P_Stmt_While;
                whileStmt(*nd.add(nt("WhileStmt")));
                return;
            case TokenKind::KwFor:
                nd.production = P_Stmt_For;
                forStmt(*nd.add(nt("ForStmt")));
                return;
            case TokenKind::Indent:
                error(peek(), "unexpected indent (this line is indented but no block was opened "
                              "with ':' on the line before)");
            case TokenKind::KwElif:
            case TokenKind::KwElse:
                error(peek(), "'" + peek().lexeme + "' without a matching 'if' (check the "
                              "indentation of this line)");
            default:
                nd.production = P_Stmt_Simple;
                simpleStmt(*nd.add(nt("SimpleStmt")));
                simpleTail(*nd.add(nt("SimpleTail")));
                endOfStatement(nd);
        }
    }

    // p73: SimpleTail -> ; SemiRest | p74: eps ;  p75: SemiRest -> SimpleStmt SimpleTail | p76: eps
    // Lets several simple statements share a line: x = 1; y = 2  (a trailing ';' is allowed).
    void simpleTail(ParseNode& first) {
        ParseNode* nd = &first;
        while (kind() == TokenKind::Semicolon) {
            nd->production = P_SimpleTail_Semi;
            accept(*nd, TokenKind::Semicolon, "';'");
            ParseNode* rest = nd->add(nt("SemiRest"));
            if (!startsSimpleStmt(kind())) {
                rest->production = P_SemiRest_Eps;
                epsilon(*rest);
                return;
            }
            rest->production = P_SemiRest_Stmt;
            simpleStmt(*rest->add(nt("SimpleStmt")));
            nd = rest->add(nt("SimpleTail"));
        }
        nd->production = P_SimpleTail_Eps;
        epsilon(*nd);
    }

    void endOfStatement(ParseNode& nd) {
        if (kind() == TokenKind::RParen) error(peek(), "unmatched ')' (there is no '(' to close)");
        accept(nd, TokenKind::Newline, "end of line after the statement");
    }

    // p8-p12
    void simpleStmt(ParseNode& nd) {
        const Token& t = peek();
        switch (t.kind) {
            case TokenKind::Identifier: {
                nd.production = P_Simple_Assign;
                accept(nd, TokenKind::Identifier, "an identifier");
                if (!isAssignOp(kind())) {
                    if (kind() == TokenKind::LParen) {
                        error(peek(), "a call such as '" + t.lexeme + "(...)' cannot be used as a "
                                      "statement; only print(...) and assignments can");
                    }
                    error(peek(), "expected '=' (or +=, -=, *=, /=, //=, %=) after '" + t.lexeme +
                                      "' but found " + describeToken(peek()));
                }
                assignOp(*nd.add(nt("AssignOp")));
                expr(*nd.add(nt("Expr")));
                return;
            }
            case TokenKind::KwPrint: {
                nd.production = P_Simple_Print;
                accept(nd, TokenKind::KwPrint, "'print'");
                const Token& open = accept(nd, TokenKind::LParen, "'(' after 'print'");
                argList(*nd.add(nt("ArgList")));
                acceptClose(nd, open);
                return;
            }
            case TokenKind::KwPass:
                nd.production = P_Simple_Pass;
                accept(nd, TokenKind::KwPass, "'pass'");
                return;
            case TokenKind::KwBreak:
                nd.production = P_Simple_Break;
                accept(nd, TokenKind::KwBreak, "'break'");
                return;
            case TokenKind::KwContinue:
                nd.production = P_Simple_Continue;
                accept(nd, TokenKind::KwContinue, "'continue'");
                return;
            default:
                error(t, "expected a statement (assignment, print, if, while, for, pass, break "
                         "or continue) but found " + describeToken(t));
        }
    }

    // p13-p19
    void assignOp(ParseNode& nd) {
        const TokenKind k = kind();
        switch (k) {
            case TokenKind::Assign: nd.production = P_AssignOp_Eq; break;
            case TokenKind::PlusEq: nd.production = P_AssignOp_Plus; break;
            case TokenKind::MinusEq: nd.production = P_AssignOp_Minus; break;
            case TokenKind::StarEq: nd.production = P_AssignOp_Star; break;
            case TokenKind::SlashEq: nd.production = P_AssignOp_Slash; break;
            case TokenKind::DSlashEq: nd.production = P_AssignOp_DSlash; break;
            default: nd.production = P_AssignOp_Percent; break;
        }
        accept(nd, k, "an assignment operator");
    }

    // p20: Block -> NEWLINE INDENT Stmt StmtList DEDENT | p21: Block -> SimpleStmt NEWLINE
    void block(ParseNode& nd, const Token& header) {
        const std::string where = "'" + header.lexeme + "' on line " + std::to_string(header.line);
        if (kind() == TokenKind::Newline) {
            nd.production = P_Block_Indented;
            accept(nd, TokenKind::Newline, "end of line");
            if (kind() != TokenKind::Indent) {
                error(peek(), "expected an indented block after " + where);
            }
            accept(nd, TokenKind::Indent, "an indented block");
            stmt(*nd.add(nt("Stmt")));
            stmtList(*nd.add(nt("StmtList")), true);
            accept(nd, TokenKind::Dedent, "the end of the indented block");
        } else if (startsSimpleStmt(kind())) {
            nd.production = P_Block_Inline;
            simpleStmt(*nd.add(nt("SimpleStmt")));
            simpleTail(*nd.add(nt("SimpleTail")));
            endOfStatement(nd);
        } else {
            error(peek(), "expected a new line and an indented block after " + where +
                              " but found " + describeToken(peek()));
        }
    }

    void colon(ParseNode& nd, const std::string& after) {
        if (kind() == TokenKind::Assign) {
            error(peek(), "found '=' in a condition; use '==' to compare values");
        }
        accept(nd, TokenKind::Colon, "':' after " + after);
    }

    // p22: IfStmt -> if Expr : Block ElsePart
    void ifStmt(ParseNode& nd) {
        nd.production = P_If;
        const Token& kw = accept(nd, TokenKind::KwIf, "'if'");
        expr(*nd.add(nt("Expr")));
        colon(nd, "the if condition");
        block(*nd.add(nt("Block")), kw);
        elsePart(*nd.add(nt("ElsePart")));
    }

    // p23: ElsePart -> elif Expr : Block ElsePart | p24: else : Block | p25: eps
    void elsePart(ParseNode& first) {
        ParseNode* nd = &first;
        while (true) {
            if (kind() == TokenKind::KwElif) {
                nd->production = P_Else_Elif;
                const Token& kw = accept(*nd, TokenKind::KwElif, "'elif'");
                expr(*nd->add(nt("Expr")));
                colon(*nd, "the elif condition");
                block(*nd->add(nt("Block")), kw);
                nd = nd->add(nt("ElsePart"));
            } else if (kind() == TokenKind::KwElse) {
                nd->production = P_Else_Else;
                const Token& kw = accept(*nd, TokenKind::KwElse, "'else'");
                accept(*nd, TokenKind::Colon, "':' after 'else'");
                block(*nd->add(nt("Block")), kw);
                return;
            } else {
                nd->production = P_Else_Eps;
                epsilon(*nd);
                return;
            }
        }
    }

    // p26: WhileStmt -> while Expr : Block
    void whileStmt(ParseNode& nd) {
        nd.production = P_While;
        const Token& kw = accept(nd, TokenKind::KwWhile, "'while'");
        expr(*nd.add(nt("Expr")));
        colon(nd, "the while condition");
        block(*nd.add(nt("Block")), kw);
    }

    // p27: ForStmt -> for id in id ( ArgList ) : Block
    void forStmt(ParseNode& nd) {
        nd.production = P_For;
        const Token& kw = accept(nd, TokenKind::KwFor, "'for'");
        accept(nd, TokenKind::Identifier, "a loop variable name after 'for'");
        accept(nd, TokenKind::KwIn, "'in' after the loop variable");
        accept(nd, TokenKind::Identifier, "'range' after 'in' (only 'for x in range(...)' loops "
                                          "are supported)");
        const Token& open = accept(nd, TokenKind::LParen, "'(' after 'range'");
        argList(*nd.add(nt("ArgList")));
        acceptClose(nd, open);
        accept(nd, TokenKind::Colon, "':' after 'range(...)'");
        block(*nd.add(nt("Block")), kw);
    }

    // p28: ArgList -> Expr ArgTail | p29: eps ;  p30: ArgTail -> , Expr ArgTail | p31: eps
    void argList(ParseNode& nd) {
        if (kind() == TokenKind::RParen) {
            nd.production = P_ArgList_Eps;
            epsilon(nd);
            return;
        }
        nd.production = P_ArgList_Some;
        expr(*nd.add(nt("Expr")));
        ParseNode* tail = nd.add(nt("ArgTail"));
        while (kind() == TokenKind::Comma) {
            tail->production = P_ArgTail_More;
            accept(*tail, TokenKind::Comma, "','");
            expr(*tail->add(nt("Expr")));
            tail = tail->add(nt("ArgTail"));
        }
        tail->production = P_ArgTail_Eps;
        epsilon(*tail);
    }

    // ---------------------------------------------------------- expressions

    // p32: Expr -> AndExpr OrTail ; p33/p34: OrTail -> or AndExpr OrTail | eps
    void expr(ParseNode& nd) {
        DepthGuard guard(*this);
        nd.production = P_Expr;
        andExpr(*nd.add(nt("AndExpr")));
        ParseNode* tail = nd.add(nt("OrTail"));
        while (kind() == TokenKind::KwOr) {
            tail->production = P_OrTail_More;
            accept(*tail, TokenKind::KwOr, "'or'");
            andExpr(*tail->add(nt("AndExpr")));
            tail = tail->add(nt("OrTail"));
        }
        tail->production = P_OrTail_Eps;
        epsilon(*tail);
    }

    // p35: AndExpr -> NotExpr AndTail ; p36/p37
    void andExpr(ParseNode& nd) {
        nd.production = P_AndExpr;
        notExpr(*nd.add(nt("NotExpr")));
        ParseNode* tail = nd.add(nt("AndTail"));
        while (kind() == TokenKind::KwAnd) {
            tail->production = P_AndTail_More;
            accept(*tail, TokenKind::KwAnd, "'and'");
            notExpr(*tail->add(nt("NotExpr")));
            tail = tail->add(nt("AndTail"));
        }
        tail->production = P_AndTail_Eps;
        epsilon(*tail);
    }

    // p38: NotExpr -> not NotExpr | p39: NotExpr -> Comparison
    void notExpr(ParseNode& nd) {
        if (kind() == TokenKind::KwNot) {
            DepthGuard guard(*this);
            nd.production = P_Not_Not;
            accept(nd, TokenKind::KwNot, "'not'");
            notExpr(*nd.add(nt("NotExpr")));
            return;
        }
        nd.production = P_Not_Comparison;
        comparison(*nd.add(nt("Comparison")));
    }

    // p40: Comparison -> Sum CompTail ; p41/p42 ; p43-p48 CompOp
    void comparison(ParseNode& nd) {
        nd.production = P_Comparison;
        sum(*nd.add(nt("Sum")));
        ParseNode* tail = nd.add(nt("CompTail"));
        while (isCompOp(kind())) {
            tail->production = P_CompTail_More;
            ParseNode* op = tail->add(nt("CompOp"));
            switch (kind()) {
                case TokenKind::EqEq: op->production = P_CompOp_Eq; break;
                case TokenKind::NotEq: op->production = P_CompOp_Ne; break;
                case TokenKind::Lt: op->production = P_CompOp_Lt; break;
                case TokenKind::Gt: op->production = P_CompOp_Gt; break;
                case TokenKind::Le: op->production = P_CompOp_Le; break;
                default: op->production = P_CompOp_Ge; break;
            }
            accept(*op, kind(), "a comparison operator");
            sum(*tail->add(nt("Sum")));
            tail = tail->add(nt("CompTail"));
        }
        tail->production = P_CompTail_Eps;
        epsilon(*tail);
    }

    // p49: Sum -> Term SumTail ; p50/p51/p52
    void sum(ParseNode& nd) {
        nd.production = P_Sum;
        term(*nd.add(nt("Term")));
        ParseNode* tail = nd.add(nt("SumTail"));
        while (kind() == TokenKind::Plus || kind() == TokenKind::Minus) {
            const TokenKind k = kind();
            tail->production = k == TokenKind::Plus ? P_SumTail_Plus : P_SumTail_Minus;
            accept(*tail, k, "'+' or '-'");
            term(*tail->add(nt("Term")));
            tail = tail->add(nt("SumTail"));
        }
        tail->production = P_SumTail_Eps;
        epsilon(*tail);
    }

    // p53: Term -> Unary TermTail ; p54/p55 ; p56-p59 MulOp
    void term(ParseNode& nd) {
        nd.production = P_Term;
        unary(*nd.add(nt("Unary")));
        ParseNode* tail = nd.add(nt("TermTail"));
        while (isMulOp(kind())) {
            tail->production = P_TermTail_More;
            ParseNode* op = tail->add(nt("MulOp"));
            switch (kind()) {
                case TokenKind::Star: op->production = P_MulOp_Star; break;
                case TokenKind::Slash: op->production = P_MulOp_Slash; break;
                case TokenKind::DSlash: op->production = P_MulOp_DSlash; break;
                default: op->production = P_MulOp_Percent; break;
            }
            accept(*op, kind(), "'*', '/', '//' or '%'");
            unary(*tail->add(nt("Unary")));
            tail = tail->add(nt("TermTail"));
        }
        // The innermost tail checks that what follows can follow an expression.
        if (!canFollowExpr(kind())) {
            std::string hint;
            if (kind() == TokenKind::Assign) hint = " (use '==' to compare values)";
            if (kind() == TokenKind::Star) hint = " ('**' powers are not supported)";
            error(peek(), "expected an operator, ')', ':', ',' or end of line after the "
                          "expression but found " + describeToken(peek()) + hint);
        }
        tail->production = P_TermTail_Eps;
        epsilon(*tail);
    }

    // p60: Unary -> - Unary | p61: + Unary | p62: Primary
    void unary(ParseNode& nd) {
        if (kind() == TokenKind::Minus || kind() == TokenKind::Plus) {
            DepthGuard guard(*this);
            const TokenKind k = kind();
            nd.production = k == TokenKind::Minus ? P_Unary_Minus : P_Unary_Plus;
            accept(nd, k, "'-' or '+'");
            unary(*nd.add(nt("Unary")));
            return;
        }
        nd.production = P_Unary_Primary;
        primary(*nd.add(nt("Primary")));
    }

    // p63-p70
    void primary(ParseNode& nd) {
        switch (kind()) {
            case TokenKind::LParen: {
                nd.production = P_Primary_Group;
                const Token& open = accept(nd, TokenKind::LParen, "'('");
                expr(*nd.add(nt("Expr")));
                acceptClose(nd, open);
                return;
            }
            case TokenKind::Identifier: {
                nd.production = P_Primary_Id;
                accept(nd, TokenKind::Identifier, "an identifier");
                ParseNode& call = *nd.add(nt("CallOpt"));
                if (kind() == TokenKind::LParen) {  // p71: CallOpt -> ( ArgList )
                    call.production = P_CallOpt_Call;
                    const Token& open = accept(call, TokenKind::LParen, "'('");
                    argList(*call.add(nt("ArgList")));
                    acceptClose(call, open);
                } else {  // p72: CallOpt -> eps
                    call.production = P_CallOpt_Eps;
                    epsilon(call);
                }
                return;
            }
            case TokenKind::Integer:
                nd.production = P_Primary_Int;
                accept(nd, TokenKind::Integer, "an integer");
                return;
            case TokenKind::Double:
                nd.production = P_Primary_Double;
                accept(nd, TokenKind::Double, "a double");
                return;
            case TokenKind::Float:
                nd.production = P_Primary_Float;
                accept(nd, TokenKind::Float, "a float");
                return;
            case TokenKind::String:
                nd.production = P_Primary_String;
                accept(nd, TokenKind::String, "a string");
                return;
            case TokenKind::KwTrue:
                nd.production = P_Primary_True;
                accept(nd, TokenKind::KwTrue, "'True'");
                return;
            case TokenKind::KwFalse:
                nd.production = P_Primary_False;
                accept(nd, TokenKind::KwFalse, "'False'");
                return;
            default: {
                std::string hint;
                if (kind() == TokenKind::Star && pos_ > 0 && toks_[pos_ - 1].kind == TokenKind::Star)
                    hint = " ('**' powers are not supported)";
                error(peek(), "expected a value (identifier, number, string, True, False or '(') "
                              "but found " + describeToken(peek()) + hint);
            }
        }
    }
};

}  // namespace

ParseResult parseProgram(const std::vector<Token>& tokens) {
    ParseResult r;
    if (tokens.empty() || tokens.back().kind != TokenKind::EndOfInput) {
        r.error = Diagnostic{Phase::Syntax, 0, 0, "token stream does not end with EOF"};
        return r;
    }
    try {
        Parser p(tokens);
        r.root = p.parse();
        r.ok = true;
    } catch (const SyntaxError& e) {
        r.ok = false;
        r.error = e.diag;
    }
    return r;
}

}  // namespace minipy
