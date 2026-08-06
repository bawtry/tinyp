TinyParser (https://github.com/Sheph/tinyp)
=========================

![mit license][img_license]

[img_license]: https://img.shields.io/badge/license-MIT-lightgrey.svg

### 1. About
-------------------

This is a tiny [LALR(1)](https://en.wikipedia.org/wiki/LALR_parser) parser for math formulas (such as e.g. `-(3 + 7) * 90 / 200.123`).

"write a math formula parser" is a common coding interview task and in general, something similar may come handy in day-to-day work,
e.g. writing a simple [DSL](https://en.wikipedia.org/wiki/Domain-specific_language) like e.g. [wireshark filter expressions](https://wiki.wireshark.org/DisplayFilters).

Sure, you can use `flex` / `bison` / `llvm` whatever, but for some simple tasks this is an overkill.

The thing is, almost every time I see people do this it's some kind of overly complicated thing with tons of code, some crazy stack-based state machines or whatever.
Here I want to show how simple this task actually is, the code in this repo:

* Pure standard C++23, no third-party dependencies
* Can parse any kind of math formula, e.g. `-(3 + 7) * 90 / 200.123`
* Provides error reporting with line and column numbers, e.g. `parse error: 1:5: expected ")" instead of end of string`
* Supports variables, e.g. `myvar1 * (123 + myvar2)` where `myvar1` and `myvar2` are variables defined outside of formula
* Supports both numbers and string literals, e.g. `("abc" + "hello \" world") * 12 + "test"` also works
* Has "pretty-printer" that can print a parsed expression in "normalized form"
* Bonus! Besides parsing math formulas there's a parser for simple "filter expressions", e.g. `(a >= 12 & c <> -56) | a > c`
* Bonus 2! There's also a parser for full-text search queries, e.g. `(freedom OR liberty) W/5 nation AND fname:*.txt`, with phrases,
  wildcards, `AND` / `OR` / `NOT`, proximity operators and date / filename / numeric predicates

And it's all done with very little code that's very simple. e.g. parsing code is basically [BNF](https://en.wikipedia.org/wiki/Backus%E2%80%93Naur_form) translated into C++:

* [TinyP::FormulaParser](include/TinyP/FormulaParser.h)
* [TinyP::FilterParser](include/TinyP/FilterParser.h)
* [TinyP::QueryParser](include/TinyP/QueryParser.h)

Inspite of their simplicity, LALR(1) parsers are pretty powerful, they can be used to parse langugaes such as `C`, `Lua` and `Java`. This particular code base can
be easily extended to support more complicated DSLs.

[TinyP::Expr](include/TinyP/Expr.h) and [TinyP::ExprVisitor](include/TinyP/ExprVisitor.h) can be extended to support
more complicated expressions.

One can come up with more `TinyP::ExprVisitor` implementations that can do more besides [pretty-printing](include/TinyP/ExprPrinter.h) and
[evaluating](include/TinyP/FormulaEval.h) expressions and so on.

### 2. Build
-------------------

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

CMake has no default build type, so omitting `-DCMAKE_BUILD_TYPE` gives you an unoptimized build with no
`NDEBUG`. Pass `Debug`, `RelWithDebInfo`, or `MinSizeRel` instead as needed.

or, to build the same static library and command-line tool directly with GNU Make:

```bash
make -j
```

which defaults to `-O2`; override it wholesale with `make CXXFLAGS='-O0 -g'`.

Both builds compile with `-Wall -Wextra` and are clean at those settings. The Makefile keeps them in their own
`WARNFLAGS` variable so that overriding `CXXFLAGS` does not drop them — to relax one, extend the variable
(`make WARNFLAGS='-Wall -Wextra -Wno-unused-parameter'`).

every example below is checked against the real output, so if you change the code you can tell straight away
whether the docs still hold:

```bash
ctest --test-dir build --output-on-failure
```

For the Makefile build, run the equivalent checks with `make test`.

that runs [scripts/check_transcripts.py](scripts/check_transcripts.py), which you can also call directly (`-v`
lists every example it checks). It covers the examples below plus a larger corpus of edge cases in
[tests/regression.md](tests/regression.md).

### 3. Run
-------------------

cd into `build/out/bin` (or `out/bin` after `make`) and run e.g.:

```bash
echo "-(3 + 7) * 90 / 200.123" | ./tinyp_tool formula
```

or:

```bash
echo "(a >= 12 & c <> -56) | a > c" | ./tinyp_tool filter a=1 c=2
```

or a search query (parse + normalize only, evaluation would need an index):

```bash
echo "(freedom OR liberty) AND NOT \"united nations\"" | ./tinyp_tool query
```

you can use files as input e.g.:

```bash
cat ./formula1.txt | ./tinyp_tool formula
```

you can use numeric and string variables e.g.:

```bash
echo "(2 + var1) * var2" | ./tinyp_tool formula @var1=test var2=3
```

### 4. Examples
-------------------

some formula:
```bash
$ echo "(1.34 * -2 / 12.3) * 97.45 - 111.123" | ./tinyp_tool formula
normalized input: ((((1.34 * (0 - 2)) / 12.3) * 97.45) - 111.123)
eval result: num(-132.3560081300813)
```

multiply string:
```bash
$ echo "\"test\" * -(-((6)))" | ./tinyp_tool formula
normalized input: ("test" * (0 - (0 - 6)))
eval result: str(testtesttesttesttesttest)
```

javascript [banana](https://gomakethings.com/banana/) (well, not exactly 😄):

```bash
$ echo "\"ba\"++\"aa\"" | ./tinyp_tool formula
normalized input: ("ba" + (0 + "aa"))
eval result: str(ba0aa)
```

more like javascript [banana](https://gomakethings.com/banana/) 😄:
```bash
$ echo "\"ba\"+0/0+\"a\"" | ./tinyp_tool formula
normalized input: (("ba" + (0 / 0)) + "a")
eval result: str(ba-nana)
```

parse error:
```bash
$ echo "(1.34 * -  -2 / 12.3) * 97.45 - 111.123" | ./tinyp_tool formula
parse error: 1:12: expected number instead of operator(-)
```

eval error:
```bash
$ echo "5 + \"A\"*v1*\"B\"" | ./tinyp_tool formula v1=5
vars:
v1=num(5)
normalized input: (5 + (("A" * v1) * "B"))
eval error: 1:5: str(AAAAA) * str(B) - operation not supported
```

some vars:
```bash
$ echo "5+var1*var2+6" | ./tinyp_tool formula var1=6 var2=5
vars:
var2=num(5)
var1=num(6)
normalized input: ((5 + (var1 * var2)) + 6)
eval result: num(41)
```

now let's just change type of `var1` 😄:
```bash
$ echo "5+var1*var2+6" | ./tinyp_tool formula @var1=6 var2=5
vars:
var2=num(5)
var1=str(6)
normalized input: ((5 + (var1 * var2)) + 6)
eval result: str(5666666)
```

### 5. Search query examples
-------------------

`query` mode parses full-text search queries: terms, quoted phrases, wildcards, `AND` / `OR` / `NOT`,
proximity operators, and date / filename / numeric predicates. Operators are case-insensitive.

Unlike `formula` and `filter`, this mode only parses and normalizes — actually running a query needs a
search index, which TinyP doesn't have. The grammar is written out as BNF at the top of
[TinyP::QueryParser](include/TinyP/QueryParser.h).

Precedence, loosest first: `OR`, then `AND` (written out or implied by adjacency), then the proximity
operators, then `NOT`, then terms, phrases, predicates and parentheses.

adjacent terms imply `AND`:
```bash
$ echo "jesus christ" | ./tinyp_tool query
normalized input: (jesus AND christ)
```

`NOT` is a unary prefix operator, and phrases go in double quotes:
```bash
$ echo "press AND NOT \"united nations\"" | ./tinyp_tool query
normalized input: (press AND (NOT "united nations"))
```

parentheses group as you'd expect:
```bash
$ echo "(freedom OR liberty) AND nation" | ./tinyp_tool query
normalized input: ((freedom OR liberty) AND nation)
```

terms can contain wildcards — `*`, `?` and character classes — which stay inside the term:
```bash
$ echo "chr[iy]st AND fr?edom AND fre*" | ./tinyp_tool query
normalized input: ((chr[iy]st AND fr?edom) AND fre*)
```

`W/n` is unordered proximity ("within n tokens, either direction"):
```bash
$ echo "jesus W/3 christ" | ./tinyp_tool query
normalized input: (jesus W/3 christ)
```

proximity operands aren't limited to single terms:
```bash
$ echo "(freedom OR liberty) W/5 nation" | ./tinyp_tool query
normalized input: ((freedom OR liberty) W/5 nation)
```

`P/n` is ordered proximity, and it has a pile of aliases (`followed/n`, `followed_by/n`, `ordered/n`, ...)
which all normalize to the same thing:
```bash
$ echo "one followed_by/3 four" | ./tinyp_tool query
normalized input: (one P/3 four)
```

those alias words are still ordinary search terms when they aren't sitting between two operands:
```bash
$ echo "press p" | ./tinyp_tool query
normalized input: (press AND p)
```

date predicates accept several field spellings (`date`, `modified`, `mtime`, ...); `low:high` ranges
desugar into a pair of comparisons:
```bash
$ echo "date:2024-01-01:2024-12-31" | ./tinyp_tool query
normalized input: ((date >= "2024-01-01") AND (date <= "2024-12-31"))
```

filename and path predicates take the same wildcards as terms, and `:` means `=`:
```bash
$ echo "path:*sermons/* AND date >= 2024-01-01" | ./tinyp_tool query
normalized input: ((path = "*sermons/*") AND (date >= "2024-01-01"))
```

a bare comparison is a numeric predicate against the implicit field `number`:
```bash
$ echo "freedom AND > 10" | ./tinyp_tool query
normalized input: (freedom AND (number > 10))
```

numeric ranges desugar the same way dates do:
```bash
$ echo "10:20" | ./tinyp_tool query
normalized input: ((number >= 10) AND (number <= 20))
```

all of it together:
```bash
$ echo "fname:*.txt AND (freedom OR liberty) W/5 nation AND date >= 2024-01-01" | ./tinyp_tool query
normalized input: (((fname = "*.txt") AND ((freedom OR liberty) W/5 nation)) AND (date >= "2024-01-01"))
```

queries get the same line/column error reporting as everything else — dates are checked for shape:
```bash
$ echo "date = 2024" | ./tinyp_tool query
parse error: 1:8: expected date (YYYY-MM-DD) instead of number(2024)
```

filename predicates deliberately don't support ordering comparisons:
```bash
$ echo "fname < a.txt" | ./tinyp_tool query
parse error: 1:7: expected operator(=) operator(<>) instead of operator(<)
```

and a proximity operator needs something on both sides:
```bash
$ echo "press W/3" | ./tinyp_tool query
parse error: 2:1: expected search expression after "W/3"
```

there are sample queries next to the binary too:
```bash
$ ./tinyp_tool query < ./query3.txt
normalized input: (((fname = "*.log") AND ((chr* P/3 nazareth) OR fr[e-i]?dom)) AND ((number >= 10) AND (number <= 20)))
```
