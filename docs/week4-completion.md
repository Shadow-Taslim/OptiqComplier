# OptiQ Week 4 Completion Report

## 1. Scope and repository state

Week 4 completes the C/C++ subset AST and implements semantic analysis over the
actual Week 3 parser output. It includes scoped symbols, an explicit type system,
structured diagnostics, CLI integration, examples, documentation, and automated
tests. It does not implement TAC, optimization, preprocessing, linking, or code
generation.

- **Base branch:** `main`
- **Base revision:** `c94ce3a02022598296599ec2d98730d471409026`
- **Development branch:** `week4-semantic-analysis`
- **Baseline:** 13/13 academic and 64/64 C/C++ tests passed before edits
- **Final:** 13/13 academic and 116/116 C/C++ tests passed
- **Branch safety:** no deletion, force-push, or existing-branch overwrite
- **Academic compiler:** source and behavior unchanged; all regressions pass

## 2. Architecture changes

The frontend is now source → Flex tokens → Bison parser → owned typed AST →
const visitor semantic analysis → symbol table/diagnostics. `SemanticAnalyzer`
is separate from `ParseResult`; it never runs after lexical or syntax failure.

`ASTVisitor` covers every concrete node. Child ownership remains
`std::unique_ptr`; semantic expression types are held in an external map rather
than mutable AST fields. `SourceLocation` adds filename and end line/column.
The parser creates `BreakStatementNode` and `ContinueStatementNode` and retains
full production ranges where available.

Global declarations and function signatures are registered before initializers
and bodies are analyzed. Function scope owns parameters and outer body locals;
nested blocks and `for` initializers receive distinct child scopes. Function
order therefore does not affect call resolution, while same-scope conflicts and
legal shadowing follow explicit rules.

## 3. Files created

### Implementation

- `compiler/cpp-frontend/include/optiq/cpp/type.hpp`
- `compiler/cpp-frontend/include/optiq/cpp/symbol_table.hpp`
- `compiler/cpp-frontend/include/optiq/cpp/semantic.hpp`
- `compiler/cpp-frontend/src/type.cpp`
- `compiler/cpp-frontend/src/symbol_table.cpp`
- `compiler/cpp-frontend/src/semantic.cpp`

### Tests and examples

- `tests/cpp-frontend/ast_tests.cpp`
- `tests/cpp-frontend/semantic_tests.cpp`
- `tests/cpp-frontend/symbol_table_tests.cpp`
- `tests/cpp-frontend/cli_semantic_test.cmake`
- `examples/cpp-subset/05-semantic-valid.cpp`
- `examples/cpp-subset/06-semantic-errors.cpp`

### Documentation

- `docs/ast-design.md`
- `docs/symbol-table.md`
- `docs/semantic-analysis.md`
- `docs/week4-completion.md`

## 4. Files modified

- `README.md`
- `compiler/cpp-frontend/CMakeLists.txt`
- `compiler/cpp-frontend/include/optiq/cpp/ast.hpp`
- `compiler/cpp-frontend/include/optiq/cpp/diagnostics.hpp`
- `compiler/cpp-frontend/include/optiq/cpp/parser.hpp`
- `compiler/cpp-frontend/include/optiq/cpp/token.hpp`
- `compiler/cpp-frontend/src/ast.cpp`
- `compiler/cpp-frontend/src/ast_printer.cpp`
- `compiler/cpp-frontend/src/cli.cpp`
- `compiler/cpp-frontend/src/parser.cpp`
- `compiler/cpp-frontend/src/parser.y`
- `docs/architecture.md`
- `docs/cpp-subset-spec.md`
- `docs/development-roadmap.md`
- `docs/verification.md`

No files were deleted. No academic compiler source, grammar, test, example, or
language-specification file was changed.

## 5. Implemented semantic rules

- Variables, functions, and parameters with global/function/block scope IDs,
  declaration ranges, current-scope lookup, and parent lookup.
- Same-scope redeclaration detection, legal nested shadowing, compatible
  repeated prototypes, conflicting-signature detection, and duplicate-definition
  rejection.
- Types `int`, `float`, `double`, `char`, `bool`, `void`, plus internal
  `string`/`Error` types. Identity and documented numeric widening only.
- Arithmetic, remainder, relational, equality, logical, bitwise, unary,
  increment/decrement, assignment, and compound-assignment checks.
- Undeclared identifiers/functions, invalid symbol values, non-function calls,
  argument count/type, return compatibility, and void/non-void return rules.
- Scalar conditions for `if`/loops and loop-context checks for `break`/`continue`.
- Subset `cout`/`cin`, `std::cout`/`std::cin`, and `endl`/`std::endl` validation.
- Stable `SEM001`–`SEM017` errors with source positions and related declaration
  notes. Independent statements continue after errors.

The precise conversion/operator table and limitations are in
[semantic-analysis.md](semantic-analysis.md).

## 6. Build and test instructions

Dependencies: CMake 3.20+, C++17, Flex 2.6+, and Bison 3.8+.

```sh
make cpp
make test-cpp
make test-mini
make test
```

Standalone C/C++ commands:

```sh
cmake -S compiler/cpp-frontend -B build/cpp-frontend -DOPTIQ_CPP_BUILD_TESTS=ON
cmake --build build/cpp-frontend --parallel
ctest --test-dir build/cpp-frontend --output-on-failure
```

CLI acceptance examples:

```sh
./build/cpp-frontend/optiq_cpp --ast examples/cpp-subset/03-parser-full.cpp
./build/cpp-frontend/optiq_cpp --symbols examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --semantic examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --check examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --semantic examples/cpp-subset/06-semantic-errors.cpp
```

## 7. Executed build results

Environment: GNU C++ 12.2.0, Flex 2.6.4, Bison 3.8.2, CMake 3.25.1, Linux.

| Check | Expected | Actual | Status |
| --- | --- | --- | --- |
| Baseline `make test` | Existing tests pass | 13/13 academic; 64/64 C/C++ | PASS |
| Final `make test` | All old/new tests pass | 13/13 academic; 116/116 C/C++ | PASS |
| Academic build | Independent compiler remains functional | Build and 13 tests succeeded | PASS |
| C/C++ build | C++17 frontend and new library compile | Build succeeded | PASS |
| Bison generation | No grammar conflicts | No conflict warnings | PASS |
| Strict/sanitizer build | No C++ warnings or sanitizer failures | `-Wall -Wextra -Wpedantic` plus ASan/UBSan; 116/116 passed | PASS |
| Valid semantic sample | Exit 0; all stages succeed | `--check` reported no semantic errors | PASS |
| Invalid semantic sample | Exit 3; stable located diagnostics | `SEM002` and other independent errors emitted | PASS |
| Native Windows | Not claimed by Linux record | Not executed | NOT VERIFIED |

The final 116 C/C++ tests comprise 18 lexer, 40 Week 3 parser/structural, 12
Week 4 AST, 26 semantic, 10 symbol-table, and 10 CLI tests. All 64 Week 3 C/C++
tests remain registered and passing.

## 8. AST structure and visitor tests

Each test parses source into the real AST, traverses it with a test visitor, and
checks structural node presence plus filename/start/end ranges. None uses only
printer text as proof.

| Test name | Source input summary | Expected | Actual | Status |
| --- | --- | --- | --- | --- |
| `simple_program` | `int main(){return 0;}` | Program/main structure | Program visited | PASS |
| `variable_declaration` | Initialized `total` | Declaration/initializer | Declaration visited | PASS |
| `function` | `add(int,int)` definition | Function/parameters | Definition visited | PASS |
| `binary_expression` | `2 + 3 * 4` | Binary expression | Binary node visited | PASS |
| `unary_expression` | `!false` | Unary expression | Unary node visited | PASS |
| `if_statement` | If/else returns | If and branches | If node visited | PASS |
| `while_loop` | While with `break` | Loop-control AST | Break node visited | PASS |
| `for_loop` | For with `continue` | Loop-control AST | Continue node visited | PASS |
| `function_call` | `f(1)` | Callee/argument structure | Call node visited | PASS |
| `return_statement` | `return 42` | Return/literal structure | Return node visited | PASS |
| `nested_block` | Block inside main | Nested statement tree | Block visited | PASS |
| `stream_operation` | Qualified input/output | Stream statements | Output node visited | PASS |

## 9. Semantic tests

Every row ran through `optiq_cpp_semantic_tests`. Valid cases require zero
errors. Invalid cases require failure, the stated stable code, and a valid
filename/line/column. Source inputs are shown in compact form.

| Test name | Source input | Expected result | Actual result | Status |
| --- | --- | --- | --- | --- |
| `valid_declaration` | `int x=1; float y=2;` | Accept | Success; no codes | PASS |
| `undeclared_variable` | `x = 10;` | `SEM001` | `SEM001` | PASS |
| `duplicate_declaration` | Two local `int x` declarations | `SEM002` | `SEM002` with previous note | PASS |
| `valid_assignment` | `char c`; `int x`; `x=c` | Accept widening | Success; no codes | PASS |
| `invalid_assignment` | `int x`; `x="hello"` | `SEM003` | `SEM003` | PASS |
| `valid_arithmetic` | `double r=10+20.5` | Promote to double | Success; no codes | PASS |
| `invalid_arithmetic` | `true + false` | `SEM005` | `SEM005` | PASS |
| `valid_logical` | `1 && true || 0` | Accept scalars | Success; no codes | PASS |
| `invalid_logical` | `"bad" && true` | `SEM005` | `SEM005` | PASS |
| `valid_relational` | `1 < 2.0` | Boolean result | Success; no codes | PASS |
| `valid_numeric_conversion` | char→int→float→double | Accept widening | Success; no codes | PASS |
| `invalid_numeric_conversion` | `int i=1.5` | Reject narrowing | `SEM003` | PASS |
| `valid_function_call` | `add(1,2)` | Accept matching call | Success; no codes | PASS |
| `incorrect_argument_count` | Two-parameter `add(1)` | `SEM009` | `SEM009` | PASS |
| `incorrect_argument_type` | `twice(1.5)` for int parameter | `SEM010` | `SEM010` | PASS |
| `valid_return` | Return char from int function | Accept widening | Success; no codes | PASS |
| `invalid_return_type` | Return double from int function | `SEM011` | `SEM011` | PASS |
| `invalid_condition_type` | `if ("bad")` | `SEM006` | `SEM006` | PASS |
| `valid_nested_scope` | Inner `x` shadows outer `x` | Accept shadowing | Success; no codes | PASS |
| `invalid_nested_scope_access` | Use `y` after its block | `SEM001` | `SEM001` | PASS |
| `forward_function_call` | Main calls later definition | Accept pre-registration | Success; no codes | PASS |
| `duplicate_function_definition` | Two definitions of `f` | `SEM008` | `SEM008` | PASS |
| `valid_break_continue` | Statements inside loops | Accept | Success; no codes | PASS |
| `invalid_break_continue` | `break; continue;` in main | `SEM013` | Two `SEM013` errors | PASS |
| `void_return_value` | `void f(){return 1;}` | `SEM011` | `SEM011` | PASS |
| `nonvoid_missing_return` | `int f(){return;}` | `SEM011` | `SEM011` | PASS |

## 10. Symbol-table tests

| Test name | Source/input | Expected result | Actual result | Status |
| --- | --- | --- | --- | --- |
| `global_declarations` | Global `globalValue` | Scope 0 | Global scope ID 0 | PASS |
| `function_scope` | Local `x` in main | Function scope | `Function:main` | PASS |
| `nested_block_scope` | Local `y` in nested block | Parent function scope | Block with function parent | PASS |
| `scope_entry_exit` | Global→function→block→function→global | Balanced scope stack | Balanced | PASS |
| `variable_lookup` | Global `x`, lookup in block | Current misses; parent finds | Correct | PASS |
| `parent_scope_lookup` | Outer declaration, nested lookup | Parent declaration found | Correct | PASS |
| `same_scope_redeclaration` | Two local `x` declarations | `SEM002` | `SEM002` | PASS |
| `legal_nested_shadowing` | Outer and inner `x` | Two scoped symbols | Two symbols; semantic success | PASS |
| `function_registration` | `add(int,int)` definition | Signature/definition stored | `int(int,int)`, defined | PASS |
| `parameter_registration` | Parameters `a`, `b` | Function-scope parameters | Correct category/scope | PASS |

## 11. New CLI tests

| Test name | Source input | Expected result | Actual result | Status |
| --- | --- | --- | --- | --- |
| `cpp_cli_symbols` | `05-semantic-valid.cpp`, `--symbols` | Exit 0; symbol table | Table and semantic success | PASS |
| `cpp_cli_semantic` | `05-semantic-valid.cpp`, `--semantic` | Exit 0; no errors | `No semantic errors found` | PASS |
| `cpp_cli_check` | `05-semantic-valid.cpp`, `--check` | Exit 0; all stages | All five stages succeed | PASS |
| `cpp_cli_semantic_error` | `06-semantic-errors.cpp`, `--semantic` | Exit 3; `SEM002` | Exit 3; located errors | PASS |

All six earlier CLI tests also pass, including token, parse, AST, syntax-error,
lexical-error, and help coverage.

## 12. Acceptance criteria

| Criterion | Evidence | Status |
| --- | --- | --- |
| Parser constructs have AST representations | 40 parser/structural + 12 visitor tests | PASS |
| Memory-safe ownership | `unique_ptr`, virtual destruction, no owning raw pointers | PASS |
| AST traversal and printing | Visitor tests; existing AST printer tests | PASS |
| Filename and source ranges | Structural range assertions | PASS |
| Nested scopes and parent lookup | 10 symbol tests | PASS |
| Redeclaration and legal shadowing | Semantic/symbol tests | PASS |
| Names, assignments, expressions, conversions | 26 semantic tests | PASS |
| Function arguments and returns | Call/return tests | PASS |
| Conditions and loop context | Condition/break/continue tests | PASS |
| Located stable diagnostics | All negative semantic tests and CLI | PASS |
| Four required CLI commands | Existing `--ast`; new symbols/semantic/check tests | PASS |
| Week 1–3 regression | All 64 previous C/C++ tests pass | PASS |
| Academic compiler preserved | 13/13 tests pass | PASS |

## 13. Known limitations

- OptiQ remains a limited C/C++ subset frontend, not a complete C++ compiler.
- No full return-path analysis, definite-initialization analysis, constant
  evaluation, function overloading, arrays, pointers, classes, casts, or general
  namespace/member resolution is implemented.
- Identical repeated prototypes are accepted, but semantic success does not
  guarantee that a called function has a definition at link time.
- Streams have only explicit subset checks; no standard-library model exists.
- Preprocessor directives remain unexpanded AST leaves.
- Semantic recovery continues across independent nodes but is not intended to
  reproduce every possible compiler diagnostic or all ISO C++ conversions.
- Windows build commands are documented but not executed in this Linux record.

## 14. Recommended Week 5 tasks

1. Specify a small TAC/IR schema and accepted-AST-only generation contract.
2. Implement an `ASTVisitor`-based IR generator with explicit expression results,
   temporaries, labels, and scoped name resolution from the validated symbols.
3. Lower declarations, assignments, calls, returns, branches, loops, and stream
   operations without changing AST ownership.
4. Add IR structural/golden tests and re-run every Week 1–4 regression.
5. Defer optimization and backend work until IR verification is green.
