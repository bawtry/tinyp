#include "TinyP/Lexer.h"
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace {
    constexpr bool isSpecial(char ch)
    {
        switch (ch) {
        case '*':
        case '+':
        case '-':
        case '/':
        case '=':
        case '(':
        case ')':
        case '\"':
        case '<':
        case '>':
        case '&':
        case '|':
        case ' ':
        case '\t':
        case '\r':
        case '\n':
            return true;
        default:
            return false;
        }
    }

}

namespace TinyP {
    Lexer::Lexer(std::istream& is)
    : buffer_(std::istreambuf_iterator<char>(is), std::istreambuf_iterator<char>()) {}

    Result<Token> Lexer::getNextToken()
    {
        skipWhite();

        char ch = getChar();

        if (eof_) {
            return Token(Token::Eos, "", lineNumber_, columnNumber_);
        }

        // Returning from each arm rather than assigning into a token declared up
        // front, which default-constructed a Token (and its string) only to
        // overwrite it in every path.
        switch (ch) {
        case '=':
        case '+':
        case '-':
        case '*':
        case '&':
        case '|':
        case '/': return Token(Token::Op, ch, lineNumber_, columnNumber_);
        case '(': return Token(Token::LeftBr, ch, lineNumber_, columnNumber_);
        case ')': return Token(Token::RightBr, ch, lineNumber_, columnNumber_);
        case '\"': return getLiteral();
        case '<':
        case '>': return getRelationOp(ch);
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
        case '.':
            putChar(ch);
            return getNumber();
        default:
            putChar(ch);
            return getId();
        }
    }

    Lexer::Run Lexer::getRun(bool (*isEnd)(char))
    {
        const auto startPos = pos_;

        // 'getChar' reports the position of the character it consumed, so read the
        // first character before recording where the run starts.
        char ch = getChar();
        const auto lineNumber = lineNumber_;
        const auto columnNumber = columnNumber_;

        while (!eof_) {
            if (isEnd(ch)) {
                putChar(ch);
                break;
            }
            ch = getChar();
        }

        return {buffer_.substr(startPos, pos_ - startPos), lineNumber, columnNumber};
    }

    Token Lexer::getRelationOp(char ch)
    {
        const auto lineNumber = lineNumber_;
        const auto columnNumber = columnNumber_;

        char ch2 = getChar();
        if (!eof_) {
            if ((ch2 == '=') || ((ch == '<') && (ch2 == '>'))) {
                return Token(Token::Op, ch, ch2, lineNumber, columnNumber);
            }
            putChar(ch2);
        }
        return Token(Token::Op, ch, lineNumber, columnNumber);
    }

    Result<Token> Lexer::getLiteral()
    {
        std::string ret;
        // The closing quote is somewhere in the rest of the buffer, so this is an
        // upper bound rather than a guess - but cap it, since a runaway literal
        // would otherwise reserve the whole remaining input.  The cap only has to
        // cover typical literals; longer ones just grow normally from here.
        constexpr std::size_t literalReserveCap = 256;
        ret.reserve(std::min<std::size_t>(buffer_.size() - pos_, literalReserveCap));

        bool wasEscape = false;

        auto lineNumber = lineNumber_;
        auto columnNumber = columnNumber_;

        while (true) {
            char ch = getChar();

            if (eof_) {
                break;
            }

            switch (ch) {
            case '\"':
                if (!wasEscape) {
                    return Token(Token::Literal, std::move(ret), lineNumber, columnNumber);
                }
                [[fallthrough]];
            case '\\':
                if (wasEscape) {
                    ret.append(1, ch);
                }
                wasEscape = !wasEscape;
                break;
            default:
                if (wasEscape) {
                    ret.append(1, '\\');
                    wasEscape = false;
                }
                ret.append(1, ch);
            }
        }

        return std::unexpected(Error("'\"' expected", lineNumber_, columnNumber_));
    }

    Result<Token> Lexer::getNumber()
    {
        bool seenPoint = false;

        const auto startPos = pos_;

        // As in 'getRun': the token starts at the first character consumed, not at
        // the one before it.
        char ch = getChar();
        const auto lineNumber = lineNumber_;
        const auto columnNumber = columnNumber_;

        while (!eof_) {
            if (isSpecial(ch)) {
                putChar(ch);
                break;
            }

            switch (ch) {
            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9': break;
            case '.':
                if (seenPoint) {
                    return std::unexpected(Error("bad numeric constant", lineNumber_, columnNumber_));
                }
                seenPoint = true;
                break;
            default: return std::unexpected(Error("bad numeric constant", lineNumber_, columnNumber_));
            }

            ch = getChar();
        }

        // A lone "." is not a number: with a point there must be at least one
        // digit beside it, so the run has to be two characters or more.
        constexpr std::size_t shortestFractional = 2;
        if (seenPoint && ((pos_ - startPos) < shortestFractional)) {
            return std::unexpected(Error("bad numeric constant", lineNumber_, columnNumber_));
        } else {
            return Token(Token::Number, buffer_.substr(startPos, pos_ - startPos), lineNumber, columnNumber);
        }
    }

    Result<Token> Lexer::getId()
    {
        auto run = getRun(isSpecial);
        return Token(Token::Id, std::move(run.text), run.lineNumber, run.columnNumber);
    }

    void Lexer::skipWhite()
    {
        while (true) {
            char ch = getChar();

            if (eof_) {
                break;
            }

            if (!isWhite(ch)) {
                putChar(ch);
                return;
            }
        }
    }

    char Lexer::getChar()
    {
        if (pos_ >= buffer_.size()) {
            if (!eof_) {
                // Match stream semantics: the first read past the end still advances the column,
                // so Eos tokens point one past the last character.
                ++columnNumber_;
            }
            eof_ = true;
            return '\0';
        }

        char ch = buffer_[pos_++];

        prevColumnNumber_ = columnNumber_;

        switch (ch) {
        case '\r': break;
        case '\n':
            ++lineNumber_;
            columnNumber_ = 0;
            break;
        default: ++columnNumber_;
        }

        return ch;
    }

    void Lexer::putChar(char ch)
    {
        // 'getChar' returns '\0' at end of input *without* advancing 'pos_', so a
        // putback there has nothing to give back and would wrap 'pos_' to
        // SIZE_MAX, sending the next read off the buffer.  Every caller in this
        // file checks 'eof_' first, but 'putChar' is protected and QueryLexer
        // already calls it, so a subclass could reach this.
        if (eof_ || (pos_ == 0)) {
            return;
        }

        switch (ch) {
        case '\r': break;
        case '\n':
            --lineNumber_;
            columnNumber_ = prevColumnNumber_;
            break;
        default: --columnNumber_;
        }
        --pos_;
    }
}

std::ostream& operator<<(std::ostream& os, const TinyP::Token& t)
{
    if (t.value.empty()) {
        switch (t.type) {
        case TinyP::Token::Id: os << "identifier"; break;
        case TinyP::Token::Number: os << "number"; break;
        case TinyP::Token::Literal: os << "literal"; break;
        case TinyP::Token::Op: os << "operator"; break;
        case TinyP::Token::LeftBr: os << "\"(\""; break;
        case TinyP::Token::RightBr: os << "\")\""; break;
        case TinyP::Token::Eos: os << "end of string"; break;
        default: os << "?"; break;
        }
    } else {
        switch (t.type) {
        case TinyP::Token::Id: os << "identifier(" << t.value << ")"; break;
        case TinyP::Token::Number: os << "number(" << t.value << ")"; break;
        case TinyP::Token::Literal: os << "literal(" << t.value << ")"; break;
        case TinyP::Token::Op: os << "operator(" << t.value << ")"; break;
        case TinyP::Token::LeftBr: os << "\"(\""; break;
        case TinyP::Token::RightBr: os << "\")\""; break;
        case TinyP::Token::Eos: os << "end of string"; break;
        default: os << "?(" << t.value << ")"; break;
        }
    }
    return os;
}
