#ifndef _TINYP_PARSER_H_
#define _TINYP_PARSER_H_

#include "TinyP/Lexer.h"
#include "TinyP/Expr.h"
#include <cstdint>
#include <initializer_list>
#include <istream>
#include <memory>
#include <string_view>

namespace TinyP {
    // Both limits below exist to keep pathological input from exhausting the
    // stack.  Two independent things can run away, and neither bounds the other:
    //
    //  - Parser recursion, driven by nesting: "((((1))))".  'maxDepth' bounds it.
    //  - Tree depth, driven by chain length: "1+2+3+...".  The productions parse
    //    left-associative chains *iteratively*, so parser recursion stays flat
    //    while the tree grows one level per term.  That tree is later walked
    //    recursively by ExprEval, ExprPrinter and - with no visitor able to
    //    intervene - by the unique_ptr destructor chain in ~ExprOp.  'maxTokens'
    //    bounds it, since no grammar here produces a level without consuming a
    //    token, making token count an upper bound on tree depth.
    //
    // Defaults leave roughly a 2x margin against the measured overflow point on a
    // default 8 MiB stack.  Raise them with the setters if you have more stack and
    // mean it.
    class Parser
    {
    public:
        static constexpr std::uint32_t defaultMaxDepth = 500;
        static constexpr std::uint32_t defaultMaxTokens = 10000;

        explicit Parser(std::istream& is);

        inline void setMaxDepth(std::uint32_t maxDepth) { maxDepth_ = maxDepth; }
        inline void setMaxTokens(std::uint32_t maxTokens) { maxTokens_ = maxTokens; }

    protected:
        // Protected and non-virtual: 'Parser' is a base for code reuse, not a
        // polymorphic interface - it has no virtual functions, so a virtual
        // destructor would only add a vptr.  Protecting it makes
        // 'delete static_cast<Parser*>(new FormulaParser(...))', which would be
        // undefined, a compile error instead.
        ~Parser() = default;

        // For grammars whose token rules differ from the default 'Lexer'.
        explicit Parser(std::unique_ptr<Lexer> lexer);

        // Holds one level of parser recursion for its lifetime.  Construct one at
        // the top of every production that can re-enter the grammar:
        //
        //     DepthGuard guard(*this);
        //     if (auto res = guard.check(); !res) { return std::unexpected(std::move(res.error())); }
        class DepthGuard
        {
        public:
            explicit DepthGuard(Parser& parser) : parser_(parser) { ++parser_.depth_; }
            ~DepthGuard() { --parser_.depth_; }

            DepthGuard(const DepthGuard&) = delete;
            DepthGuard& operator=(const DepthGuard&) = delete;

            [[nodiscard]] Result<void> check() const { return parser_.checkDepth(); }

        private:
            Parser& parser_;
        };

        // These return 'Result<void>' rather than 'Error' so that success is a
        // distinct state rather than an Error that happens to carry an empty
        // message - 'Error::operator bool' reports emptiness, so any future path
        // that built one without a message would silently read as success.  It
        // also leaves the whole parser with a single propagation idiom.
        //
        // Discarding either of these leaves the lookahead desynchronised and
        // swallows the diagnostic, so both are [[nodiscard]] - as 'consume'
        // already was.
        [[nodiscard]] Result<void> init();

        [[nodiscard]] Result<void> match(Token::Type type, std::initializer_list<std::string_view> values = {});

        // Like 'match', but returns the matched token, moved out of the lookahead.
        [[nodiscard]] Result<Token> consume(Token::Type type, std::initializer_list<std::string_view> values = {});

        // Leaf productions shared by the grammars.  Concrete, not virtual: every
        // grammar spells "a variable", "a quoted literal" and "a number" the same
        // way, and keeping them non-virtual is what lets 'Parser' stay a plain
        // base with a protected destructor rather than a polymorphic interface.
        // A grammar that needs different leaves simply does not call these.
        [[nodiscard]] Result<ExprVarPtr> varExpr();
        [[nodiscard]] Result<ExprConstPtr> literalConst();
        [[nodiscard]] Result<ExprConstPtr> numberConst();

        // "expected <what> instead of <lookahead>", at the lookahead position.
        [[nodiscard]] Error expectedError(std::string_view what) const;

        inline const Token& lookahead() const { return lookahead_; }

    private:
        [[nodiscard]] Result<void> checkDepth() const;

        // Succeeds when the lookahead matches; otherwise the "expected ..." diagnostic.
        [[nodiscard]] Result<void> expectLookahead(Token::Type type, std::initializer_list<std::string_view> values) const;

        // Pulls the next token into the lookahead, charging it against 'maxTokens_'.
        // The single place tokens are counted, so no production has to remember to.
        [[nodiscard]] Result<void> advance();

        std::unique_ptr<Lexer> lexer_;
        Token lookahead_;
        std::uint32_t maxDepth_ = defaultMaxDepth;
        std::uint32_t maxTokens_ = defaultMaxTokens;
        std::uint32_t depth_ = 0;
        std::uint32_t tokens_ = 0;
    };
}

#endif
