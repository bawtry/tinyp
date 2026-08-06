#ifndef _TINYP_EXPREVAL_H_
#define _TINYP_EXPREVAL_H_

#include "TinyP/ExprVisitor.h"
#include "TinyP/Expr.h"
#include "TinyP/Error.h"
#include <string>
#include <unordered_map>
#include <utility>

namespace TinyP {
    class ExprEval : public ExprVisitor
    {
    public:
        // A bound variable.  'number' is parsed once here rather than on every
        // occurrence during evaluation, which is what the previous string-only
        // representation forced.  It is meaningful only when 'isNumeric'.
        struct Var
        {
            std::string text;
            double number = 0.0;
            bool isNumeric = false;
        };

        using Vars = std::unordered_map<std::string, Var>;

        explicit ExprEval(Vars vars);

        inline const Result<ExprConstPtr>& res() const { return res_; }

        // Re-binding without rebuilding the evaluator: parse a tree once, then
        // evaluate it against many sets of variables.
        inline const Vars& vars() const { return vars_; }
        inline void setVars(Vars vars) { vars_ = std::move(vars); }

        void visitExprConst(const ExprConst& f) override;
        void visitExprVar(const ExprVar& f) override;
        void visitExprNot(const ExprNot& f) override;

    protected:
        Result<ExprConstPtr> res_;

    private:
        Vars vars_;
    };
}

#endif
