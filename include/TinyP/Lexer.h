#ifndef _TINYP_LEXER_H_
#define _TINYP_LEXER_H_

#include "TinyP/Error.h"
#include <cstddef>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>

namespace TinyP {
    struct Token
    {
        enum class Type
        {
            Id = 0,
            Number,
            Literal,
            Op,
            LeftBr,
            RightBr,
            Eos
        };

        using enum Type;

        Token() = default;
        Token(Type type, std::string value, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : type(type), value(std::move(value)), lineNumber(lineNumber), columnNumber(columnNumber) {}
        Token(Type type, char value, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : type(type), value(1, value), lineNumber(lineNumber), columnNumber(columnNumber) {}
        Token(Type type, char v0, char v1, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : type(type), value(2, v0), lineNumber(lineNumber), columnNumber(columnNumber)
        {
            value[1] = v1;
        }

        Type type = Type::Eos;
        std::string value;
        std::uint32_t lineNumber = 0;
        std::uint32_t columnNumber = 0;
    };

    class Lexer
    {
    public:
        explicit Lexer(std::istream& is);
        virtual ~Lexer() = default;

        // Deleted rather than left implicit: 'Lexer' is polymorphic, so a copy
        // through this base would slice a 'QueryLexer' back to default token
        // rules - and silently duplicate the whole input buffer while doing it.
        Lexer(const Lexer&) = delete;
        Lexer& operator=(const Lexer&) = delete;

        [[nodiscard]] virtual Result<Token> getNextToken();

    protected:
        // One scanned run of characters plus the position of its first character.
        struct Run
        {
            std::string text;
            std::uint32_t lineNumber = 0;
            std::uint32_t columnNumber = 0;
        };

        static constexpr bool isWhite(char ch)
        {
            return (ch == ' ') || (ch == '\t') || (ch == '\r') || (ch == '\n');
        }

        [[nodiscard]] Result<Token> getLiteral();
        [[nodiscard]] Token getRelationOp(char ch);

        // Consumes characters until 'isEnd' or end of input.
        [[nodiscard]] Run getRun(bool (*isEnd)(char));

        void skipWhite();

        char getChar();
        void putChar(char ch);

        inline bool eof() const { return eof_; }
        inline std::uint32_t lineNumber() const { return lineNumber_; }
        inline std::uint32_t columnNumber() const { return columnNumber_; }

    private:
        [[nodiscard]] Result<Token> getNumber();
        [[nodiscard]] Result<Token> getId();

        std::string buffer_;
        std::size_t pos_ = 0;
        bool eof_ = false;
        std::uint32_t lineNumber_ = 1;
        std::uint32_t columnNumber_ = 0;
        std::uint32_t prevColumnNumber_ = 0;
    };
}

std::ostream& operator<<(std::ostream& os, const TinyP::Token& t);

#endif
