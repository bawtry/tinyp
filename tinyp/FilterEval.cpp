#include "TinyP/FilterEval.h"
#include "TinyP/Error.h"
#include <compare>

namespace TinyP {
    FilterEval::FilterEval(Vars vars)
    : ExprEval(std::move(vars)) {}

    void FilterEval::visitExprOp(const ExprOp& f)
    {
        f.lhs()->accept(*this);
        if (!res_) {
            return;
        }
        const auto lhs = std::move(res_.value());

        f.rhs()->accept(*this);
        if (!res_) {
            return;
        }
        const auto rhs = std::move(res_.value());

        const auto& op = f.op();
        bool result = false;

        if (op == "=" || op == "<" || op == ">" || op == "<=" || op == ">=" || op == "<>") {
            // Mixed-type operands are unordered, like NaN: only "<>" holds.
            const std::partial_ordering cmp =
                (lhs->isNumeric() != rhs->isNumeric()) ? std::partial_ordering::unordered
                : lhs->isNumeric()                     ? (lhs->number() <=> rhs->number())
                                                       : std::partial_ordering(lhs->data() <=> rhs->data());
            if (op == "=") {
                result = cmp == 0;
            } else if (op == "<") {
                result = cmp < 0;
            } else if (op == ">") {
                result = cmp > 0;
            } else if (op == "<=") {
                result = cmp <= 0;
            } else if (op == ">=") {
                result = cmp >= 0;
            } else {
                result = cmp != 0;
            }
        } else if (op == "&") {
            result = lhs->data() != "0" && rhs->data() != "0";
        } else if (op == "|") {
            result = lhs->data() != "0" || rhs->data() != "0";
        } else {
            res_ = std::unexpected(Error("operator \"" + op + "\" not supported", f.lineNumber(), f.columnNumber()));
            return;
        }

        res_ = std::make_unique<ExprConst>(result ? "1" : "0", result ? 1.0 : 0.0, f.lineNumber(), f.columnNumber());
    }
}
