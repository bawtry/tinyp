#include "TinyP/FilterEval.h"
#include "TinyP/Error.h"
#include <compare>

namespace {
    // Reads the number rather than comparing the spelling against "0".  The
    // grammar only ever feeds '&' and '|' the results of comparisons, which
    // carry both forms, so this is equivalent for every reachable input - but it
    // no longer depends on how a double happens to render: -0.0 formats as "-0",
    // which a string comparison would read as true.
    bool isTrue(const TinyP::ExprConst& value)
    {
        return value.isNumeric() ? (value.number() != 0.0) : !value.data().empty();
    }
}

namespace TinyP {
    FilterEval::FilterEval(Vars vars)
    : ExprEval(std::move(vars)) {}

    void FilterEval::visitExprOp(const ExprOp& f)
    {
        f.lhs()->accept(*this);
        if (!res_) {
            return;
        }
        const auto lhs = std::move(*res_);

        f.rhs()->accept(*this);
        if (!res_) {
            return;
        }
        const auto rhs = std::move(*res_);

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
            result = isTrue(*lhs) && isTrue(*rhs);
        } else if (op == "|") {
            result = isTrue(*lhs) || isTrue(*rhs);
        } else {
            res_ = std::unexpected(Error("operator \"" + op + "\" not supported", f.lineNumber(), f.columnNumber()));
            return;
        }

        res_ = std::make_unique<ExprConst>(result ? "1" : "0", result ? 1.0 : 0.0, f.lineNumber(), f.columnNumber());
    }
}
