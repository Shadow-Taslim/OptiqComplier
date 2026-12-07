# Verification Record

## Current Windows backend implementation status

**Date:** 7 December 2026
**Branch:** `feature/backend-and-executable`
**Result:** MinGW build and registered CTest suites **PASS**.

The complete MinGW build succeeded for both independent compiler projects. The
latest CTest run passed **13/13 Mini compiler tests** and **125/125 C++ frontend
tests**. Before adding the dedicated unoptimized executable test, the frontend
suite had passed 124/124; the current count is 125 because the added test
exercises `--exe` without `--optimized`.

Automated CTest coverage includes backend assembly generation, optimized and
unoptimized executable generation and execution, and an executable reading
standard input. The Windows-only executable tests use the backend smoke example
to cover arithmetic, calls, control flow, globals, floating-point output, and
stream input.

Separate manual smoke checks were also run from the built CLI:

```powershell
.\build\cpp-frontend\optiq_cpp.exe --asm .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\manual-verification\backend-smoke.s
.\build\cpp-frontend\optiq_cpp.exe --exe .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\manual-verification\backend-smoke.exe
.\build\manual-verification\backend-smoke.exe
.\build\cpp-frontend\optiq_cpp.exe --exe --optimized .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\manual-verification\backend-smoke-optimized.exe
.\build\manual-verification\backend-smoke-optimized.exe
.\build\cpp-frontend\optiq_cpp.exe --exe .\examples\cpp-subset\09-backend-input.cpp -o .\build\manual-verification\backend-input.exe
"21" | .\build\manual-verification\backend-input.exe
```

Assembly generation succeeded. Both executable variants printed
`answer=42:1.75` and exited with code 42. The input executable read `21`,
printed `42`, and exited with code 0. These manual and automated checks cover
the listed smoke programs only; they do not claim coverage for unsupported
language or runtime features. No TAC verification code or tests were changed.

Exact CTest commands:

```powershell
ctest --test-dir build/compiler-mingw --output-on-failure
ctest --test-dir build/cpp-frontend --output-on-failure
```

## Week 4 AST and Semantic Verification

**Date:** 3 December 2026

**Milestone:** C/C++ AST visitor/ranges, scoped symbols, type checking, semantic diagnostics, and CLI

**Result:** **PASS — 13/13 academic tests and 116/116 C/C++ tests**

**Source base:** `main` commit `c94ce3a02022598296599ec2d98730d471409026`

**Development branch:** `week4-semantic-analysis`; normal commits only, with no force-push or branch deletion.

Before editing, the fresh `main` checkout passed 13/13 academic and 64/64 C/C++
tests. After implementation, `make test` rebuilt both independent projects and
executed every test. The final C/C++ suite contains 18 lexer tests, 40 Week 3
parser/structural tests, 12 Week 4 AST visitor/structure tests, 26 semantic
tests, 10 symbol/scope tests, and 10 CLI tests.

Environment: GNU C++ 12.2.0, Flex 2.6.4, Bison 3.8.2, CMake 3.25.1, Linux.

### Executed command

```sh
make test
```

### Actual results

| Check | Expected | Actual | Result |
| --- | --- | --- | --- |
| Academic regression | All existing tests remain passing | `100% tests passed, 0 tests failed out of 13` | PASS |
| C/C++ regression and Week 4 tests | All lexer/parser/AST/semantic/symbol/CLI tests pass | `100% tests passed, 0 tests failed out of 116` | PASS |
| Bison grammar | No conflicts | Bison completed without conflict warnings | PASS |
| Strict/sanitizer build | No warnings, ASan/UBSan errors, or test failures | Warning-free rebuild; `116/116` tests passed | PASS |
| Valid semantic sample | Exit 0; all frontend stages succeed | `05-semantic-valid.cpp` passed `--check` | PASS |
| Invalid semantic sample | Exit 3; stable located errors | `06-semantic-errors.cpp` emitted `SEM002` and independent errors | PASS |
| AST structure | Actual visitor traversal and ranges | 12/12 structural AST tests passed | PASS |
| Scope and symbols | Global/function/block rules | 10/10 symbol tests passed | PASS |
| Semantic rules | Valid acceptance and coded rejection | 26/26 semantic tests passed | PASS |

No native Windows build was executed. Every new test's input, expected result,
actual result, and status is listed in [week4-completion.md](week4-completion.md).

## Week 3 Parser Verification

**Date:** 28 November 2026

**Milestone:** C/C++ Bison parser, preliminary AST, diagnostics, and CLI

**Result:** **PASS — 13/13 academic tests and 64/64 C/C++ tests**

**Source base:** `main` commit `39473c5f9dbaa8638c3b62f1071bc6d9167cfef5`

**Publication:** Staged normal commits on `main`; no force-push or branch deletion.

Before editing, the fresh `main` archive passed 13/13 academic and 21/21 C/C++
tests. After implementation, `make test` independently rebuilt both projects and
executed every academic and C/C++ test. The C/C++ suite contains 18 lexer tests,
23 positive parser tests, 12 negative parser tests, five structural AST/type/
recovery tests, and six CLI tests.

Environment: GNU C++ 12.2.0, Flex 2.6.4, Bison 3.8.2, CMake 3.25.1, Linux.

### Executed command

```sh
make test
```

### Actual results

| Check | Expected | Actual | Result |
| --- | --- | --- | --- |
| Academic regression | All existing tests remain passing | `100% tests passed, 0 tests failed out of 13` | PASS |
| C/C++ regression and Week 3 tests | All lexer, parser, AST, and CLI tests pass | `100% tests passed, 0 tests failed out of 64` | PASS |
| Bison grammar | No grammar conflicts | Bison completed without conflict warnings | PASS |
| Valid full parser sample | Exit 0; lexer/parser success; AST generated | `03-parser-full.cpp` parsed and its AST was generated | PASS |
| Invalid syntax sample | Located diagnostic; exit 2; no AST | `04-syntax-errors.cpp` rejected at line 2, column 17 | PASS |
| AST structure | Multiplication below addition; assignments right-associative | Both structures inspected by executed tests | PASS |
| Recovery | Bad statement rejected without cascading errors | One diagnostic in the recovery fixture | PASS |

No native Windows build was executed. Every Week 3 test's input, expected result,
actual result, and status is listed in [week3-completion.md](week3-completion.md).

## C/C++ Migration Verification

**Date:** 27 November 2026  
**Milestone:** Week 1 architecture + Week 2 C/C++ lexer  
**Result:** **PASS — 13/13 academic tests and 21/21 C/C++ tests**  
**Verified GitHub branch:** `cpp-migration`  
**Verified GitHub revision:** `ecc360712c8d65c5958e362ccead5792b9eca76a`  
**Academic base:** `academic-baseline` commit
`5179118fbf40a5a9a50a90d31f02651c6e73b7e4`.

The complete branch was downloaded fresh from GitHub after publishing. Both
standalone builds and both complete test suites were executed against that
remote archive.

Environment: GNU C++ 12.2.0, Flex 2.6.4, Bison 3.8.2, CMake 3.25.1, Linux.

### Executed commands

```sh
cmake -S compiler -B build/compiler -DOPTIQ_BUILD_TESTS=ON
cmake --build build/compiler --parallel
ctest --test-dir build/compiler --output-on-failure

cmake -S compiler/cpp-frontend -B build/cpp-frontend -DOPTIQ_CPP_BUILD_TESTS=ON
cmake --build build/cpp-frontend --parallel
ctest --test-dir build/cpp-frontend --output-on-failure
```

### Actual results

| Suite | Expected | Actual | Result |
| --- | --- | --- | --- |
| Academic configure/build | Existing compiler remains independently buildable | Standalone configure/build completed | PASS |
| Academic CTest | Thirteen existing tests pass | `100% tests passed, 0 tests failed out of 13` | PASS |
| C/C++ configure/build | New frontend independently builds with C++17/Flex | Standalone configure/build completed | PASS |
| C/C++ CTest | Eighteen lexer categories plus three CLI tests pass | `100% tests passed, 0 tests failed out of 21` | PASS |
| C/C++ valid sample | Full sample tokenizes with exit 0 | 48 tokens written to `examples/cpp-subset/01-full.tokens.txt`; exit 0 | PASS |
| C/C++ invalid sample | Located diagnostics and exit 2 | Four diagnostics for malformed number, invalid escape, invalid character, unterminated comment; exit 2 | PASS |

No compiler-warning or Bison-conflict output was observed in these executed
builds. No native Windows build was executed; PowerShell instructions are
provided but remain unverified here. Every C/C++ test's input, expected result,
actual result, and status is listed in [week2-completion.md](week2-completion.md).

## Historical Academic Verification

**Date:** 26 November 2026  
**Milestone:** Complete compiler front-end + TAC for the course-specified language  
**Result:** **PASS — clean configure/build, conflict-free grammar, 13/13 automated tests**  
**Verified GitHub revision:** `3525ef2948af4ca7f0fb89209c0bbb4510efa9ac` (`main`)

The tracked compiler sources in a freshly downloaded GitHub archive were compared
with the locally assembled tree before this clean verification. The archive did
not contain generated scanner/parser sources or obsolete SQL fixtures.

## Scope Verified

- Flex lexer: keywords (`int float bool if else while print true false`),
  identifiers, integer/float/boolean literals, all arithmetic, relational, and
  logical operators, delimiters, `//` and `/* */` comments, whitespace
  discarding, and line/column-located lexical errors.
- Bison parser: the full CFG of [language-spec.md](language-spec.md), correct
  precedence/associativity, statement-level error recovery (`error SEMICOLON`
  with `yyerrok`), and verbose multi-error diagnostics.
- AST: typed nodes for all statements and expressions; indented-text and JSON
  printers.
- Symbol table: nested scopes with shadowing; entries record name, type,
  scope, and declaration line.
- Semantic analyzer: undeclared use, redeclaration, scope violation,
  declaration/assignment type compatibility, operand rules for
  arithmetic/relational/logical operators, boolean conditions.
- TAC generator: temporaries, labels, `ifFalse`/`goto` control flow for
  `if`/`if-else`/`while`, and `print`.

## Actual Build Verification

Environment: GNU C++ 12.2.0, Flex 2.6.4, Bison 3.8.2, CMake 4.4.5, Linux.

```sh
cmake -S compiler -B build/compiler -DOPTIQ_BUILD_TESTS=ON
cmake --build build/compiler --parallel
```

**Actual result:** configuration and compilation succeeded with **zero
compiler warnings**; Bison reported **0 grammar conflicts** with
`--warnings=all`.

## Actual Test Results

```sh
ctest --test-dir build/compiler --output-on-failure
```

| Test | Result |
| --- | --- |
| `ast_tests` — AST ownership, text/JSON printing | Passed |
| `lexer_tests` — keywords, literals, operators, comments, locations, errors | Passed |
| `parser_tests` — statements, precedence ladder, blocks, error recovery | Passed |
| `semantic_tests` — scoping and type rules, one case per manual §4.5 rule | Passed |
| `tac_tests` — expressions, control flow, print, nested labels | Passed |
| `example_tests` — all 11 `tests/programs/*.mc` vs golden outputs | Passed |
| `cli_valid` / `cli_tokens` / `cli_ast` | Passed |
| `cli_invalid_syntax` / `cli_invalid_semantic` | Passed |
| `cli_help` / `cli_stdin` | Passed |

**Actual result:** `100% tests passed, 0 tests failed out of 13`.

## Known Limitations

- TAC is the final output; there is no interpreter or backend (out of scope
  per the manual).
- Golden files for syntax-error wording were captured with Bison 3.8.2; other
  Bison versions may phrase `syntax error, unexpected ...` messages slightly
  differently.
- Error recovery resynchronizes at semicolons; a missing closing brace is
  reported once at end of input.
- Bonus features (for/do-while/switch, `++`/`--`, constant folding, Graphviz)
  are not implemented yet.
