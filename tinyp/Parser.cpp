#include "TinyP/Parser.h"
#include <algorithm>
#include <sstream>

namespace TinyP {
    Parser::Parser(std::istream& is)
    : lexer_(std::make_unique<Lexer>(is)) {}

    Parser::Parser(std::unique_ptr<Lexer> lexer)
    : lexer_(std::move(lexer)) {}

    Error Parser::init()
    {
        return advance();
    }

    Error Parser::match(Token::Type type, std::initializer_list<std::string_view> values)
    {
        // Deliberately not 'consume(...)': that moves the lookahead into a Token
        // and wraps it in a Result only for this function to drop it unexamined,
        // which costs a string move and destructor on every production.
        if (auto err = expectLookahead(type, values)) {
            return err;
        }
        return advance();
    }

    Result<Token> Parser::consume(Token::Type type, std::initializer_list<std::string_view> values)
    {
        if (auto err = expectLookahead(type, values)) {
            return std::unexpected(std::move(err));
        }

        Token token = std::move(lookahead_);
        if (auto err = advance()) {
            return std::unexpected(std::move(err));
        }
        return token;
    }

    Error Parser::expectLookahead(Token::Type type, std::initializer_list<std::string_view> values) const
    {
        if ((lookahead_.type == type) && (values.size() == 0 || std::ranges::contains(values, lookahead_.value))) {
            return {};
        }

        std::ostringstream os;
        if (values.size() == 0) {
            os << Token(type, "");
        } else {
            for (const auto& v : values) {
                if (&v != values.begin()) {
                    os << " ";
                }
                os << Token(type, std::string(v));
            }
        }
        return expectedError(os.str());
    }

    Error Parser::advance()
    {
        auto next = lexer_->getNextToken();
        if (!next) {
            return std::move(next.error());
        }
        lookahead_ = std::move(next.value());

        // Eos is not really consumed from the input, and charging it would reject
        // an expression that fits the budget exactly, at the very last step.
        if ((lookahead_.type != Token::Eos) && (++tokens_ > maxTokens_)) {
            return Error("expression too large (more than " + std::to_string(maxTokens_) + " tokens)",
                lookahead_.lineNumber, lookahead_.columnNumber);
        }

        return {};
    }

    Error Parser::checkDepth() const
    {
        if (depth_ > maxDepth_) {
            return Error("expression nested too deeply (more than " + std::to_string(maxDepth_) + " levels)",
                lookahead_.lineNumber, lookahead_.columnNumber);
        }

        return {};
    }

    Error Parser::expectedError(std::string_view what) const
    {
        std::ostringstream os;
        os << "expected " << what << " instead of " << lookahead_;
        return Error(os.str(), lookahead_.lineNumber, lookahead_.columnNumber);
    }
}
