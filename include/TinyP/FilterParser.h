#ifndef _TINYP_FILTERPARSER_H_
#define _TINYP_FILTERPARSER_H_

#include "TinyP/Parser.h"
#include "TinyP/Expr.h"

namespace TinyP {
    /*
     * Class that parses a filter string into 'ExprOp' object.
     * 'is' has the following BNF syntax (terminals marked as "/.../"):
     * all -> or_expr
     * or_expr -> and_expr /|/ or_expr | and_expr
     * and_expr -> expr /&/ and_expr | expr
     * expr -> basic_expr | /(/ or_expr /)/
     * basic_expr -> value_expr relation value_expr
     * relation -> /=/ | /</ | />/ | /<=/ | />=/ | /<>/
     * value_expr -> const_expr | var
     * const_expr -> /literal/ | numeric_expr
     * numeric_expr -> /-/ /number/ | /+/ /number/ | /number/
     * var -> /id/
     */
    class FilterParser : public Parser
    {
    public:
        explicit FilterParser(std::istream& is);

        [[nodiscard]] Result<ExprOpPtr> parse();

    private:
        // See FormulaParser.h - discarding a production loses its error too.
        [[nodiscard]] Result<ExprOpPtr> orExpr();
        [[nodiscard]] Result<ExprOpPtr> andExpr();
        [[nodiscard]] Result<ExprOpPtr> expr();
        [[nodiscard]] Result<ExprOpPtr> basicExpr();
        [[nodiscard]] Result<ExprPtr> valueExpr();
        [[nodiscard]] Result<ExprConstPtr> constExpr();
        [[nodiscard]] Result<ExprConstPtr> numericExpr();
    };
}

#endif
