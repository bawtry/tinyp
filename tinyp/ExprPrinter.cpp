#include "TinyP/ExprPrinter.h"
#include "TinyP/Expr.h"

namespace TinyP {
    ExprPrinter::ExprPrinter(std::ostream& os)
    : os_(os) {}

    // Single characters go out as char rather than as string literals: the
    // const char* overload reaches __ostream_insert via strlen, the char one
    // does not.  Same output, one less pass over each separator.
    void ExprPrinter::visitExprOp(const ExprOp& f)
    {
        os_ << '(';
        f.lhs()->accept(*this);
        os_ << ' ' << f.op() << ' ';
        f.rhs()->accept(*this);
        os_ << ')';
    }

    void ExprPrinter::visitExprConst(const ExprConst& f)
    {
        if (f.isNumeric()) {
            os_ << f.data();
        } else {
            os_ << '"' << f.data() << '"';
        }
    }

    void ExprPrinter::visitExprVar(const ExprVar& f)
    {
        os_ << f.name();
    }

    void ExprPrinter::visitExprNot(const ExprNot& f)
    {
        os_ << "(NOT ";
        f.operand()->accept(*this);
        os_ << ')';
    }
}
