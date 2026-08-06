#include "TinyP/FilterParser.h"

namespace TinyP {
    FilterParser::FilterParser(std::istream& is)
    : Parser(is) {}

    Result<ExprOpPtr> FilterParser::parse()
    {
        if (auto ok = init(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        auto res = orExpr();
        if (!res) {
            return std::unexpected(std::move(res.error()));
        }

        if (auto ok = match(Token::Eos); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        return res;
    }

    Result<ExprOpPtr> FilterParser::orExpr()
    {
        auto lhs = andExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while ((lookahead().type == Token::Op) && (lookahead().value == "|")) {
            if (auto ok = match(lookahead().type); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto rhs = andExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(*lhs), "|", std::move(*rhs));
        }

        return lhs;
    }

    Result<ExprOpPtr> FilterParser::andExpr()
    {
        auto lhs = expr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while ((lookahead().type == Token::Op) && (lookahead().value == "&")) {
            if (auto ok = match(lookahead().type); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto rhs = expr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(*lhs), "&", std::move(*rhs));
        }

        return lhs;
    }

    Result<ExprOpPtr> FilterParser::expr()
    {
        // As in FormulaParser::expr - '(' is the only way back into 'orExpr'.
        DepthGuard guard(*this);
        if (auto ok = guard.check(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        if (lookahead().type == Token::LeftBr) {
            if (auto ok = match(lookahead().type); !ok) {
                return std::unexpected(std::move(ok.error()));
            }

            auto ret = orExpr();
            if (!ret) {
                return std::unexpected(std::move(ret.error()));
            }

            if (auto ok = match(Token::RightBr); !ok) {
                return std::unexpected(std::move(ok.error()));
            }

            return ret;
        } else {
            return basicExpr();
        }
    }

    Result<ExprOpPtr> FilterParser::basicExpr()
    {
        auto lhs = valueExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        auto op = consume(Token::Op, {"=", "<", ">", "<=", ">=", "<>"});
        if (!op) {
            return std::unexpected(std::move(op.error()));
        }

        auto rhs = valueExpr();
        if (!rhs) {
            return std::unexpected(std::move(rhs.error()));
        }

        return std::make_unique<ExprOp>(std::move(*lhs), std::move(op->value), std::move(*rhs));
    }

    Result<ExprPtr> FilterParser::valueExpr()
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

    Result<ExprConstPtr> FilterParser::constExpr()
    {
        // Unlike the formula grammar, a number here may carry a sign.
        return (lookahead().type == Token::Literal) ? literalConst() : numericExpr();
    }

    Result<ExprConstPtr> FilterParser::numericExpr()
    {
        if (lookahead().type == Token::Number) {
            return numberConst();
        } else {
            auto sign = consume(Token::Op, {"-", "+"});
            if (!sign) {
                return std::unexpected(std::move(sign.error()));
            }
            auto number = consume(Token::Number);
            if (!number) {
                return std::unexpected(std::move(number.error()));
            }
            const bool isMinus = (sign->value == "-");
            auto text = (isMinus ? "-" : "") + std::move(number->value);
            auto value = parseNumber(text, sign->lineNumber, sign->columnNumber);
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            return std::make_unique<ExprConst>(std::move(text), *value, sign->lineNumber, sign->columnNumber);
        }
    }
}
