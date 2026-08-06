#include "TinyP/FormulaParser.h"

namespace TinyP {
    FormulaParser::FormulaParser(std::istream& is)
    : Parser(is) {}

    Result<ExprPtr> FormulaParser::parse()
    {
        if (auto ok = init(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        auto res = plusMinusExpr();
        if (!res) {
            return std::unexpected(std::move(res.error()));
        }

        if (auto ok = match(Token::Eos); !ok) {
            return std::unexpected(std::move(ok.error()));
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
            lhs = std::make_unique<ExprOp>(std::move(*lhs), std::move(op->value), std::move(*rhs));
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
            lhs = std::make_unique<ExprOp>(std::move(*lhs), std::move(op->value), std::move(*rhs));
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
            ExprPtr zero = std::make_unique<ExprConst>("0", 0.0, op->lineNumber, op->columnNumber);
            return std::make_unique<ExprOp>(std::move(zero), std::move(op->value), std::move(*rhs));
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
        if (auto ok = guard.check(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        if (lookahead().type == Token::LeftBr) {
            if (auto ok = match(lookahead().type); !ok) {
                return std::unexpected(std::move(ok.error()));
            }

            auto ret = plusMinusExpr();
            if (!ret) {
                return std::unexpected(std::move(ret.error()));
            }

            if (auto ok = match(Token::RightBr); !ok) {
                return std::unexpected(std::move(ok.error()));
            }

            return ret;
        } else {
            return valueExpr();
        }
    }

    Result<ExprPtr> FormulaParser::valueExpr()
    {
        if (lookahead().type == Token::Id) {
            auto var = varExpr();
            if (!var) {
                return std::unexpected(std::move(var.error()));
            }
            return std::move(*var);
        }

        auto tmp = constExpr();
        if (!tmp) {
            return std::unexpected(std::move(tmp.error()));
        }
        return std::move(*tmp);
    }

    Result<ExprConstPtr> FormulaParser::constExpr()
    {
        return (lookahead().type == Token::Literal) ? literalConst() : numberConst();
    }
}
