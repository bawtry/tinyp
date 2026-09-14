# AGENTS.md

This file provides guidance to coding agents when working with code in this repository.

Ask only when missing information would materially change the result.

## Important

Richard owns this repository (`github.com:bawtry/tinyp.git`); agents may branch, commit, and open pull requests
here. Work goes on a branch and reaches `master` through a PR — agents do not commit to `master` directly.

An earlier revision of this file stated the opposite, on the premise that Richard did not own the repo. That was
out of date and Richard corrected it on 2026-08-06.

## Project

TinyP is a small LALR(1) recursive-descent parser library for math formulas (`-(3 + 7) * 90 / 200.123`), filter expressions (`(a >= 12 & c <> -56) | a > c`), and full-text search queries (`(freedom OR liberty) W/5 nation AND fname:*.txt`). Pure C++23, no third-party dependencies. It builds a static library (`tinyp`) and a demo CLI (`tinyp_tool`).

## Build and Run

Two build systems cover the same sources, and both are expected to keep working. CMake is the primary one — out-of-source build in `build/`, binaries in `build/out/bin/`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

Nothing in the CMake files touches `CMAKE_BUILD_TYPE` or the per-config flag variables, so all four stock
configurations pass straight through — but there is no default, and omitting `-DCMAKE_BUILD_TYPE` builds with
neither an optimization level nor `NDEBUG`. The build type is deliberately not forced in `CMakeLists.txt`:
`set(... CACHE STRING "" FORCE)` would override an embedding project's choice and quietly undo a deliberate
`-DCMAKE_BUILD_TYPE=Debug`.

The `Makefile` is a direct GNU Make build of the same static library and tool, for when configuring CMake is not worth it. It keeps its output away from CMake's: objects and depfiles in `.make/`, binaries in `out/bin/`, library in `out/lib/`.

```bash
make -j                 # builds out/lib/libtinyp.a and out/bin/tinyp_tool
make test               # README and regression transcripts
make clean              # removes .make/ and out/ only
```

`CXXFLAGS` defaults to `-O2` via `?=`, so `make CXXFLAGS='-O0 -g'` replaces it; the `-std=c++23 -MMD -MP` that
follows is an `override +=` and survives regardless, since the depfiles and the language standard are not the
caller's to drop.

Warnings are `WARNFLAGS ?= -Wall -Wextra`, deliberately a separate variable rather than part of the `CXXFLAGS`
default — otherwise overriding the optimization level would silently drop the warnings too. `WARNFLAGS` is
appended after `$(CXXFLAGS)`, so it wins any conflict with a caller-supplied `-W` flag; suppressing a warning
means extending the variable (`make WARNFLAGS='-Wall -Wextra -Wno-unused-parameter'`), not passing `-Wno-` via
`CXXFLAGS`. CMake gets the same two flags from a directory-scoped `add_compile_options` in the top-level
`CMakeLists.txt`, which reaches `tinyp` and `tinyp_tool` and no further — an embedding project keeps its own
warning configuration. Both are the GCC/Clang spelling; the project targets Linux and does not attempt MSVC.

Both builds are warning-clean at `-Wall -Wextra` as of this writing. Keep them that way.

Neither build globs. Two plain-text lists are the single source of truth, read by both:

- `tinyp/sources.list` — the library's `.cpp` files, consumed by `file(STRINGS)` in `tinyp/CMakeLists.txt` and by `LIB_SOURCES` in the `Makefile`.
- `tinyp_tool/runtime.list` — the sample inputs copied next to the binary, consumed by the `configure_file` loop in `tinyp_tool/CMakeLists.txt` and by `RUNTIME_FILES` in the `Makefile`.

Adding a source or a sample input therefore means editing one list, not two build files. The format is deliberately dumb: one path per line, relative to the directory holding the list, no comments or blank lines — so neither build system has to parse the other's syntax. The Makefile prefixes the directory itself (`$(addprefix tinyp/,...)`) because CMake wants the bare names. `tinyp_tool`'s own `main.cpp` stays inline in both builds; a one-entry list would be more ceremony than the duplication it removes.

Each `CMakeLists.txt` adds its list to `CMAKE_CONFIGURE_DEPENDS`, since `file(STRINGS)` is not a dependency on its own — without that, editing a list would leave the generated build files stale until the cache was discarded. Make re-reads the `Makefile` on every invocation, so it needs no equivalent. The Makefile reads the lists with `$(file <)`, which requires GNU Make 4.2+; `$(shell cat ...)` is the drop-in replacement if a 3.81 Make (such as stock macOS `/usr/bin/make`) ever has to build this.

`.gitignore` covers the generated trees of both: `/build/`, `/.make/`, and `/out/`.

Run the tool (reads the expression from stdin):

```bash
echo "-(3 + 7) * 90 / 200.123" | ./build/out/bin/tinyp_tool formula
echo "(a >= 12 & c <> -56) | a > c" | ./build/out/bin/tinyp_tool filter a=1 c=2
echo "(freedom OR liberty) AND NOT \"united nations\"" | ./build/out/bin/tinyp_tool query
```

Variables are passed as `name=value` (numeric) or `@name=value` (string). Sample inputs (`formula1.txt` etc.) are copied next to the binary at build time.

There is no unit-test suite or lint configuration. What does exist is `scripts/check_transcripts.py`, which executes every `$`-prefixed transcript in a markdown file and diffs the result against the documented output. Two CTest tests drive it:

- `readme_examples` — `README.md`, keeping the documentation truthful.
- `regression_cases` — `tests/regression.md`, the corpus of edges the README leaves out: operator aliases, error positions, filter comparison semantics (mixed types, NaN), the string-repetition guards, and CLI misuse.

```bash
cmake --build build && ctest --test-dir build --output-on-failure
scripts/check_transcripts.py -v                      # both files, listing each transcript
scripts/check_transcripts.py --file tests/regression.md
```

`--bindir` defaults to `build/out/bin`, the CMake location, so invoking the script directly after a Makefile-only build reports a missing tool. Pass `--bindir out/bin`, or just use `make test`, which does it.

It exits non-zero on any mismatch and reports `<file>:<line>` plus a diff. Run it after changing the grammars, the printer, or error messages: a changed normalized form or error position shows up here first. Fix the code or update the transcript, whichever is actually wrong.

Adding a regression case means writing the command with a `$ ` prompt in `tests/regression.md` and pasting its real output underneath — there is no separate golden file to regenerate.

Three things to know when editing either file: a fenced block whose lines start with `$ ` is executed (write plain command blocks, as the build instructions do, to opt out); transcripts run with the working directory set to the built binary, so they invoke `./tinyp_tool`; and the `vars:` listing iterates an `unordered_map`, so a transcript passing two or more variables may order them differently on another platform. `tests/regression.md` therefore passes at most one; `README.md` has two such examples predating this.

CTest does not build first — `ctest` alone against a stale or absent binary reports the missing tool rather than a grammar failure. (`make test` does not have this trap; it depends on `all`.) Registration is behind `TINYP_BUILD_TESTING`, which defaults off when TinyP is embedded via `add_subdirectory`, and is skipped entirely when no Python 3 interpreter is found.

Beyond that, verify by building and running `tinyp_tool` against fresh expressions of your own.

## Architecture

Public headers live in `include/TinyP/`, implementations in `tinyp/`, and the CLI in `tinyp_tool/main.cpp`. The pipeline is: **Lexer → Parser → Expr AST → ExprVisitor** (print or evaluate).

- **Error handling** (`Error.h`): `Result<T>` is `std::expected<T, Error>`; an `Error` carries a message plus line/column. All fallible operations return `Result` — no exceptions. Numeric parsing helpers (`parseNumber`, etc.) also live here.
- **Lexer** (`Lexer.h/.cpp`): streams `Token`s (Id, Number, Literal, Op, LeftBr, RightBr, Eos) from a `std::istream`, tracking line/column for error reporting. Lines and columns are 1-based and anchor at the token's first character (Eos points one past the last character). `getChar()` reports the position of the character it just consumed, so scanners that push a character back before reading — `getRun`, `getNumber` — must record the position *after* consuming the first character, or the token lands a column short. `getNextToken()` is virtual; `QueryLexer` (`QueryLexer.h/.cpp`) overrides it with search-query token rules (wildcards/hyphens/slashes stay inside terms, `:` is an operator, `& | + - * /` are not).
- **Parser** (`Parser.h/.cpp`): base class holding the lexer (polymorphically, via `unique_ptr`; a protected constructor accepts a custom lexer) and a single lookahead token, with a `match(type, values)` primitive. Two limits keep pathological input from exhausting the stack, and neither bounds the other: `maxDepth` (500) caps grammar recursion, guarded by the RAII `DepthGuard` at each production that can re-enter the grammar — `FormulaParser::expr`, `FilterParser::expr`, `QueryParser::primary` and `QueryParser::notExpr`; `maxTokens` (10000) caps input size, charged in the single `advance()` choke point. The token cap is what bounds *tree* depth: left-associative chains are parsed iteratively, so `1+2+3+…` leaves recursion flat while building a tree one level per term, later walked recursively by `ExprEval`, `ExprPrinter` and the `unique_ptr` destructor chain in `~ExprOp` — which no visitor can guard. Both are raisable via `setMaxDepth`/`setMaxTokens`. `tests/regression.md` pins the exact boundaries. The grammars are subclasses whose methods map one-to-one to BNF productions (the BNF is documented in comments at the top of each header):
  - `FormulaParser` — arithmetic with `+ - * /`, unary sign, parentheses, numbers, string literals, variables.
  - `FilterParser` — comparisons (`= < > <= >= <>`) combined with `&`/`|`.
  - `QueryParser` — bawtftr/ModernAsciiIndex search queries: terms (wildcards allowed), quoted phrases, case-insensitive `AND`/`OR`/`NOT` (adjacency implies `AND`), proximity `W/n`/`P/n`/`P` plus `followed*`/`ordered` aliases, and date/filename/numeric predicates. Ranges desugar to `>=`/`<=` pairs, `:` equality to `=`, bare numeric predicates compare the implicit field `number`; terms become `ExprVar`, phrases/dates/patterns/numbers become `ExprConst`. Parse-only — evaluation would need a search index.
- **AST** (`Expr.h`, `ExprVisitor.h`): four node types — `ExprConst` (numeric constants keep both the original spelling in `data()` — used for printing — and the parsed `double` in `number()`; string constants use a separate constructor; the `ExprConst::Computed` tag makes a numeric constant with no spelling of its own, rendering it on the first `data()` call, which is what evaluation produces for intermediate results since almost none are ever printed — the lazy fill uses a `mutable` member and is not thread safe), `ExprVar`, `ExprOp` (binary, with op as string), `ExprNot` (unary negation, query grammar only). Nodes are `unique_ptr`-held (`ExprPtr` aliases in `ExprVisitor.h`; the tree is single-owner) and use classic visitor double-dispatch via `accept()`, which is `const` and passes nodes to visitors as `const` references.
- **Visitors**: `ExprPrinter` prints the fully-parenthesized normalized form. `ExprEval` is the evaluator base (handles consts and variable lookup from its `Vars` map, accumulates a `Result<ExprConstPtr>` in `res_`). `Vars` maps a name to an `ExprEval::Var` — spelling, parsed `double`, and an `isNumeric` flag — so a numeric variable is converted once at bind time rather than on every occurrence of every evaluation. `vars_` is non-const and `setVars` re-binds in place, so one evaluator can be reused across many rows instead of being rebuilt (which re-copied and re-hashed the whole map); `FormulaEval` and `FilterEval` override `visitExprOp` for arithmetic vs. relational/boolean semantics. Filter results are "0"/"1" consts.

Unary minus/plus is desugared at parse time into `(0 - x)` / `(0 + x)` — there is no unary arithmetic AST node (`ExprNot` exists, but only the query grammar produces it; `ExprEval` reports an error if it meets one).

To extend: new syntax means a new `Parser` subclass (or new productions), new node types require touching `Expr.h`, `ExprVisitor.h`, and every visitor; new behaviors over the existing AST only need a new `ExprVisitor` implementation.

## Conventions

- Include guards (`_TINYP_*_H_`), not `#pragma once`; headers include what they use.
- 4-space indent, `camelCase` methods, trailing-underscore private members, `TinyP` namespace.
- AST node members are `const`; accessors are `inline` one-liners in headers. `Token`'s members are deliberately *not* const — `Parser` moves tokens into and out of the lookahead and needs them assignable. (This line used to claim tokens were const too, which was never true.) Note the `const` on `ExprVar::name_` and `ExprOp::op_` also suppresses those nodes' move constructors; that costs nothing while nodes only ever live behind `ExprPtr`, which is the case today.
- The base classes are extension points and must not be `final`: `Lexer`, `Parser`, `ExprVisitor`, `ExprEval`, `Expr`. Marking any AST node or visitor `final` would buy no devirtualization anyway — `accept()` is always called through `Expr`/`ExprPtr`, and `visitExprX` is dispatched from inside `accept` through `ExprVisitor&`, so the concrete type is never visible at the call site.
- `Parser` is a base for code reuse, not a polymorphic interface: it has no virtual functions and its destructor is protected and non-virtual, so deleting through a `Parser*` is a compile error rather than UB. Keep it that way — the shared leaf productions (`varExpr`, `literalConst`, `numberConst`) are concrete for the same reason. `Lexer` and `ExprVisitor`, which *are* polymorphic, have copy suppressed to prevent slicing.
- Fallible operations return `Result<T>`, including `Result<void>` for the ones that only report success or failure (`Parser::init`, `match`, `checkDepth`, `advance`). Do not reintroduce a bare `Error` return: `Error::operator bool` reports an empty message, so an `Error` built without one would silently read as success.
