# OptiQ Development Roadmap

## Product direction

The C/C++ common-subset compiler is OptiQ's primary product. The original
mini-language compiler remains independently buildable and testable as the
academic frontend and is frozen separately on `academic-baseline`.

## Week 1 — Foundation and architecture (completed)

- Audited the existing implementation and established its regression baseline.
- Defined the initial C/C++ lexical and language subset.
- Added an isolated C++17/Flex frontend and `optiq_cpp` executable.
- Preserved independent academic and C/C++ builds.
- Documented architecture, limitations, and verification.

## Week 2 — C/C++ lexical analyzer (completed)

- Recognized the documented keywords, identifiers, literals, operators,
  delimiters, comments, and limited preprocessor lines.
- Used longest-match tokenization and one-based line/column locations.
- Diagnosed malformed input without silently accepting unsupported syntax.
- Provided token-table CLI output and automated positive/negative tests.
- Re-ran the complete academic regression suite.

## Week 3 — C/C++ Bison parser and preliminary AST (completed)

- Defined the supported context-free grammar and expression precedence ladder.
- Added a reentrant Bison C++ parser using the existing Flex token stream.
- Added a separate, extensible C/C++ AST with `std::unique_ptr` ownership and
  source locations.
- Implemented declarations, basic functions/calls, expressions, nested blocks,
  `if`/`else`, loops, returns, increment/decrement, stream I/O syntax, supported
  preprocessor nodes, and `using namespace std;`.
- Added located syntax diagnostics, semicolon-based statement recovery, and
  `--parse`/`--ast` CLI modes.
- Added positive, negative, structural AST, type-restriction, recovery, and CLI
  tests while retaining every Week 2 test.
- Re-ran both complete suites: 13/13 academic and 64/64 C/C++ tests passed.
- Documented grammar boundaries and parser architecture.

Week 3 is published through normal commits on `main`. The executed verification
record distinguishes local acceptance from the subsequent fresh-archive check.

## Week 4 — AST completion and semantic analysis (completed)

- Completed const AST visitor traversal, full source ranges, and parsed
  `break`/`continue` nodes while retaining `std::unique_ptr` ownership.
- Added variables/functions/parameters, global/function/nested-block scopes,
  current/parent lookup, legal shadowing, and symbol-table visualization.
- Added an explicit type system, widening conversions, numeric promotion,
  assignment/operand/condition checks, and stream validation.
- Pre-registered function signatures and checked conflicting declarations,
  duplicate definitions, argument count/type, and return compatibility.
- Added stable `SEM001`–`SEM017` diagnostics with source and related locations.
- Added `--symbols`, `--semantic`, and `--check`; `--ast` remains syntax-only.
- Added 12 structural AST tests, 26 semantic tests, 10 symbol tests, four CLI
  tests, and valid/invalid semantic examples without changing the academic
  frontend. Executed results are recorded in `docs/week4-completion.md`.

## Week 5 — Intermediate representation (future; not implemented)

- Generate TAC or another documented IR only from semantically accepted ASTs.
- Define temporaries, labels, control flow, functions, calls, and stream lowering.
- Add IR verification and golden tests before considering optimization.

## Later phases (future; not implemented)

- Only after justification and specification: optimization and backend design.
- Object code, assembly, linking, runtime support, and executable generation are
  not implied by lexer/parser completion.

## Per-phase acceptance rule

A phase is complete only when its specification, implementation, examples, and
executed tests agree. Existing academic regressions must remain green. Future
work must not describe tokenization or parsing as evidence that a source program
is semantically valid or executable.
