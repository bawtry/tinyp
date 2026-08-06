#ifndef _TINYP_PARSER_H_
#define _TINYP_PARSER_H_

#include "TinyP/Lexer.h"
#include <initializer_list>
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
        // For grammars whose token rules differ from the default 'Lexer'.
        explicit Parser(std::unique_ptr<Lexer> lexer);

        // Holds one level of parser recursion for its lifetime.  Construct one at
        // the top of every production that can re-enter the grammar, and return
        // 'check()' when it is non-empty:
        //
        //     DepthGuard guard(*this);
        //     if (auto err = guard.check()) { return std::unexpected(std::move(err)); }
        class DepthGuard
        {
        public:
            explicit DepthGuard(Parser& parser) : parser_(parser) { ++parser_.depth_; }
            ~DepthGuard() { --parser_.depth_; }

            DepthGuard(const DepthGuard&) = delete;
            DepthGuard& operator=(const DepthGuard&) = delete;

            // Empty while there is headroom left.
            [[nodiscard]] Error check() const { return parser_.checkDepth(); }

        private:
            Parser& parser_;
        };

        Error init();

        Error match(Token::Type type, std::initializer_list<std::string_view> values = {});

        // Like 'match', but returns the matched token, moved out of the lookahead.
        [[nodiscard]] Result<Token> consume(Token::Type type, std::initializer_list<std::string_view> values = {});

        // "expected <what> instead of <lookahead>", at the lookahead position.
        [[nodiscard]] Error expectedError(std::string_view what) const;

        inline const Token& lookahead() const { return lookahead_; }

    private:
        [[nodiscard]] Error checkDepth() const;

        // Empty when the lookahead matches; otherwise the "expected ..." diagnostic.
        [[nodiscard]] Error expectLookahead(Token::Type type, std::initializer_list<std::string_view> values) const;

        // Pulls the next token into the lookahead, charging it against 'maxTokens_'.
        // The single place tokens are counted, so no production has to remember to.
        [[nodiscard]] Error advance();

        std::unique_ptr<Lexer> lexer_;
        Token lookahead_;
        std::uint32_t maxDepth_ = defaultMaxDepth;
        std::uint32_t maxTokens_ = defaultMaxTokens;
        std::uint32_t depth_ = 0;
        std::uint32_t tokens_ = 0;
    };
}

#endif
