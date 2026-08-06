#include "TinyP/FilterParser.h"

namespace TinyP {
    FilterParser::FilterParser(std::istream& is)
    : Parser(is) {}

    Result<ExprOpPtr> FilterParser::parse()
    {
        if (auto err = init()) {
            return std::unexpected(std::move(err));
        }

        auto res = orExpr();
        if (!res) {
            return std::unexpected(std::move(res.error()));
        }

        if (auto err = match(Token::Eos)) {
            return std::unexpected(std::move(err));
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
            if (auto err = match(lookahead().type)) {
                return std::unexpected(std::move(err));
            }
            auto rhs = andExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), "|", std::move(rhs.value()));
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
            if (auto err = match(lookahead().type)) {
                return std::unexpected(std::move(err));
            }
            auto rhs = expr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), "&", std::move(rhs.value()));
        }

        return lhs;
    }

    Result<ExprOpPtr> FilterParser::expr()
    {
        // As in FormulaParser::expr - '(' is the only way back into 'orExpr'.
        DepthGuard guard(*this);
        if (auto err = guard.check()) {
            return std::unexpected(std::move(err));
        }

        if (lookahead().type == Token::LeftBr) {
            if (auto err = match(lookahead().type)) {
                return std::unexpected(std::move(err));
            }

            auto ret = orExpr();
            if (!ret) {
                return std::unexpected(std::move(ret.error()));
            }

            if (auto err = match(Token::RightBr)) {
                return std::unexpected(std::move(err));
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

        return std::make_unique<ExprOp>(std::move(lhs.value()), std::move(op.value().value), std::move(rhs.value()));
    }

    Result<ExprPtr> FilterParser::valueExpr()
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

    Result<ExprConstPtr> FilterParser::constExpr()
    {
        if (lookahead().type == Token::Literal) {
            auto tmp = consume(Token::Literal);
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            return std::make_unique<ExprConst>(ExprConst::String, std::move(tmp.value().value), tmp.value().lineNumber, tmp.value().columnNumber);
        } else {
            return numericExpr();
        }
    }

    Result<ExprConstPtr> FilterParser::numericExpr()
    {
        if (lookahead().type == Token::Number) {
            auto tmp = consume(Token::Number);
            if (!tmp) {
                return std::unexpected(std::move(tmp.error()));
            }
            auto number = parseNumber(tmp.value().value, tmp.value().lineNumber, tmp.value().columnNumber);
            if (!number) {
                return std::unexpected(std::move(number.error()));
            }
            return std::make_unique<ExprConst>(std::move(tmp.value().value), number.value(), tmp.value().lineNumber, tmp.value().columnNumber);
        } else {
            auto sign = consume(Token::Op, {"-", "+"});
            if (!sign) {
                return std::unexpected(std::move(sign.error()));
            }
            auto number = consume(Token::Number);
            if (!number) {
                return std::unexpected(std::move(number.error()));
            }
            const bool isMinus = (sign.value().value == "-");
            auto text = (isMinus ? "-" : "") + std::move(number.value().value);
            auto value = parseNumber(text, sign.value().lineNumber, sign.value().columnNumber);
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            return std::make_unique<ExprConst>(std::move(text), value.value(), sign.value().lineNumber, sign.value().columnNumber);
        }
    }
}
