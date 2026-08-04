#include "TinyP/FormulaEval.h"
#include "TinyP/Error.h"
#include <cmath>
#include <cstddef>
#include <limits>
#include <sstream>

namespace {
    // Upper bound on a string repetition result. 'std::string::max_size()' is far
    // beyond what can actually be allocated, so guarding against it never fires
    // and the allocation throws instead of returning an error.
    constexpr std::size_t maxRepeatSize = 64u * 1024u * 1024u;

    TinyP::Error unsupportedOperation(const TinyP::ExprConstPtr& lhs, const std::string& op, const TinyP::ExprConstPtr& rhs,
        std::uint32_t lineNumber, std::uint32_t columnNumber)
    {
        std::ostringstream message;
        message << *lhs << " " << op << " " << *rhs << " - operation not supported";
        return TinyP::Error(message.str(), lineNumber, columnNumber);
    }

    [[nodiscard]] TinyP::Result<std::size_t> parseRepeatCount(double value, std::uint32_t lineNumber, std::uint32_t columnNumber)
    {
        if (!std::isfinite(value) || value < 0.0 || std::trunc(value) != value
            || value >= std::ldexp(1.0, std::numeric_limits<std::size_t>::digits)) {
            return std::unexpected(TinyP::Error("string repetition count must be a non-negative integer", lineNumber, columnNumber));
        }

        return static_cast<std::size_t>(value);
    }
}

namespace TinyP {
    FormulaEval::FormulaEval(Vars vars)
    : ExprEval(std::move(vars)) {}

    void FormulaEval::visitExprOp(const ExprOp& f)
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
        if (lhs->isNumeric() && rhs->isNumeric()) {
            const double left = lhs->number();
            const double right = rhs->number();
            double value = 0.0;
            if (op == "*") {
                value = left * right;
            } else if (op == "/") {
                value = left / right;
            } else if (op == "+") {
                value = left + right;
            } else if (op == "-") {
                value = left - right;
            } else {
                res_ = std::unexpected(Error("operator \"" + op + "\" not supported", f.lineNumber(), f.columnNumber()));
                return;
            }
            res_ = std::make_unique<ExprConst>(formatNumber(value), value, f.lineNumber(), f.columnNumber());
        } else if (op == "*" && !lhs->isNumeric() && rhs->isNumeric()) {
            auto count = parseRepeatCount(rhs->number(), f.lineNumber(), f.columnNumber());
            if (!count) {
                res_ = std::unexpected(count.error());
                return;
            }

            const auto& text = lhs->data();

            std::string value;
            if (!text.empty()) {
                if (count.value() > maxRepeatSize / text.size()) {
                    res_ = std::unexpected(Error("string repetition result is too large", f.lineNumber(), f.columnNumber()));
                    return;
                }
                value.reserve(text.size() * count.value());
                for (std::size_t i = 0; i < count.value(); ++i) {
                    value += text;
                }
            }
            res_ = std::make_unique<ExprConst>(ExprConst::String, std::move(value), f.lineNumber(), f.columnNumber());
        } else if (op == "+") {
            res_ = std::make_unique<ExprConst>(ExprConst::String, lhs->data() + rhs->data(), f.lineNumber(), f.columnNumber());
        } else {
            res_ = std::unexpected(unsupportedOperation(lhs, op, rhs, f.lineNumber(), f.columnNumber()));
        }
    }
}
