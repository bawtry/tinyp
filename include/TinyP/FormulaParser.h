#ifndef _TINYP_FORMULAPARSER_H_
#define _TINYP_FORMULAPARSER_H_

#include "TinyP/Parser.h"
#include "TinyP/Expr.h"

namespace TinyP {
    /*
     * Class that parses a formula string into 'Expr' object.
     * 'is' has the following BNF syntax (terminals marked as "/.../"):
     * all -> plus_minus_expr
     * plus_minus_expr -> plus_minus_expr /+,-/ plus_minus_expr | mult_div_expr
     * mult_div_expr -> signed_expr /x,// mult_div_expr | signed_expr
     * signed_expr -> /-/ /expr/ | /+/ /expr/ | /expr/
     * expr -> value_expr | /(/ plus_minus_expr /)/
     * value_expr -> const_expr | var
     * const_expr -> /literal/ | /number/
     * var -> /id/
     */
    class FormulaParser : public Parser
    {
    public:
        explicit FormulaParser(std::istream& is);

        [[nodiscard]] Result<ExprPtr> parse();

    private:
        // Every production carries both the subtree and its error in the return
        // value, so discarding one silently loses both.
        [[nodiscard]] Result<ExprPtr> plusMinusExpr();
        [[nodiscard]] Result<ExprPtr> multDivExpr();
        [[nodiscard]] Result<ExprPtr> signedExpr();
        [[nodiscard]] Result<ExprPtr> expr();
        [[nodiscard]] Result<ExprPtr> valueExpr();
        [[nodiscard]] Result<ExprConstPtr> constExpr();
    };
}

#endif
