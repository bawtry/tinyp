#ifndef _TINYP_EXPR_H_
#define _TINYP_EXPR_H_

#include "TinyP/ExprVisitor.h"
#include "TinyP/Error.h"
#include <concepts>
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

namespace TinyP {
    class Expr
    {
    public:
        Expr(std::uint32_t lineNumber, std::uint32_t columnNumber)
        : lineNumber_(lineNumber), columnNumber_(columnNumber) {}
        virtual ~Expr() = default;

        inline std::uint32_t lineNumber() const { return lineNumber_; }
        inline std::uint32_t columnNumber() const { return columnNumber_; }

        virtual void accept(ExprVisitor& visitor) const = 0;

    private:
        const std::uint32_t lineNumber_;
        const std::uint32_t columnNumber_;
    };

    class ExprConst : public Expr
    {
    public:
        // Tag selecting the string constructor. Without it 'ExprConst(text, n)'
        // with an integral 'n' silently builds a *string* constant whose line
        // number is 'n', rather than a numeric constant worth 'n'.
        struct StringTag {};
        static constexpr StringTag String{};

        // Tag selecting a numeric constant with no spelling of its own - see the
        // constructor below.
        struct ComputedTag {};
        static constexpr ComputedTag Computed{};

        // Numeric constant; 'data' keeps the original spelling (e.g. ".5"), 'number' its parsed value.
        // 'number' is constrained to floating point so that an integral argument is a
        // compile error rather than a line number silently read as a value (or vice versa).
        template <std::floating_point T>
        ExprConst(std::string data, T number, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : Expr(lineNumber, columnNumber), data_(std::move(data)), number_(number), isNumeric_(true), hasData_(true) {}

        // Numeric constant whose spelling is whatever 'formatNumber' makes of it,
        // rendered on the first 'data()' call and not before.  Evaluation produces
        // one of these per intermediate result, and almost none of them are ever
        // printed - only the final one is - so formatting eagerly is wasted work.
        //
        // Not thread safe: two threads calling 'data()' on the same unmaterialised
        // node race.  Nothing in TinyP shares nodes across threads.
        template <std::floating_point T>
        ExprConst(ComputedTag, T number, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : Expr(lineNumber, columnNumber), number_(number), isNumeric_(true), hasData_(false) {}

        // String constant.
        ExprConst(StringTag, std::string data, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : Expr(lineNumber, columnNumber), data_(std::move(data)), number_(0.0), isNumeric_(false), hasData_(true) {}

        inline const std::string& data() const
        {
            if (!hasData_) {
                data_ = formatNumber(number_);
                hasData_ = true;
            }
            return data_;
        }

        inline double number() const { return number_; }
        inline bool isNumeric() const { return isNumeric_; }

        inline void accept(ExprVisitor& visitor) const override { visitor.visitExprConst(*this); };

    private:
        // 'mutable' for the lazy fill above; logically the value never changes.
        mutable std::string data_;
        const double number_;
        const bool isNumeric_;
        mutable bool hasData_;
    };

    class ExprVar : public Expr
    {
    public:
        explicit ExprVar(std::string name, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : Expr(lineNumber, columnNumber), name_(std::move(name)) {}

        inline const std::string& name() const { return name_; }

        inline void accept(ExprVisitor& visitor) const override { visitor.visitExprVar(*this); };

    private:
        const std::string name_;
    };

    // Unary logical negation; produced only by grammars with a prefix NOT.
    class ExprNot : public Expr
    {
    public:
        explicit ExprNot(ExprPtr operand, std::uint32_t lineNumber = 0, std::uint32_t columnNumber = 0)
        : Expr(lineNumber, columnNumber), operand_(std::move(operand)) {}

        inline const ExprPtr& operand() const { return operand_; }

        inline void accept(ExprVisitor& visitor) const override { visitor.visitExprNot(*this); };

    private:
        const ExprPtr operand_;
    };

    class ExprOp : public Expr
    {
    public:
        ExprOp(ExprPtr lhs, std::string op, ExprPtr rhs)
        : Expr(lhs->lineNumber(), lhs->columnNumber()), lhs_(std::move(lhs)), op_(std::move(op)), rhs_(std::move(rhs)) {}

        inline const ExprPtr& lhs() const { return lhs_; }
        inline const std::string& op() const { return op_; }
        inline const ExprPtr& rhs() const { return rhs_; }

        inline void accept(ExprVisitor& visitor) const override { visitor.visitExprOp(*this); };

    private:
        const ExprPtr lhs_;
        const std::string op_;
        const ExprPtr rhs_;
    };
}

inline std::ostream& operator<<(std::ostream& os, const TinyP::ExprConst& expr)
{
    if (expr.isNumeric()) {
        os << "num(" << expr.data() << ")";
    } else {
        os << "str(" << expr.data() << ")";
    }
    return os;
}

#endif
