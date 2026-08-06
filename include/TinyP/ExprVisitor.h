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

        // Copying a visitor through this base would slice it.  Declaring the
        // destructor already suppresses the implicit moves; the implicit copies
        // are still generated, so they have to be deleted explicitly.  Without
        // this, whether a given visitor can be sliced depends on whether its
        // members happen to be move-only - 'ExprEval' is safe only because
        // 'res_' holds a unique_ptr, which is not a decision anyone made.
        ExprVisitor(const ExprVisitor&) = delete;
        ExprVisitor& operator=(const ExprVisitor&) = delete;

        virtual void visitExprOp(const ExprOp&) = 0;
        virtual void visitExprConst(const ExprConst&) = 0;
        virtual void visitExprVar(const ExprVar&) = 0;
        virtual void visitExprNot(const ExprNot&) = 0;
    };
}

#endif
