# OptiQ Architecture

OptiQ has two deliberately independent C++17 frontends. The primary product is
the C/C++ common-subset compiler; the original academic mini-language compiler
remains independently buildable and testable.

## Frontend separation

```text
Primary C/C++ source (.cpp)                Academic source (.mc / .txt)
          │                                        │
          ▼                                        ▼
C/C++ Flex lexer                             Mini Flex lexer
compiler/cpp-frontend/                       compiler/src/lexer.*
          │                                        │
          ▼                                        ▼
Located tokens + diagnostics                  Mini Bison parser
          │                                        │
          ▼                                        ▼
C/C++ token adapter                           Mini typed AST
          │                                        │
          ▼                                        ▼
C/C++ Bison parser                     Symbol table + semantic analysis
          │                                        │
          ▼                                        ▼
Typed C/C++ AST + visitor                          Three Address Code
          │
          ├── AST printer
          ▼
Scoped symbol table + semantic analysis
          │
          ├── Located SEM diagnostics
          └── Structured TAC → optional optimization → x64 Windows backend
                                                    ├── GNU assembly
                                                    └── MinGW assembly/link driver
```

The two CMake projects produce separate executables, `optiq_cpp` and
`optiq_cli`. No generated Flex/Bison source, grammar symbol, AST, symbol table,
or mutable scanner state is shared. The academic pipeline remains unchanged.

## Primary C/C++ frontend

Paths below are relative to `compiler/cpp-frontend/`.

| Module | Files | Responsibility |
| --- | --- | --- |
| Public token model | `include/optiq/cpp/token.hpp` | Explicit token types, lexemes, filenames, and one-based source ranges. |
| Public diagnostics | `include/optiq/cpp/diagnostics.hpp` | Located lexical/syntax errors and structured semantic diagnostics with related locations. |
| Public lexer API | `include/optiq/cpp/lexer.hpp` | Source string to tokens plus lexical diagnostics. |
| Flex rules | `src/lexer.l` | Longest-match tokens, literals, comments, preprocessor lines, and exclusive states. |
| Scanner state | `src/scanner_state.*` | Reentrant location tracking, keyword classification, literal validation, and diagnostics. |
| Scanner driver | `src/lexer.cpp` | Initializes/destroys Flex safely and returns independent results. |
| Public parser API | `include/optiq/cpp/parser.hpp` | `ParseResult` with owned AST and separate lexical/syntax diagnostics. |
| Bison grammar | `src/parser.y` | Subset CFG, precedence, declarations, statements, streams, AST construction, and recovery. |
| Token adapter/parser driver | `src/parser.cpp` | Maps Flex tokens to Bison symbols, supplies ranges/EOF, and applies source filenames. |
| Parser context | `src/parser_context.hpp` | Token cursor, EOF location, AST result, and syntax diagnostics. |
| AST model and visitor | `include/optiq/cpp/ast.hpp`, `src/ast.cpp` | Typed nodes, `unique_ptr` ownership, const visitor dispatch, and source ranges. |
| AST printer | `include/optiq/cpp/ast_printer.hpp`, `src/ast_printer.cpp` | Stable indented tree with node details and locations. |
| Type system | `include/optiq/cpp/type.hpp`, `src/type.cpp` | Value types, internal string/error types, promotion, and conversion rules. |
| Symbol table | `include/optiq/cpp/symbol_table.hpp`, `src/symbol_table.cpp` | Variables/functions/parameters, nested scopes, lookup, and table output. |
| Semantic analyzer | `include/optiq/cpp/semantic.hpp`, `src/semantic.cpp` | AST visitor for declarations, names, calls, types, returns, conditions, and loop context. |
| Token names | `src/token.cpp` | Stable uppercase names for token output and tests. |
| Structured TAC | `include/optiq/cpp/tac.hpp`, `src/tac.cpp` | Typed operands and instructions for expressions, control flow, functions, and streams. |
| TAC optimizer | `include/optiq/cpp/optimizer.hpp`, `src/optimizer.cpp` | Optional basic-block propagation, folding, reachability, and dead-code removal. |
| Assembly backend | `include/optiq/cpp/backend.hpp`, `src/backend.cpp` | Lowers TAC to MinGW x86-64 GNU assembler syntax and Windows x64 ABI. |
| Toolchain integration | `include/optiq/cpp/toolchain.hpp`, `src/toolchain.cpp` | Writes `.s` and invokes MinGW `g++` to assemble/link a Windows executable. |
| CLI | `src/cli.cpp` | Tokens through executable output, optional optimized TAC, file/stdin, and exit codes. |

See [ast-design.md](ast-design.md), [symbol-table.md](symbol-table.md), and
[semantic-analysis.md](semantic-analysis.md) for phase contracts and rules.

### C/C++ design decisions

- **Reentrant scanner and parser.** Each parse owns its token vector, parser
  context, diagnostics, and AST. No global result data is shared.
- **Existing token stream retained.** Bison consumes `LexResult` through a small
  adapter instead of requiring invasive Flex changes.
- **Memory-safe, separate AST.** C/C++ nodes use `std::unique_ptr`, virtual
  destruction, and no owning raw pointers. The mini AST encodes another language
  and is not reused.
- **Extensible const traversal.** Concrete nodes dispatch to `ASTVisitor`.
  Semantic inferred types live outside the AST, preserving its structure for
  future IR generation.
- **Two-pass global semantic registration.** Function signatures are known
  before bodies are analyzed, so source order does not restrict calls.
- **Explicit grammar and type rules.** Precedence is encoded by nonterminals;
  conversions and operand rules are documented rather than treating all types as
  interchangeable.
- **Explicit unsupported behavior.** Invalid numbers, escapes, directives,
  tokens, syntax, names, and types produce diagnostics rather than silent
  reinterpretation.
- **Limited preprocessor nodes.** Supported `#include`/`#define` lines remain
  single tokens and AST leaves; no inclusion or expansion occurs.
- **Failure has no public partial AST.** Recovery helps inspect later statements,
  but `ParseResult::success()` remains false and the result program stays null.

## Academic mini-language frontend

The existing `.mc` pipeline remains source → Flex lexer → Bison parser → AST →
semantic analysis → TAC. Its module responsibilities are unchanged:

| Module | Files | Responsibility |
| --- | --- | --- |
| Lexer | `compiler/src/lexer.l`, `lexer.cpp`, `scanner_state.*` | Character stream to located mini-language tokens. |
| Parser | `compiler/src/parser.y`, `parser.cpp`, `token_stream.hpp` | Verifies the formal CFG, builds the AST, and recovers at statement boundaries. |
| AST | `compiler/include/optiq/ast.hpp`, `compiler/src/ast_printer.cpp` | Typed nodes with ownership and text/JSON printers. |
| Symbol table | `compiler/include/optiq/symbol_table.hpp`, `compiler/src/symbol_table.cpp` | Nested scopes and declaration records. |
| Semantic analyzer | `compiler/include/optiq/semantic.hpp`, `compiler/src/semantic.cpp` | Declaration, scope, operand, assignment, and condition rules. |
| TAC generator | `compiler/include/optiq/tac.hpp`, `compiler/src/tac.cpp` | Temporaries, labels, jumps, control flow, and `print`. |
| CLI | `compiler/src/cli.cpp` | Tokens, AST, JSON, semantic checking, or TAC; file/argument/stdin input. |

The formal grammar and semantic rules remain in
[language-spec.md](language-spec.md), and the academic report remains in
[project-report.md](project-report.md).

## Error models

| Executable/mode | Exit code | Meaning |
| --- | --- | --- |
| `optiq_cpp` | `0` | Requested frontend, TAC, assembly, or executable operation succeeded |
| `optiq_cpp` | `2` | One or more lexical or syntax diagnostics |
| `optiq_cpp` | `3` | One or more C/C++ semantic errors |
| `optiq_cpp` | `1` | Command-line, file-I/O, backend, or toolchain error |
| `optiq_cli` | `0` | Mini-language program compiled to TAC |
| `optiq_cli` | `2` | Mini-language lexical or syntax error |
| `optiq_cli` | `3` | Mini-language semantic error |
| `optiq_cli` | `1` | Internal compiler error |

The C/C++ parser is not invoked after lexical failure. Semantic analysis is not
invoked after lexical/syntax failure. Semantic diagnostics use
`source:line:column: error[SEMnnn]: ...`, with optional related-declaration
notes. Token mode retains its Week 2 diagnostic format.

## Testing layers

1. Eighteen C/C++ lexer categories.
2. Twenty-three positive and twelve negative parser tests.
3. Five Week 3 structural AST/type/recovery tests.
4. Twelve Week 4 visitor/AST structure tests.
5. Twenty-six Week 4 semantic acceptance/rejection tests.
6. Ten Week 4 symbol/scope tests.
7. TAC generation and optimizer tests.
8. C/C++ backend assembly unit tests.
9. Twelve existing C/C++ CLI tests plus one assembly-output test; two
   executable integration tests are added on 64-bit Windows.
10. Thirteen unchanged academic unit, golden, and CLI tests.

The suites run separately with `make test-cpp` and `make test-mini`, or together
with `make test`.

## Build architecture

`compiler/CMakeLists.txt` remains the standalone academic project.
`compiler/cpp-frontend/CMakeLists.txt` is the standalone C/C++ project. The root
Makefile supplies convenience targets but does not create a dependency between
either compiler. CMake generates scanner/parser sources inside the selected
build directory. Backend integration tests generate assembly and executables
inside the CMake binary directory. Executable mode invokes the MinGW-w64 GNU
compiler driver and does not modify the academic target.

The verified Week 4 environment is GNU C++ 12.2, Flex 2.6.4, Bison 3.8.2, and
CMake 3.25.1 on Linux. Windows PowerShell commands use win_flex/win_bison with
MinGW Makefiles; a separate native run is required before claiming Windows
verification.
