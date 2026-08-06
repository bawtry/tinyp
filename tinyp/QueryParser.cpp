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

    // The boolean operators are never operands, so two places have to ask this;
    // naming it means a third keyword only has to be added once.
    bool isAndOr(const TinyP::Token& t)
    {
        return isKeyword(t, "and") || isKeyword(t, "or");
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

    // "2024-01-15" - shape only; 2024-99-99 passes, range checking is the index's job.
    constexpr bool isDateText(std::string_view text)
    {
        constexpr std::size_t yearOffset = 0, yearLength = 4;
        constexpr std::size_t monthOffset = 5, monthLength = 2;
        constexpr std::size_t dayOffset = 8, dayLength = 2;
        constexpr std::size_t firstDash = yearLength;              // "2024-"
        constexpr std::size_t secondDash = monthOffset + monthLength; // "2024-01-"
        constexpr std::size_t dateLength = dayOffset + dayLength;

        return (text.size() == dateLength) && (text[firstDash] == '-') && (text[secondDash] == '-')
            && allDigits(text.substr(yearOffset, yearLength)) && allDigits(text.substr(monthOffset, monthLength))
            && allDigits(text.substr(dayOffset, dayLength));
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

        // Cheap first-character filter before the allocation below: 'proxOp' runs
        // on every Id token in the query, and almost none of them are operators.
        switch (lowerChar(t.value.empty() ? '\0' : t.value.front())) {
        case 'w':
        case 'f':
        case 'o':
        case 'p': break;
        default: return std::nullopt;
        }

        const auto lower = toLower(t.value);

        constexpr std::string_view withinPrefix = "w/";
        if (lower.starts_with(withinPrefix) && allDigits(std::string_view(lower).substr(withinPrefix.size()))) {
            return ProxOp{std::string("W/").append(lower, withinPrefix.size()), false};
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

    // By value: 'ExprVar' takes its name by value anyway, so callers holding a
    // dying token move into it rather than copying, and callers that still need
    // the token pass a copy explicitly.
    TinyP::ExprVarPtr makeVar(TinyP::Token t)
    {
        return std::make_unique<TinyP::ExprVar>(std::move(t.value), t.lineNumber, t.columnNumber);
    }

    // Converts an already-consumed token, unlike Parser::numberConst which consumes
    // one itself - the query grammar decides a token is a number after the fact.
    Result<TinyP::ExprConstPtr> numberConstFrom(TinyP::Token t)
    {
        auto number = TinyP::parseNumber(t.value, t.lineNumber, t.columnNumber);
        if (!number) {
            return std::unexpected(std::move(number.error()));
        }
        return std::make_unique<TinyP::ExprConst>(std::move(t.value), *number, t.lineNumber, t.columnNumber);
    }

    // low:high -> (x >= low AND x <= high)
    // 'name' is a view: it is copied into two ExprVar nodes either way, and taking
    // it by const std::string& made rangeExpr("number", ...) build a temporary
    // string purely to bind the parameter.
    TinyP::ExprPtr rangeExpr(std::string_view name, std::uint32_t lineNumber, std::uint32_t columnNumber,
        TinyP::ExprConstPtr low, TinyP::ExprConstPtr high)
    {
        auto lowCmp = std::make_unique<TinyP::ExprOp>(
            std::make_unique<TinyP::ExprVar>(std::string(name), lineNumber, columnNumber), ">=", std::move(low));
        auto highCmp = std::make_unique<TinyP::ExprOp>(
            std::make_unique<TinyP::ExprVar>(std::string(name), lineNumber, columnNumber), "<=", std::move(high));
        return std::make_unique<TinyP::ExprOp>(std::move(lowCmp), "AND", std::move(highCmp));
    }
}

namespace TinyP {
    QueryParser::QueryParser(std::istream& is)
    : Parser(std::make_unique<QueryLexer>(is)) {}

    Result<ExprPtr> QueryParser::parse()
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

    Result<ExprPtr> QueryParser::orExpr()
    {
        auto lhs = andExpr();
        if (!lhs) {
            return std::unexpected(std::move(lhs.error()));
        }

        while (isKeyword(lookahead(), "or")) {
            if (auto ok = match(Token::Id); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto rhs = andExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(*lhs), "OR", std::move(*rhs));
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
                if (auto ok = match(Token::Id); !ok) {
                    return std::unexpected(std::move(ok.error()));
                }
            } else if (!startsOperand()) {
                break;
            }
            auto rhs = proxExpr();
            if (!rhs) {
                return std::unexpected(std::move(rhs.error()));
            }
            lhs = std::make_unique<ExprOp>(std::move(*lhs), "AND", std::move(*rhs));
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
                lhs = std::make_unique<ExprOp>(std::move(*lhs), std::move(op->op), std::move(*rhs));
            } else if (op->bareWord) {
                // Alias word without a right operand is an ordinary term, joined
                // by the implicit AND: "press p" searches for "press" and "p".
                lhs = std::make_unique<ExprOp>(std::move(*lhs), "AND", makeVar(std::move(*opTok)));
            } else {
                return std::unexpected(Error("expected search expression after \"" + opTok->value + "\"",
                                             lookahead().lineNumber, lookahead().columnNumber));
            }
        }

        return lhs;
    }

    Result<ExprPtr> QueryParser::notExpr()
    {
        // 'NOT NOT NOT ...' recurses one level per keyword.
        DepthGuard guard(*this);
        if (auto ok = guard.check(); !ok) {
            return std::unexpected(std::move(ok.error()));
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
            return std::make_unique<ExprNot>(std::move(*operand), tok->lineNumber, tok->columnNumber);
        }
        return primary();
    }

    Result<ExprPtr> QueryParser::primary()
    {
        // '(' sends us back to 'orExpr'.
        DepthGuard guard(*this);
        if (auto ok = guard.check(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }

        switch (lookahead().type) {
        case Token::LeftBr: {
            if (auto ok = match(Token::LeftBr); !ok) {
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
        }
        case Token::Literal: {
            auto tok = consume(Token::Literal);
            if (!tok) {
                return std::unexpected(std::move(tok.error()));
            }
            return std::make_unique<ExprConst>(ExprConst::String, std::move(tok->value), tok->lineNumber, tok->columnNumber);
        }
        case Token::Op: return numericPredicate();
        case Token::Number: return numericTermOrRange();
        case Token::Id:
            // 'AND'/'OR' are operators, never operands. Reaching here means a
            // malformed query such as "a AND AND b"; without this they would
            // parse as ordinary terms spelled "AND"/"OR". Alias words like "p"
            // and "followed" do fall back to terms - see 'proxExpr'.
            if (isAndOr(lookahead())) {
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
        auto var = std::make_unique<ExprVar>("number", op->lineNumber, op->columnNumber);
        return std::make_unique<ExprOp>(std::move(var), std::move(op->value), std::move(*value));
    }

    Result<ExprPtr> QueryParser::numericTermOrRange()
    {
        auto tok = consume(Token::Number);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }

        const auto lineNumber = tok->lineNumber;
        const auto columnNumber = tok->columnNumber;

        if (isOpValue(lookahead(), ":")) {
            if (auto ok = match(Token::Op); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto low = numberConstFrom(std::move(*tok));
            if (!low) {
                return std::unexpected(std::move(low.error()));
            }
            auto high = numberValue();
            if (!high) {
                return std::unexpected(std::move(high.error()));
            }
            return rangeExpr("number", lineNumber, columnNumber, std::move(*low), std::move(*high));
        }

        // A plain number is an ordinary search term.
        return makeVar(std::move(*tok));
    }

    Result<ExprPtr> QueryParser::termOrFieldPredicate()
    {
        auto tok = consume(Token::Id);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }

        if (isRelOp(lookahead()) || isOpValue(lookahead(), ":")) {
            switch (fieldKind(tok->value)) {
            case FieldKind::Date: return datePredicate(*tok);
            case FieldKind::Name: return namePredicate(*tok);
            case FieldKind::None: break;
            }
        }

        // An ordinary term; wildcards, if any, stay in the name.
        return makeVar(std::move(*tok));
    }

    Result<ExprPtr> QueryParser::datePredicate(const Token& field)
    {
        if (isOpValue(lookahead(), ":")) {
            if (auto ok = match(Token::Op); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto low = dateValue();
            if (!low) {
                return std::unexpected(std::move(low.error()));
            }
            if (!isOpValue(lookahead(), ":")) {
                return std::make_unique<ExprOp>(makeVar(field), "=", std::move(*low));
            }
            if (auto ok = match(Token::Op); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto high = dateValue();
            if (!high) {
                return std::unexpected(std::move(high.error()));
            }
            return rangeExpr(field.value, field.lineNumber, field.columnNumber, std::move(*low), std::move(*high));
        }

        auto op = consume(Token::Op, relOps);
        if (!op) {
            return std::unexpected(std::move(op.error()));
        }
        auto value = dateValue();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        return std::make_unique<ExprOp>(makeVar(field), std::move(op->value), std::move(*value));
    }

    Result<ExprPtr> QueryParser::namePredicate(const Token& field)
    {
        if (isOpValue(lookahead(), ":")) {
            if (auto ok = match(Token::Op); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
            auto value = nameValue();
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }
            return std::make_unique<ExprOp>(makeVar(field), "=", std::move(*value));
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
        return std::make_unique<ExprOp>(makeVar(field), std::move(op->value), std::move(*value));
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
        return std::make_unique<ExprConst>(ExprConst::String, std::move(tok->value), tok->lineNumber, tok->columnNumber);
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
        return std::make_unique<ExprConst>(ExprConst::String, std::move(tok->value), tok->lineNumber, tok->columnNumber);
    }

    Result<ExprConstPtr> QueryParser::numberValue()
    {
        auto tok = consume(Token::Number);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return numberConstFrom(std::move(*tok));
    }

    bool QueryParser::startsOperand() const
    {
        switch (lookahead().type) {
        case Token::LeftBr:
        case Token::Literal:
        case Token::Number: return true;
        case Token::Op: return isRelOp(lookahead());
        case Token::Id: return !isAndOr(lookahead());
        default: return false;
        }
    }
}
