#ifndef _TINYP_ERROR_H_
#define _TINYP_ERROR_H_

#include <string>
#include <ostream>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string_view>
#include <system_error>
#include <utility>

namespace TinyP {
    class Error
    {
    public:
        Error() = default;
        Error(std::string msg, std::uint32_t lineNumber, std::uint32_t columnNumber)
        : msg_(std::move(msg)), lineNumber_(lineNumber), columnNumber_(columnNumber)
        {
        }

        explicit operator bool() const { return !msg_.empty(); }

        inline const std::string& msg() const { return msg_; }
        inline std::uint32_t lineNumber() const { return lineNumber_; }
        inline std::uint32_t columnNumber() const { return columnNumber_; }

    private:
        std::string msg_;
        std::uint32_t lineNumber_ = 0;
        std::uint32_t columnNumber_ = 0;
    };

    template <typename T>
    using Result = std::expected<T, Error>;

    [[nodiscard]] inline Result<double> parseNumber(std::string_view text, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
    {
        // 'std::from_chars' does not accept a leading '+'.
        auto digits = text;
        if (digits.starts_with('+') && !digits.substr(1).starts_with('-')) {
            digits.remove_prefix(1);
        }

        double value = 0.0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
        if (error == std::errc{} && end == digits.data() + digits.size()) {
            return value;
        }

        return std::unexpected(Error("invalid numeric value \"" + std::string(text) + "\"", lineNumber, columnNumber));
    }

    // Shortest string that parses back (via 'parseNumber') to exactly 'value'.
    [[nodiscard]] inline std::string formatNumber(double value)
    {
        // Enough for the shortest round-trip form of any double: the longest is
        // "-1.7976931348623157e+308", 24 characters.  So the overflow branch
        // below is unreachable today - but the result is checked rather than
        // discarded, because a structured binding left unexamined is invisible
        // to -Wunused-variable, and 'parseNumber' above checks its own
        // 'from_chars' result.  Growing beats returning something wrong.
        constexpr std::size_t shortestRoundTripSize = 32;

        char buf[shortestRoundTripSize];
        if (const auto [end, error] = std::to_chars(buf, buf + sizeof(buf), value); error == std::errc{}) {
            return std::string(buf, end);
        }

        std::string large(shortestRoundTripSize * 4, '\0');
        const auto [end, error] = std::to_chars(large.data(), large.data() + large.size(), value);
        large.resize((error == std::errc{}) ? static_cast<std::size_t>(end - large.data()) : 0);
        return large;
    }
}

inline std::ostream& operator<<(std::ostream& os, const TinyP::Error& err)
{
    if (err) {
        os << err.lineNumber() << ":" << err.columnNumber() << ": " << err.msg();
    }
    return os;
}

#endif
