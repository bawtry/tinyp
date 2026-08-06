#include "TinyP/FormulaParser.h"

namespace TinyP {
    FormulaParser::FormulaParser(std::istream& is)
    : Parser(is) {}

    Result<ExprPtr> FormulaParser::parse()
    {
        if (auto err = init()) {
            return std::unexpected(std::move(err));
        }

        auto res = plusMinusExpr();
        if (!res) {
            return std::unexpected(std::move(res.error()));
        }

        if (auto err = match(Token::Eos)) {
            return std::unexpected(std::move(err));
        }

        return res;
    }

    Result<ExprPtr> FormulaParser::plusMinusExpr()
    {
        auto lhs = multDivExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while ((lookahead().type == Token::Op) && ((lookahead().value == "+") || (lookahead().value == "-"))) {
            auto op = consume(Token::Op);
            if (!op) {
                return std::unexpected(std::move(op.error()));
            }
            auto rhs = multDivExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), std::move(op.value().value), std::move(rhs.value()));
        }

        return lhs;
    }

    Result<ExprPtr> FormulaParser::multDivExpr()
    {
        auto lhs = signedExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while ((lookahead().type == Token::Op) && ((lookahead().value == "*") || (lookahead().value == "/"))) {
            auto op = consume(Token::Op);
            if (!op) {
                return std::unexpected(std::move(op.error()));
            }
            auto rhs = signedExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), std::move(op.value().value), std::move(rhs.value()));
        }

        return lhs;
    }

    Result<ExprPtr> FormulaParser::signedExpr()
    {
        if ((lookahead().type == Token::Op) && ((lookahead().value == "+") || (lookahead().value == "-"))) {
            auto op = consume(Token::Op);
            if (!op) {
                return std::unexpected(std::move(op.error()));
            }
            auto rhs = expr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            ExprPtr zero = std::make_unique<ExprConst>("0", 0.0, op.value().lineNumber, op.value().columnNumber);
            return std::make_unique<ExprOp>(std::move(zero), std::move(op.value().value), std::move(rhs.value()));
        } else {
            return expr();
        }
    }

    Result<ExprPtr> FormulaParser::expr()
    {
        // The only production that re-enters the grammar: '(' sends us back to
        // 'plusMinusExpr'.  Guarding here bounds nesting depth for the whole
        // formula grammar.
        DepthGuard guard(*this);
        if (auto err = guard.check()) {
            return std::unexpected(std::move(err));
        }

        if (lookahead().type == Token::LeftBr) {
            if (auto err = match(lookahead().type)) {
                return std::unexpected(std::move(err));
            }

            auto ret = plusMinusExpr();
            if (!ret) {
                return std::unexpected(std::move(ret.error()));
            }

            if (auto err = match(Token::RightBr)) {
                return std::unexpected(std::move(err));
            }

            return ret;
        } else {
            return valueExpr();
        }
    }

    Result<ExprPtr> FormulaParser::valueExpr()
    {
        ExprPtr ret;
        if (lookahead().type == Token::Id) {
            auto tmp = consume(Token::Id);
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            ret = std::make_unique<ExprVar>(std::move(tmp.value().value), tmp.value().lineNumber, tmp.value().columnNumber);
        } else {
            auto tmp = constExpr();
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            ret = std::move(tmp.value());
        }
        return ret;
    }

    Result<ExprConstPtr> FormulaParser::constExpr()
    {
        if (lookahead().type == Token::Literal) {
            auto tmp = consume(Token::Literal);
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            return std::make_unique<ExprConst>(ExprConst::String, std::move(tmp.value().value), tmp.value().lineNumber, tmp.value().columnNumber);
        } else {
            auto tmp = consume(Token::Number);
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            auto number = parseNumber(tmp.value().value, tmp.value().lineNumber, tmp.value().columnNumber);
            if (!number) {
                return std::unexpected(std::move(number.error()));
            }
            return std::make_unique<ExprConst>(std::move(tmp.value().value), number.value(), tmp.value().lineNumber, tmp.value().columnNumber);
        }
    }
}
