# Regression corpus

These transcripts are checked by `scripts/check_transcripts.py`, the same way the
examples in [README.md](../README.md) are. The README shows how TinyP is *used*;
this file pins down the edges that documentation would only clutter -- operator
aliases, error positions, comparison semantics, and the guards around pathological
input.

Add a case by writing the command with a `$ ` prompt and pasting its real output
underneath. Run `ctest --test-dir build` to confirm it holds.

Note: cases here pass at most one variable. The `vars:` listing iterates an
unordered map, so with two or more the order is not guaranteed across platforms.

## Boolean structure and NOT

`NOT` binds tighter than `AND`, and takes a term, a phrase or a parenthesised group.

```bash
$ echo "NOT nation" | ./tinyp_tool query
normalized input: (NOT nation)
$ echo "NOT (freedom OR liberty)" | ./tinyp_tool query
normalized input: (NOT (freedom OR liberty))
$ echo "christ AND (jesus OR messiah)" | ./tinyp_tool query
normalized input: (christ AND (jesus OR messiah))
$ echo "\"jesus christ\"" | ./tinyp_tool query
normalized input: "jesus christ"
$ echo "2024" | ./tinyp_tool query
normalized input: 2024
```

## Wildcards

Wildcard characters stay inside the term; a descending class such as `[e-a]` is left alone as literal class contents.

```bash
$ echo "fr[e-i]*" | ./tinyp_tool query
normalized input: fr[e-i]*
$ echo "[fg]ree" | ./tinyp_tool query
normalized input: [fg]ree
$ echo "*[ms]" | ./tinyp_tool query
normalized input: *[ms]
$ echo "fr[e-a]edom" | ./tinyp_tool query
normalized input: fr[e-a]edom
```

## Proximity operators and their aliases

Every ordered form normalises to `P` or `P/n`, and operators are case-insensitive.

```bash
$ echo "one P/3 four" | ./tinyp_tool query
normalized input: (one P/3 four)
$ echo "one P four" | ./tinyp_tool query
normalized input: (one P four)
$ echo "one followed four" | ./tinyp_tool query
normalized input: (one P four)
$ echo "one ordered/3 four" | ./tinyp_tool query
normalized input: (one P/3 four)
$ echo "jesus w/3 christ" | ./tinyp_tool query
normalized input: (jesus W/3 christ)
$ echo "\"jesus christ\" W/5 nazareth" | ./tinyp_tool query
normalized input: ("jesus christ" W/5 nazareth)
```

## Operator words used as ordinary terms

An alias word with nothing to its right is a term, joined by the implicit `AND`. Field names behave the same way when no operator follows.

```bash
$ echo "p" | ./tinyp_tool query
normalized input: p
$ echo "followed" | ./tinyp_tool query
normalized input: followed
$ echo "ordered" | ./tinyp_tool query
normalized input: ordered
$ echo "a p OR b" | ./tinyp_tool query
normalized input: ((a AND p) OR b)
$ echo "name" | ./tinyp_tool query
normalized input: name
$ echo "date water" | ./tinyp_tool query
normalized input: (date AND water)
```

## Date predicates

All the field spellings, every operator, and both range forms.

```bash
$ echo "date = 2024-01-15" | ./tinyp_tool query
normalized input: (date = "2024-01-15")
$ echo "date:2024-01-15" | ./tinyp_tool query
normalized input: (date = "2024-01-15")
$ echo "modified >= 2024-01-16" | ./tinyp_tool query
normalized input: (modified >= "2024-01-16")
$ echo "modified>=2024-01-16" | ./tinyp_tool query
normalized input: (modified >= "2024-01-16")
$ echo "date <> 2024-01-15" | ./tinyp_tool query
normalized input: (date <> "2024-01-15")
$ echo "date : 2024-01-15 : 2024-01-16" | ./tinyp_tool query
normalized input: ((date >= "2024-01-15") AND (date <= "2024-01-16"))
```

## Filename and path predicates

`:` means `=`, and the same wildcards as terms are accepted.

```bash
$ echo "fname = alpha-report.txt" | ./tinyp_tool query
normalized input: (fname = "alpha-report.txt")
$ echo "fname:*.log" | ./tinyp_tool query
normalized input: (fname = "*.log")
$ echo "fname:[ab]eta-notes.log" | ./tinyp_tool query
normalized input: (fname = "[ab]eta-notes.log")
$ echo "fname <> alpha-report.txt" | ./tinyp_tool query
normalized input: (fname <> "alpha-report.txt")
$ echo "path:*reports/alpha-report.txt" | ./tinyp_tool query
normalized input: (path = "*reports/alpha-report.txt")
```

## Numeric predicates

A bare comparison targets the implicit field `number`; a leading `+` is accepted.

```bash
$ echo "> 24" | ./tinyp_tool query
normalized input: (number > 24)
$ echo "> +24" | ./tinyp_tool query
normalized input: (number > +24)
$ echo "<=5" | ./tinyp_tool query
normalized input: (number <= 5)
$ echo "<> 15" | ./tinyp_tool query
normalized input: (number <> 15)
$ echo "10 : 20" | ./tinyp_tool query
normalized input: ((number >= 10) AND (number <= 20))
```

## Query parse errors

`AND` and `OR` are operators and never fall back to terms, unlike the proximity aliases above.

```bash
$ echo "(a OR b" | ./tinyp_tool query
parse error: 2:1: expected ")" instead of end of string
$ echo "jesus AND" | ./tinyp_tool query
parse error: 2:1: expected term, phrase, predicate or "(" instead of end of string
$ echo "" | ./tinyp_tool query
parse error: 2:1: expected term, phrase, predicate or "(" instead of end of string
$ echo "> abc" | ./tinyp_tool query
parse error: 1:3: expected number instead of identifier(abc)
$ echo "\"unterminated" | ./tinyp_tool query
parse error: 2:1: '"' expected
$ echo "AND a" | ./tinyp_tool query
parse error: 1:1: expected term, phrase, predicate or "(" instead of identifier(AND)
$ echo "OR" | ./tinyp_tool query
parse error: 1:1: expected term, phrase, predicate or "(" instead of identifier(OR)
$ echo "a AND OR b" | ./tinyp_tool query
parse error: 1:7: expected term, phrase, predicate or "(" instead of identifier(OR)
```

## String repetition bounds

`string * n` is guarded in both directions: an empty operand must not loop, and an oversized result must be an error rather than a failed allocation.

```bash
$ echo "\"ab\" * 3" | ./tinyp_tool formula
normalized input: ("ab" * 3)
eval result: str(ababab)
$ echo "\"\" * 100000000000000000" | ./tinyp_tool formula
normalized input: ("" * 100000000000000000)
eval result: str()
$ echo "\"a\" * 100000000000000000" | ./tinyp_tool formula
normalized input: ("a" * 100000000000000000)
eval error: 1:1: string repetition result is too large
$ echo "\"abc\" * 2.5" | ./tinyp_tool formula
normalized input: ("abc" * 2.5)
eval error: 1:1: string repetition count must be a non-negative integer
$ echo "\"abc\" * -1" | ./tinyp_tool formula
normalized input: ("abc" * (0 - 1))
eval error: 1:1: string repetition count must be a non-negative integer
```

## Unary sign on a string

Unary `+` and `-` desugar to `(0 + x)` and `(0 - x)`, so on a string operand they diverge: `0 + string`
is concatenation, which is what the README's "banana" example relies on (`"ba"++"aa"` is `"ba" + (+"aa")`),
while `0 - string` has no meaning and is an error. The asymmetry is deliberate and pinned here so it is not
"fixed" into a break of the documented example.

```bash
$ echo "+\"abc\"" | ./tinyp_tool formula
normalized input: (0 + "abc")
eval result: str(0abc)
$ echo "-\"abc\"" | ./tinyp_tool formula
normalized input: (0 - "abc")
eval error: 1:1: num(0) - str(abc) - operation not supported
```

## Recursion and size limits

Every one of these inputs used to be a SIGSEGV: the grammars are recursive descent, and nothing bounded how
deep the recursion or the resulting tree could get. Two independent limits now apply, because neither bounds
the other — nesting drives parser recursion, while a long flat chain leaves recursion shallow but builds a
tree one level deep per term, later walked recursively by the evaluator, the printer, and the `unique_ptr`
destructor chain.

The exact boundaries are pinned here deliberately: these are the numbers an embedder raising the limits with
`setMaxDepth` / `setMaxTokens` is trading against.

Nesting is measured in grammar recursion levels, so `n` parentheses reach `n + 1` levels — 499 is the deepest
that parses:

```bash
$ python3 -c "print('('*499 + '1' + ')'*499)" | ./tinyp_tool formula
normalized input: 1
eval result: num(1)
$ python3 -c "print('('*500 + '1' + ')'*500)" | ./tinyp_tool formula
parse error: 1:501: expression nested too deeply (more than 500 levels)
$ python3 -c "print('NOT '*501 + 'a')" | ./tinyp_tool query
parse error: 1:2001: expression nested too deeply (more than 500 levels)
```

A flat chain is bounded by token count instead. `Eos` is never charged, so an expression that fits the budget
exactly is not rejected at the last step:

The accepted case prints a fully-parenthesized normalized form thousands of characters wide, so only its last
line is compared:

```bash
$ python3 -c "print('+'.join(['1']*4999))" | ./tinyp_tool formula | tail -1
eval result: num(4999)
$ python3 -c "print('+'.join(['1']*5001))" | ./tinyp_tool formula
parse error: 1:10001: expression too large (more than 10000 tokens)
```

## Filter comparison semantics

Mixed operand types and NaN are both unordered, so only `<>` holds. Strings compare lexically.

```bash
$ echo "1 = 1" | ./tinyp_tool filter
normalized input: (1 = 1)
eval result: true
$ echo "\"a\" < 5" | ./tinyp_tool filter
normalized input: ("a" < 5)
eval result: false
$ echo "\"a\" <> 5" | ./tinyp_tool filter
normalized input: ("a" <> 5)
eval result: true
$ echo "0 / 0 = 0 / 0" | ./tinyp_tool filter
parse error: 1:3: expected operator(=) operator(<) operator(>) operator(<=) operator(>=) operator(<>) instead of operator(/)
$ echo "0 / 0 <> 0 / 0" | ./tinyp_tool filter
parse error: 1:3: expected operator(=) operator(<) operator(>) operator(<=) operator(>=) operator(<>) instead of operator(/)
$ echo "\"abc\" < \"abd\"" | ./tinyp_tool filter
normalized input: ("abc" < "abd")
eval result: true
$ echo "\"abc\" >= \"abd\"" | ./tinyp_tool filter
normalized input: ("abc" >= "abd")
eval result: false
$ echo "1 = +5" | ./tinyp_tool filter
normalized input: (1 = 5)
eval result: false
```

## Error positions

Lines and columns are 1-based and anchor at the token's first character, whatever the token type; end-of-input points one past the last character.

```bash
$ echo "abc1" | ./tinyp_tool formula
normalized input: abc1
eval error: 1:1: variable "abc1" not defined
$ echo " abc1" | ./tinyp_tool formula
normalized input: abc1
eval error: 1:2: variable "abc1" not defined
$ echo "  abc1" | ./tinyp_tool formula
normalized input: abc1
eval error: 1:3: variable "abc1" not defined
$ echo "1 2" | ./tinyp_tool formula
parse error: 1:3: expected end of string instead of number(2)
$ echo "\"x\" \"y\"" | ./tinyp_tool formula
parse error: 1:5: expected end of string instead of literal(y)
$ printf '1 +\n  abc1' | ./tinyp_tool formula
normalized input: (1 + abc1)
eval error: 2:3: variable "abc1" not defined
$ printf '(1 +\n 2\n' | ./tinyp_tool formula
parse error: 3:1: expected ")" instead of end of string
$ printf 'a AND\n   AND b\n' | ./tinyp_tool query
parse error: 2:4: expected term, phrase, predicate or "(" instead of identifier(AND)
```

## Sample input files

The files copied next to the binary at build time.

```bash
$ ./tinyp_tool formula < ./formula1.txt
normalized input: ((((123 + (2344 / (0 - 123))) * ((((0 - 9123.55) + 123) - (5.656 * 9.655)) - (0 - 56))) / (((1 + 677) - 1212) + (0 - 2))) + 12.345)
eval result: num(1757.4949169366578)
$ ./tinyp_tool formula < ./formula2.txt
normalized input: (("abc" + (2344 / (0 - 123))) + (((1 + "def") + 1212) + (0 - 2)))
eval result: str(abc-19.0569105691056931def1212-2)
$ ./tinyp_tool formula < ./formula3.txt
normalized input: (((((((var1 / (0 - 100.045)) + ("abc" * var1)) + (var2 / var1)) + ("abc" * var1)) + (var2 / var1)) + ("abc" * var1)) + (var2 / var1))
eval error: 1:7: variable "var1" not defined
$ ./tinyp_tool filter < ./filter1.txt
normalized input: (((abc1 > 12.34) & (abc2 < 90000.0)) | (abc1 = abc2))
eval error: 1:3: variable "abc1" not defined
$ ./tinyp_tool query < ./query1.txt
normalized input: ((freedom OR liberty) AND (NOT "united nations"))
$ ./tinyp_tool query < ./query2.txt
normalized input: (("jesus christ" W/5 nazareth) AND (date >= "2024-01-01"))
```

## Command line handling

An unknown or missing mode is rejected before anything is read.

```bash
$ ./tinyp_tool badmode
Specify "filter", "formula" or "query"
$ ./tinyp_tool
Usage: ./tinyp_tool filter|formula|query var=value @var=value ...
```

A malformed variable argument is rejected rather than ignored. Skipping it used to make a typo
indistinguishable from a variable that was never passed, with the failure surfacing later as an unrelated
"variable not defined".

```bash
$ echo "1" | ./tinyp_tool formula badarg
expected "name=value" or "@name=value", got "badarg"
$ echo "1" | ./tinyp_tool formula @=x
variable name is empty in "@=x"
```

