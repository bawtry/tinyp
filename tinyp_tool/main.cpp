#include "TinyP/FilterEval.h"
#include "TinyP/FilterParser.h"
#include "TinyP/FormulaEval.h"
#include "TinyP/FormulaParser.h"
#include "TinyP/QueryParser.h"
#include "TinyP/ExprPrinter.h"
#include "TinyP/Error.h"
#include <iostream>
#include <optional>
#include <string_view>

namespace {
    void printNormalized(const TinyP::Expr& expr)
    {
        std::cout << "normalized input: ";
        TinyP::ExprPrinter printer(std::cout);
        expr.accept(printer);
        std::cout << "\n";
    }

    std::optional<TinyP::ExprEval::Vars> parseVars(int argc, char* argv[])
    {
        TinyP::ExprEval::Vars vars;

        for (int i = 2; i < argc; ++i) {
            bool isNumeric = true;
            std::string tmp = argv[i];
            if (!tmp.empty() && tmp[0] == '@') {
                tmp = tmp.substr(1);
                isNumeric = false;
            }
            auto pos = tmp.find_first_of('=');
            if (pos != std::string::npos) {
                auto val = tmp.substr(pos + 1);
                auto name = tmp.substr(0, pos);
                if (isNumeric) {
                    auto number = TinyP::parseNumber(val);
                    if (!number) {
                        std::cerr << "invalid numeric value for \"" << name << "\": " << number.error().msg() << "\n";
                        return std::nullopt;
                    }
                    // 'text' stays the normalized spelling rather than the raw
                    // argument, so "v=1.50" still reports num(1.5) as before.
                    vars[std::move(name)] = {TinyP::formatNumber(number.value()), number.value(), true};
                } else {
                    vars[std::move(name)] = {std::move(val), 0.0, false};
                }
            }
        }

        if (!vars.empty()) {
            std::cout << "vars:\n";
            for (const auto& kv : vars) {
                std::cout << kv.first << "=" << (kv.second.isNumeric ? "num(" : "str(") << kv.second.text << ")\n";
            }
        }

        return vars;
    }

    int runFormula(TinyP::ExprEval::Vars vars)
    {
        auto formula = TinyP::FormulaParser(std::cin).parse();
        if (!formula) {
            std::cerr << "parse error: " << formula.error() << "\n";
            return 1;
        }

        printNormalized(*formula.value());

        TinyP::FormulaEval eval(std::move(vars));
        formula.value()->accept(eval);
        if (!eval.res()) {
            std::cerr << "eval error: " << eval.res().error() << "\n";
            return 1;
        }
        std::cout << "eval result: " << *eval.res().value() << "\n";
        return 0;
    }

    int runFilter(TinyP::ExprEval::Vars vars)
    {
        auto filter = TinyP::FilterParser(std::cin).parse();
        if (!filter) {
            std::cerr << "parse error: " << filter.error() << "\n";
            return 1;
        }

        printNormalized(*filter.value());

        TinyP::FilterEval eval(std::move(vars));
        filter.value()->accept(eval);
        if (!eval.res()) {
            std::cerr << "eval error: " << eval.res().error() << "\n";
            return 1;
        }
        std::cout << "eval result: " << ((eval.res().value()->data() != "0") ? "true" : "false") << "\n";
        return 0;
    }

    // Queries are parsed and normalized only; evaluation needs a search index.
    int runQuery()
    {
        auto query = TinyP::QueryParser(std::cin).parse();
        if (!query) {
            std::cerr << "parse error: " << query.error() << "\n";
            return 1;
        }

        printNormalized(*query.value());
        return 0;
    }
}

int main(int argc, char* argv[])
{
    // The lexer slurps stdin through istreambuf_iterator.  While cin is tied to C
    // stdio, libstdc++ routes that through getc/ungetc one character at a time,
    // and every '<<' on the way out goes through the same layer.  Nothing here
    // mixes std::cout with printf, so the tie buys nothing.
    std::ios::sync_with_stdio(false);

    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " filter|formula|query var=value @var=value ...\n";
        return 1;
    }

    const std::string_view mode = argv[1];

    if (mode == "query") {
        return runQuery();
    }

    if (mode != "filter" && mode != "formula") {
        std::cerr << "Specify \"filter\", \"formula\" or \"query\"\n";
        return 1;
    }

    auto vars = parseVars(argc, argv);
    if (!vars) {
        return 1;
    }

    return (mode == "filter") ? runFilter(std::move(vars.value())) : runFormula(std::move(vars.value()));
}
