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
        auto lookahead = lexer_->getNextToken();
        if (!lookahead) {
            return lookahead.error();
        }
        lookahead_ = std::move(lookahead.value());
        return {};
    }

    Error Parser::match(Token::Type type, std::initializer_list<std::string_view> values)
    {
        auto token = consume(type, values);
        if (!token) {
            return std::move(token.error());
        }
        return {};
    }

    Result<Token> Parser::consume(Token::Type type, std::initializer_list<std::string_view> values)
    {
        if ((lookahead_.type != type) || (values.size() != 0 && !std::ranges::contains(values, lookahead_.value))) {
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
            return std::unexpected(expectedError(os.str()));
        }

        Token token = std::move(lookahead_);
        auto next = lexer_->getNextToken();
        if (!next) {
            return std::unexpected(std::move(next.error()));
        }
        lookahead_ = std::move(next.value());
        return token;
    }

    Error Parser::expectedError(std::string_view what) const
    {
        std::ostringstream os;
        os << "expected " << what << " instead of " << lookahead_;
        return Error(os.str(), lookahead_.lineNumber, lookahead_.columnNumber);
    }
}
