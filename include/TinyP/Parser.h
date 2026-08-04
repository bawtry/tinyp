#ifndef _TINYP_PARSER_H_
#define _TINYP_PARSER_H_

#include "TinyP/Lexer.h"
#include <initializer_list>
#include <memory>
#include <string_view>

namespace TinyP {
    class Parser
    {
    public:
        explicit Parser(std::istream& is);

    protected:
        // For grammars whose token rules differ from the default 'Lexer'.
        explicit Parser(std::unique_ptr<Lexer> lexer);

        Error init();

        Error match(Token::Type type, std::initializer_list<std::string_view> values = {});

        // Like 'match', but returns the matched token, moved out of the lookahead.
        [[nodiscard]] Result<Token> consume(Token::Type type, std::initializer_list<std::string_view> values = {});

        // "expected <what> instead of <lookahead>", at the lookahead position.
        [[nodiscard]] Error expectedError(std::string_view what) const;

        inline const Token& lookahead() const { return lookahead_; }

    private:
        std::unique_ptr<Lexer> lexer_;
        Token lookahead_;
    };
}

#endif
