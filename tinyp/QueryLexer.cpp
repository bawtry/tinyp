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

        Result<Token> token;

        switch (ch) {
        case '=':
        case ':': token = Token(Token::Op, ch, lineNumber(), columnNumber()); break;
        case '(': token = Token(Token::LeftBr, ch, lineNumber(), columnNumber()); break;
        case ')': token = Token(Token::RightBr, ch, lineNumber(), columnNumber()); break;
        case '\"': token = getLiteral(); break;
        case '<':
        case '>': token = getRelationOp(ch); break;
        default:
            putChar(ch);
            token = getTerm();
            break;
        }

        return token;
    }

    Token QueryLexer::getTerm()
    {
        auto run = getRun(isTermEnd);
        const auto type = isNumber(run.text) ? Token::Number : Token::Id;
        return Token(type, std::move(run.text), run.lineNumber, run.columnNumber);
    }
}
