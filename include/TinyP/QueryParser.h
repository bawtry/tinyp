#ifndef _TINYP_QUERYPARSER_H_
#define _TINYP_QUERYPARSER_H_

#include "TinyP/Parser.h"
#include "TinyP/Lexer.h"
#include "TinyP/Expr.h"

namespace TinyP {
    /*
     * Class that parses a full-text search query (bawtftr/ModernAsciiIndex QUERY.md
     * dialect) into an 'Expr' tree. Keywords are case-insensitive.
     * 'is' has the following BNF syntax (terminals marked as "/.../"):
     * query -> or_expr
     * or_expr -> and_expr /OR/ or_expr | and_expr
     * and_expr -> prox_expr /AND/ and_expr | prox_expr and_expr | prox_expr
     * prox_expr -> not_expr prox_op prox_expr | not_expr
     * prox_op -> /W\/n/ | /P\/n/ | /P/ | alias | alias\/n
     * alias -> /followed/ | /followed_by/ | /followed-by/ | /followedby/ | /ordered/
     * not_expr -> /NOT/ not_expr | primary
     * primary -> /(/ or_expr /)/ | phrase | predicate | term
     * phrase -> /literal/
     * predicate -> date_field date_op date | date_field /:/ date | date_field /:/ date /:/ date
     *            | name_field name_op pattern | name_field /:/ pattern
     *            | num_op /number/ | /number/ /:/ /number/
     * date_field -> /date/ | /fdate/ | /modified/ | /mtime/ | /time/
     * name_field -> /fname/ | /filename/ | /file/ | /name/ | /path/ | /filepath/
     * date_op -> num_op
     * name_op -> /=/ | /<>/
     * num_op -> /=/ | /<>/ | /</ | /<=/ | />/ | />=/
     * term -> /id/ | /number/
     *
     * Notes:
     * - adjacent prox_exprs imply AND; ops are normalized to upper case in the tree
     * - terms become 'ExprVar' (wildcards stay in the name); phrases, dates, numbers
     *   and filename patterns become 'ExprConst'
     * - ranges desugar: "x:a:b" and "a:b" -> (x >= a AND x <= b); "x:v" -> (x = v);
     *   bare numeric predicates compare the implicit field "number"
     * - a field or alias word outside operator position is an ordinary term
     */
    class QueryParser : public Parser
    {
    public:
        explicit QueryParser(std::istream& is);

        [[nodiscard]] Result<ExprPtr> parse();

    private:
        // See FormulaParser.h - discarding a production loses its error too.
        [[nodiscard]] Result<ExprPtr> orExpr();
        [[nodiscard]] Result<ExprPtr> andExpr();
        [[nodiscard]] Result<ExprPtr> proxExpr();
        [[nodiscard]] Result<ExprPtr> notExpr();
        [[nodiscard]] Result<ExprPtr> primary();
        [[nodiscard]] Result<ExprPtr> numericPredicate();
        [[nodiscard]] Result<ExprPtr> numericTermOrRange();
        [[nodiscard]] Result<ExprPtr> termOrFieldPredicate();
        [[nodiscard]] Result<ExprPtr> datePredicate(const Token& field);
        [[nodiscard]] Result<ExprPtr> namePredicate(const Token& field);
        [[nodiscard]] Result<ExprConstPtr> dateValue();
        [[nodiscard]] Result<ExprConstPtr> nameValue();
        [[nodiscard]] Result<ExprConstPtr> numberValue();

        [[nodiscard]] bool startsOperand() const;
    };
}

#endif
