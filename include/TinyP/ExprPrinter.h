#ifndef _TINYP_EXPRPRINTER_H_
#define _TINYP_EXPRPRINTER_H_

#include "TinyP/ExprVisitor.h"
#include <ostream>

namespace TinyP {
    class ExprPrinter : public ExprVisitor
    {
    public:
        explicit ExprPrinter(std::ostream& os);

        void visitExprOp(const ExprOp& f) override;
        void visitExprConst(const ExprConst& f) override;
        void visitExprVar(const ExprVar& f) override;
        void visitExprNot(const ExprNot& f) override;

    private:
        std::ostream& os_;
    };
}

#endif
