#include "TinyP/QueryParser.h"
#include "TinyP/QueryLexer.h"
#include <algorithm>
#include <array>
#include <optional>
#include <ranges>

namespace {
    using TinyP::Result;

    constexpr char lowerChar(char ch)
    {
        return ((ch >= 'A') && (ch <= 'Z')) ? static_cast<char>(ch - 'A' + 'a') : ch;
    }

    std::string toLower(std::string_view text)
    {
        return text | std::views::transform(lowerChar) | std::ranges::to<std::string>();
    }

    // 'lower' must already be lower-case.
    constexpr bool equalsLower(std::string_view text, std::string_view lower)
    {
        return std::ranges::equal(text, lower, {}, lowerChar);
    }

    bool isKeyword(const TinyP::Token& t, std::string_view kw)
    {
        return (t.type == TinyP::Token::Id) && equalsLower(t.value, kw);
    }

    bool isOpValue(const TinyP::Token& t, std::string_view value)
    {
        return (t.type == TinyP::Token::Op) && (t.value == value);
    }

    constexpr std::initializer_list<std::string_view> relOps = {"=", "<", ">", "<=", ">=", "<>"};

    bool isRelOp(const TinyP::Token& t)
    {
        return (t.type == TinyP::Token::Op) && std::ranges::contains(relOps, t.value);
    }

    constexpr bool allDigits(std::string_view text)
    {
        return !text.empty() && std::ranges::all_of(text, [](char ch) { return (ch >= '0') && (ch <= '9'); });
    }

    // "2024-01-15"
    constexpr bool isDateText(std::string_view text)
    {
        return (text.size() == 10) && (text[4] == '-') && (text[7] == '-')
            && allDigits(text.substr(0, 4)) && allDigits(text.substr(5, 2)) && allDigits(text.substr(8, 2));
    }

    enum class FieldKind
    {
        None,
        Date,
        Name
    };

    FieldKind fieldKind(std::string_view value)
    {
        if (equalsLower(value, "date") || equalsLower(value, "fdate") || equalsLower(value, "modified")
            || equalsLower(value, "mtime") || equalsLower(value, "time")) {
            return FieldKind::Date;
        }
        if (equalsLower(value, "fname") || equalsLower(value, "filename") || equalsLower(value, "file")
            || equalsLower(value, "name") || equalsLower(value, "path") || equalsLower(value, "filepath")) {
            return FieldKind::Name;
        }
        return FieldKind::None;
    }

    struct ProxOp
    {
        std::string op;
        // A bare alias word ("p", "followed", ...) falls back to an ordinary term
        // when nothing follows it; "W/3"-style forms with a distance do not.
        bool bareWord;
    };

    std::optional<ProxOp> proxOp(const TinyP::Token& t)
    {
        if (t.type != TinyP::Token::Id) {
            return std::nullopt;
        }

        const auto lower = toLower(t.value);

        if (lower.starts_with("w/") && allDigits(std::string_view(lower).substr(2))) {
            return ProxOp{std::string("W/").append(lower, 2), false};
        }

        // All of these mean "P"; longer aliases first so "followed_by/3" is not
        // matched as "followed".
        static constexpr std::array<std::string_view, 6> aliases = {
            "followed_by", "followed-by", "followedby", "followed", "ordered", "p"
        };
        for (const auto alias : aliases) {
            if (lower == alias) {
                return ProxOp{"P", true};
            }
            if (lower.starts_with(alias) && (lower[alias.size()] == '/')
                && allDigits(std::string_view(lower).substr(alias.size() + 1))) {
                return ProxOp{std::string("P/").append(lower, alias.size() + 1), false};
            }
        }

        return std::nullopt;
    }

    TinyP::ExprVarPtr makeVar(const TinyP::Token& t)
    {
        return std::make_unique<TinyP::ExprVar>(t.value, t.lineNumber, t.columnNumber);
    }

    Result<TinyP::ExprConstPtr> numberConst(TinyP::Token t)
    {
        auto number = TinyP::parseNumber(t.value, t.lineNumber, t.columnNumber);
        if (!number) {
            return std::unexpected(std::move(number.error()));
        }
        return std::make_unique<TinyP::ExprConst>(std::move(t.value), number.value(), t.lineNumber, t.columnNumber);
    }

    // low:high -> (x >= low AND x <= high)
    TinyP::ExprPtr rangeExpr(const std::string& name, std::uint32_t lineNumber, std::uint32_t columnNumber,
        TinyP::ExprConstPtr low, TinyP::ExprConstPtr high)
    {
        auto lowCmp = std::make_unique<TinyP::ExprOp>(
            std::make_unique<TinyP::ExprVar>(name, lineNumber, columnNumber), ">=", std::move(low));
        auto highCmp = std::make_unique<TinyP::ExprOp>(
            std::make_unique<TinyP::ExprVar>(name, lineNumber, columnNumber), "<=", std::move(high));
        return std::make_unique<TinyP::ExprOp>(std::move(lowCmp), "AND", std::move(highCmp));
    }
}

namespace TinyP {
    QueryParser::QueryParser(std::istream& is)
    : Parser(std::make_unique<QueryLexer>(is)) {}

    Result<ExprPtr> QueryParser::parse()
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

    Result<ExprPtr> QueryParser::orExpr()
    {
        auto lhs = andExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while (isKeyword(lookahead(), "or")) {
            if (auto err = match(Token::Id)) {
                return std::unexpected(std::move(err));
            }
            auto rhs = andExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), "OR", std::move(rhs.value()));
        }

        return lhs;
    }

    Result<ExprPtr> QueryParser::andExpr()
    {
        auto lhs = proxExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while (true) {
            if (isKeyword(lookahead(), "and")) {
                if (auto err = match(Token::Id)) {
                    return std::unexpected(std::move(err));
                }
            } else if (!startsOperand()) {
                break;
            }
            auto rhs = proxExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(lhs.value()), "AND", std::move(rhs.value()));
        }

        return lhs;
    }

    Result<ExprPtr> QueryParser::proxExpr()
    {
        auto lhs = notExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while (true) {
            auto op = proxOp(lookahead());
            if (!op) {
                break;
            }
            auto opTok = consume(Token::Id);
            if (!opTok) {
                return std::unexpected(std::move(opTok.error()));
            }
            if (startsOperand()) {
                auto rhs = notExpr();
                if (!rhs) {
                    return std::unexpected(std::move(rhs.error()));
                }
                lhs = std::make_unique<ExprOp>(std::move(lhs.value()), std::move(op->op), std::move(rhs.value()));
            } else if (op->bareWord) {
                // Alias word without a right operand is an ordinary term, joined
                // by the implicit AND: "press p" searches for "press" and "p".
                lhs = std::make_unique<ExprOp>(std::move(lhs.value()), "AND", makeVar(opTok.value()));
            } else {
                return std::unexpected(Error("expected search expression after \"" + opTok.value().value + "\"",
                                             lookahead().lineNumber, lookahead().columnNumber));
            }
        }

        return lhs;
    }

    Result<ExprPtr> QueryParser::notExpr()
    {
        // 'NOT NOT NOT ...' recurses one level per keyword.
        DepthGuard guard(*this);
        if (auto err = guard.check()) {
            return std::unexpected(std::move(err));
        }

        if (isKeyword(lookahead(), "not")) {
            auto tok = consume(Token::Id);
            if (!tok) {
                return std::unexpected(std::move(tok.error()));
            }
            auto operand = notExpr();
            if (!operand) {
                return std::unexpected(std::move(operand.error()));
            }
            return std::make_unique<ExprNot>(std::move(operand.value()), tok.value().lineNumber, tok.value().columnNumber);
        }
        return primary();
    }

    Result<ExprPtr> QueryParser::primary()
    {
        // '(' sends us back to 'orExpr'.
        DepthGuard guard(*this);
        if (auto err = guard.check()) {
            return std::unexpected(std::move(err));
        }

        switch (lookahead().type) {
        case Token::LeftBr: {
            if (auto err = match(Token::LeftBr)) {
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
        }
        case Token::Literal: {
            auto tok = consume(Token::Literal);
            if (!tok) {
                return std::unexpected(std::move(tok.error()));
            }
            return std::make_unique<ExprConst>(ExprConst::String, std::move(tok.value().value), tok.value().lineNumber, tok.value().columnNumber);
        }
        case Token::Op: return numericPredicate();
        case Token::Number: return numericTermOrRange();
        case Token::Id:
            // 'AND'/'OR' are operators, never operands. Reaching here means a
            // malformed query such as "a AND AND b"; without this they would
            // parse as ordinary terms spelled "AND"/"OR". Alias words like "p"
            // and "followed" do fall back to terms - see 'proxExpr'.
            if (isKeyword(lookahead(), "and") || isKeyword(lookahead(), "or")) {
                return std::unexpected(expectedError("term, phrase, predicate or \"(\""));
            }
            return termOrFieldPredicate();
        default: return std::unexpected(expectedError("term, phrase, predicate or \"(\""));
        }
    }

    Result<ExprPtr> QueryParser::numericPredicate()
    {
        auto op = consume(Token::Op, relOps);
        if (!op) {
            return std::unexpected(std::move(op.error()));
        }
        auto value = numberValue();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        auto var = std::make_unique<ExprVar>("number", op.value().lineNumber, op.value().columnNumber);
        return std::make_unique<ExprOp>(std::move(var), std::move(op.value().value), std::move(value.value()));
    }

    Result<ExprPtr> QueryParser::numericTermOrRange()
    {
        auto tok = consume(Token::Number);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }

        const auto lineNumber = tok.value().lineNumber;
        const auto columnNumber = tok.value().columnNumber;

        if (isOpValue(lookahead(), ":")) {
            if (auto err = match(Token::Op)) {
                return std::unexpected(std::move(err));
            }
            auto low = numberConst(std::move(tok.value()));
            if (!low) {
                return std::unexpected(std::move(low.error()));
            }
            auto high = numberValue();
            if (!high) {
                return std::unexpected(std::move(high.error()));
            }
            return rangeExpr("number", lineNumber, columnNumber, std::move(low.value()), std::move(high.value()));
        }

        // A plain number is an ordinary search term.
        return makeVar(tok.value());
    }

    Result<ExprPtr> QueryParser::termOrFieldPredicate()
    {
        auto tok = consume(Token::Id);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }

        if (isRelOp(lookahead()) || isOpValue(lookahead(), ":")) {
            switch (fieldKind(tok.value().value)) {
            case FieldKind::Date: return datePredicate(tok.value());
            case FieldKind::Name: return namePredicate(tok.value());
            case FieldKind::None: break;
            }
        }

        // An ordinary term; wildcards, if any, stay in the name.
        return makeVar(tok.value());
    }

    Result<ExprPtr> QueryParser::datePredicate(const Token& field)
    {
        if (isOpValue(lookahead(), ":")) {
            if (auto err = match(Token::Op)) {
                return std::unexpected(std::move(err));
            }
            auto low = dateValue();
            if (!low) {
                return std::unexpected(std::move(low.error()));
            }
            if (!isOpValue(lookahead(), ":")) {
                return std::make_unique<ExprOp>(makeVar(field), "=", std::move(low.value()));
            }
            if (auto err = match(Token::Op)) {
                return std::unexpected(std::move(err));
            }
            auto high = dateValue();
            if (!high) {
                return std::unexpected(std::move(high.error()));
            }
            return rangeExpr(field.value, field.lineNumber, field.columnNumber, std::move(low.value()), std::move(high.value()));
        }

        auto op = consume(Token::Op, relOps);
        if (!op) {
            return std::unexpected(std::move(op.error()));
        }
        auto value = dateValue();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        return std::make_unique<ExprOp>(makeVar(field), std::move(op.value().value), std::move(value.value()));
    }

    Result<ExprPtr> QueryParser::namePredicate(const Token& field)
    {
        if (isOpValue(lookahead(), ":")) {
            if (auto err = match(Token::Op)) {
                return std::unexpected(std::move(err));
            }
            auto value = nameValue();
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            return std::make_unique<ExprOp>(makeVar(field), "=", std::move(value.value()));
        }

        // Filename predicates do not support ordering comparisons.
        auto op = consume(Token::Op, {"=", "<>"});
        if (!op) {
            return std::unexpected(std::move(op.error()));
        }
        auto value = nameValue();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        return std::make_unique<ExprOp>(makeVar(field), std::move(op.value().value), std::move(value.value()));
    }

    Result<ExprConstPtr> QueryParser::dateValue()
    {
        if ((lookahead().type != Token::Id) || !isDateText(lookahead().value)) {
            return std::unexpected(expectedError("date (YYYY-MM-DD)"));
        }
        auto tok = consume(Token::Id);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return std::make_unique<ExprConst>(ExprConst::String, std::move(tok.value().value), tok.value().lineNumber, tok.value().columnNumber);
    }

    Result<ExprConstPtr> QueryParser::nameValue()
    {
        if ((lookahead().type != Token::Id) && (lookahead().type != Token::Number)) {
            return std::unexpected(expectedError("filename pattern"));
        }
        auto tok = consume(lookahead().type);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return std::make_unique<ExprConst>(ExprConst::String, std::move(tok.value().value), tok.value().lineNumber, tok.value().columnNumber);
    }

    Result<ExprConstPtr> QueryParser::numberValue()
    {
        auto tok = consume(Token::Number);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return numberConst(std::move(tok.value()));
    }

    bool QueryParser::startsOperand() const
    {
        switch (lookahead().type) {
        case Token::LeftBr:
        case Token::Literal:
        case Token::Number: return true;
        case Token::Op: return isRelOp(lookahead());
        case Token::Id: return !isKeyword(lookahead(), "and") && !isKeyword(lookahead(), "or");
        default: return false;
        }
    }
}
