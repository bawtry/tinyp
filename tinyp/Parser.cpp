#include "TinyP/Parser.h"
#include <algorithm>
#include <sstream>
#include <utility>

namespace TinyP {
    Parser::Parser(std::istream& is)
    : lexer_(std::make_unique<Lexer>(is)) {}

    Parser::Parser(std::unique_ptr<Lexer> lexer)
    : lexer_(std::move(lexer)) {}

    Result<void> Parser::init()
    {
        return advance();
    }

    Result<void> Parser::match(Token::Type type, std::initializer_list<std::string_view> values)
    {
        // Deliberately not 'consume(...)': that moves the lookahead into a Token
        // and wraps it in a Result only for this function to drop it unexamined,
        // which costs a string move and destructor on every production.
        if (auto res = expectLookahead(type, values); !res) {
            return res;
        }
        return advance();
    }

    Result<Token> Parser::consume(Token::Type type, std::initializer_list<std::string_view> values)
    {
        if (auto res = expectLookahead(type, values); !res) {
            return std::unexpected(std::move(res.error()));
        }

        Token token = std::move(lookahead_);
        if (auto res = advance(); !res) {
            return std::unexpected(std::move(res.error()));
        }
        return token;
    }

    Result<void> Parser::expectLookahead(Token::Type type, std::initializer_list<std::string_view> values) const
    {
        if ((lookahead_.type == type) && (values.size() == 0 || std::ranges::contains(values, lookahead_.value))) {
            return {};
        }

        std::ostringstream os;
        if (values.size() == 0) {
            os << Token(type, "");
        } else {
            bool first = true;
            for (const auto& v : values) {
                if (!std::exchange(first, false)) {
                    os << " ";
                }
                os << Token(type, std::string(v));
            }
        }
        return std::unexpected(expectedError(os.str()));
    }

    Result<void> Parser::advance()
    {
        auto next = lexer_->getNextToken();
        if (!next) {
            return std::unexpected(std::move(next.error()));
        }
        lookahead_ = std::move(*next);

        // Eos is not really consumed from the input, and charging it would reject
        // an expression that fits the budget exactly, at the very last step.
        if ((lookahead_.type != Token::Eos) && (++tokens_ > maxTokens_)) {
            return std::unexpected(Error("expression too large (more than " + std::to_string(maxTokens_) + " tokens)",
                lookahead_.lineNumber, lookahead_.columnNumber));
        }

        return {};
    }

    Result<void> Parser::checkDepth() const
    {
        if (depth_ > maxDepth_) {
            return std::unexpected(Error("expression nested too deeply (more than " + std::to_string(maxDepth_) + " levels)",
                lookahead_.lineNumber, lookahead_.columnNumber));
        }

        return {};
    }

    Result<ExprVarPtr> Parser::varExpr()
    {
        auto tok = consume(Token::Id);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return std::make_unique<ExprVar>(std::move(tok->value), tok->lineNumber, tok->columnNumber);
    }

    Result<ExprConstPtr> Parser::literalConst()
    {
        auto tok = consume(Token::Literal);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        return std::make_unique<ExprConst>(ExprConst::String, std::move(tok->value), tok->lineNumber, tok->columnNumber);
    }

    Result<ExprConstPtr> Parser::numberConst()
    {
        auto tok = consume(Token::Number);
        if (!tok) {
            return std::unexpected(std::move(tok.error()));
        }
        auto number = parseNumber(tok->value, tok->lineNumber, tok->columnNumber);
        if (!number) {
            return std::unexpected(std::move(number.error()));
        }
        return std::make_unique<ExprConst>(std::move(tok->value), *number, tok->lineNumber, tok->columnNumber);
    }

    Error Parser::expectedError(std::string_view what) const
    {
        std::ostringstream os;
        os << "expected " << what << " instead of " << lookahead_;
        return Error(os.str(), lookahead_.lineNumber, lookahead_.columnNumber);
    }
}
