#ifndef _TINYP_QUERYLEXER_H_
#define _TINYP_QUERYLEXER_H_

#include "TinyP/Lexer.h"

namespace TinyP {
    /*
     * Lexer for search query strings (see 'QueryParser').
     * Token rules differ from the default 'Lexer':
     * - terms are free-form and may embed wildcards ("fre*", "fr?edom", "fr[e-i]*"),
     *   hyphens and slashes ("2024-01-15", "*reports/alpha.txt", "W/3")
     * - only whitespace, brackets, quotes and the relation characters
     *   '=' '<' '>' ':' end a term
     * - a term consisting solely of an optionally signed number is a Number token
     * - ':' is an operator; '&', '|', '+', '-', '*' and '/' are not
     */
    class QueryLexer : public Lexer
    {
    public:
        explicit QueryLexer(std::istream& is);

        [[nodiscard]] Result<Token> getNextToken() override;

    private:
        static constexpr bool isTermEnd(char ch)
        {
            switch (ch) {
            case '(':
            case ')':
            case '\"':
            case '=':
            case '<':
            case '>':
            case ':':
                return true;
            default:
                return isWhite(ch);
            }
        }

        Token getTerm();
    };
}

#endif
