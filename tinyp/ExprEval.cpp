#include "TinyP/ExprEval.h"

namespace TinyP {
    ExprEval::ExprEval(Vars vars)
    : vars_(std::move(vars)) {}

    void ExprEval::visitExprConst(const ExprConst& f)
    {
        if (f.isNumeric()) {
            res_ = std::make_unique<ExprConst>(f.data(), f.number(), f.lineNumber(), f.columnNumber());
        } else {
            res_ = std::make_unique<ExprConst>(ExprConst::String, f.data(), f.lineNumber(), f.columnNumber());
        }
    }

    // Formula and filter grammars never produce ExprNot; reaching this means the
    // wrong evaluator was applied to a query tree.
    void ExprEval::visitExprNot(const ExprNot& f)
    {
        res_ = std::unexpected(Error("operator NOT cannot be evaluated (search queries are parse-only)", f.lineNumber(), f.columnNumber()));
    }

    void ExprEval::visitExprVar(const ExprVar& f)
    {
        auto it = vars_.find(f.name());
        if (it == vars_.end()) {
            res_ = std::unexpected(Error("variable \"" + f.name() + "\" not defined", f.lineNumber(), f.columnNumber()));
        } else if (it->second.second) {
            auto number = parseNumber(it->second.first, f.lineNumber(), f.columnNumber());
            if (!number) {
                res_ = std::unexpected(number.error());
            } else {
                res_ = std::make_unique<ExprConst>(it->second.first, number.value(), f.lineNumber(), f.columnNumber());
            }
        } else {
            res_ = std::make_unique<ExprConst>(ExprConst::String, it->second.first, f.lineNumber(), f.columnNumber());
        }
    }
}
