#ifndef _TINYP_EXPRVISITOR_H_
#define _TINYP_EXPRVISITOR_H_

#include <memory>

namespace TinyP {
    class Expr;
    class ExprConst;
    class ExprVar;
    class ExprOp;
    class ExprNot;

    using ExprPtr = std::unique_ptr<Expr>;
    using ExprConstPtr = std::unique_ptr<ExprConst>;
    using ExprVarPtr = std::unique_ptr<ExprVar>;
    using ExprOpPtr = std::unique_ptr<ExprOp>;
    using ExprNotPtr = std::unique_ptr<ExprNot>;

    class ExprVisitor
    {
    public:
        ExprVisitor() = default;
        virtual ~ExprVisitor() = default;

        virtual void visitExprOp(const ExprOp&) = 0;
        virtual void visitExprConst(const ExprConst&) = 0;
        virtual void visitExprVar(const ExprVar&) = 0;
        virtual void visitExprNot(const ExprNot&) = 0;
    };
}

#endif
