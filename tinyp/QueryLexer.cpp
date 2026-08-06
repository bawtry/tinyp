#include "TinyP/QueryLexer.h"
#include <string_view>
#include <utility>

namespace {
    bool isNumber(std::string_view text)
    {
        if (!text.empty() && ((text.front() == '+') || (text.front() == '-'))) {
            text.remove_prefix(1);
        }

        bool seenDigit = false;
        bool seenPoint = false;

        for (char ch : text) {
            if ((ch >= '0') && (ch <= '9')) {
                seenDigit = true;
            } else if ((ch == '.') && !seenPoint) {
                seenPoint = true;
            } else {
                return false;
            }
        }

        return seenDigit;
    }
}

namespace TinyP {
    QueryLexer::QueryLexer(std::istream& is)
    : Lexer(is) {}

    Result<Token> QueryLexer::getNextToken()
    {
        skipWhite();

        char ch = getChar();

        if (eof()) {
            return Token(Token::Eos, "", lineNumber(), columnNumber());
        }

        // As in Lexer::getNextToken - return per arm rather than default-construct
        // a Token and overwrite it.
        switch (ch) {
        case '=':
        case ':': return Token(Token::Op, ch, lineNumber(), columnNumber());
        case '(': return Token(Token::LeftBr, ch, lineNumber(), columnNumber());
        case ')': return Token(Token::RightBr, ch, lineNumber(), columnNumber());
        case '\"': return getLiteral();
        case '<':
        case '>': return getRelationOp(ch);
        default:
            putChar(ch);
            return getTerm();
        }
    }

    Token QueryLexer::getTerm()
    {
        auto run = getRun(isTermEnd);
        const auto type = isNumber(run.text) ? Token::Number : Token::Id;
        return Token(type, std::move(run.text), run.lineNumber, run.columnNumber);
    }
}
