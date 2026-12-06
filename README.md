# OptiQ — C/C++ Subset Compiler

OptiQ's primary product is a C++17 compiler frontend for a clearly defined common
subset of C and C++. The repository also preserves the original academic
mini-language compiler as an independent implementation.

> **Current status:** Weeks 1–6 provide the C/C++ architecture, explicit subset
> specification, Flex lexer, Bison parser, typed AST and visitor, AST printer,
> scoped symbol table, semantic analyzer, structured diagnostics, CLI modes,
> examples, automated tests, structured TAC generation, and TAC optimization.
> Assembly generation and executable generation for C/C++ are not implemented.

The original `.mc` compiler remains fully available with its Flex/Bison parser,
AST, semantic analysis, and Three Address Code output. Its pre-migration source
is also preserved on the `academic-baseline` branch.

## C/C++ example

```cpp
#include <iostream>

int add(int a, int b) {
    return a + b;
}

int main() {
    int result = add(10, 20);
    for (int i = 0; i < 3; i++) {
        result += i;
        if (i == 1) continue;
    }
    std::cout << "Result: " << result << std::endl;
    return 0;
}
```

The frontend tokenizes, parses, builds the actual AST, resolves scoped names, and
type-checks this program. Supported syntax includes the six documented types,
variable declarations, functions/prototypes/calls, expressions with defined
precedence, nested blocks, `if`/`else`, `while`, `for`, `do`-`while`, returns,
`break`/`continue`, prefix/postfix increment and decrement, `cout`/`cin` stream
chains, qualified stream names, supported include lines, and
`using namespace std;`.

Semantic validation covers same-scope redeclaration, legal shadowing,
undeclared names/functions, explicit widening conversions, assignment and
operand compatibility, argument count/type, return statements, scalar
conditions, loop-control context, and subset stream operations. This is **not a
complete C or C++ compiler**. See [docs/cpp-subset-spec.md](docs/cpp-subset-spec.md)
for authoritative boundaries.

## Build and test

Dependencies: CMake 3.20+, a C++17 compiler (GCC/MinGW-w64), Flex 2.6+, and
Bison 3.8+. On Windows, use WinFlexBison (`win_flex` / `win_bison`) on `PATH`.

Linux/macOS:

```sh
make cpp         # C/C++ lexer, parser, AST, semantics, and CLI
make test-cpp    # All C/C++ tests
make mini        # Academic mini compiler only
make test-mini   # Academic regression tests
make test        # Both independent suites
```

Windows PowerShell — C/C++ frontend:

```powershell
cmake -S compiler/cpp-frontend -B build/cpp-frontend -G "MinGW Makefiles" -DOPTIQ_CPP_BUILD_TESTS=ON
cmake --build build/cpp-frontend --parallel
ctest --test-dir build/cpp-frontend --output-on-failure
```

Windows PowerShell — academic compiler:

```powershell
cmake -S compiler -B build/compiler -G "MinGW Makefiles" -DOPTIQ_BUILD_TESTS=ON
cmake --build build/compiler --parallel
ctest --test-dir build/compiler --output-on-failure
```

Generated scanner/parser sources remain in the build directories and are never
committed. The two frontends can be configured and tested independently.

## Running the C/C++ frontend

```sh
./build/cpp-frontend/optiq_cpp --tokens examples/cpp-subset/01-full.cpp
./build/cpp-frontend/optiq_cpp --parse examples/cpp-subset/03-parser-full.cpp
./build/cpp-frontend/optiq_cpp --ast examples/cpp-subset/03-parser-full.cpp
./build/cpp-frontend/optiq_cpp --symbols examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --semantic examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --check examples/cpp-subset/05-semantic-valid.cpp
./build/cpp-frontend/optiq_cpp --tac examples/cpp-subset/07-tac-control-flow.cpp
./build/cpp-frontend/optiq_cpp --optimize examples/cpp-subset/07-tac-control-flow.cpp
```

PowerShell equivalents:

```powershell
.\build\cpp-frontend\optiq_cpp.exe --tokens .\examples\cpp-subset\01-full.cpp
.\build\cpp-frontend\optiq_cpp.exe --parse .\examples\cpp-subset\03-parser-full.cpp
.\build\cpp-frontend\optiq_cpp.exe --ast .\examples\cpp-subset\03-parser-full.cpp
.\build\cpp-frontend\optiq_cpp.exe --symbols .\examples\cpp-subset\05-semantic-valid.cpp
.\build\cpp-frontend\optiq_cpp.exe --semantic .\examples\cpp-subset\05-semantic-valid.cpp
.\build\cpp-frontend\optiq_cpp.exe --check .\examples\cpp-subset\05-semantic-valid.cpp
.\build\cpp-frontend\optiq_cpp.exe --tac .\examples\cpp-subset\07-tac-control-flow.cpp
.\build\cpp-frontend\optiq_cpp.exe --optimize .\examples\cpp-subset\07-tac-control-flow.cpp
Get-Content .\examples\cpp-subset\05-semantic-valid.cpp -Raw | .\build\cpp-frontend\optiq_cpp.exe --check
```

- `--tokens` is the default and preserves the Week 2 token table.
- `--parse` validates syntax only.
- `--ast` prints the actual parsed tree, including source ranges internally.
- `--symbols` runs semantics and prints variables, functions, parameters, types,
  scopes, and declaration locations.
- `--semantic` runs semantic validation and prints diagnostics.
- `--check` reports every stage through semantic analysis.
- `--tac` generates TAC only after successful parsing and semantic analysis.
- `--optimize` displays an optimized copy of that TAC; `--tac` remains available
  for comparison with the unoptimized output.

Successful `--check` output includes:

```text
Lexer: SUCCESS
Parser: SUCCESS
AST: GENERATED
Symbol Table: GENERATED
Semantic Analysis: SUCCESS

No semantic errors found.
```

Semantic errors use stable codes and related-declaration notes:

```text
program.cpp:5:5: error[SEM001]: use of undeclared identifier 'x'
program.cpp:8:9: error[SEM002]: redeclaration of 'total'
```

C/C++ CLI exit codes are `0` for success, `2` for lexical/syntax errors, `3` for
semantic errors, and `1` for command-line, file-I/O, or internal errors. Later
phases do not run after earlier-phase failure. Failed syntax analysis never
exposes a partial AST.

### C/C++ TAC intermediate representation

The `--tac` output is produced from a structured IR whose instructions have
explicit kinds and whose operands carry a kind, value, type, and variable scope
identity. It represents declarations, assignments, unary/binary operations,
labels, branches/jumps, parameters/calls, returns, stream reads/writes, and
function boundaries. The printer is separate from the IR, so future optimization
and assembly stages can consume instructions directly. TAC generation itself
does not optimize. Preprocessor and namespace directives have no runtime TAC.
The separate optimizer works within basic blocks for value propagation and
simplification, builds per-function control flow for unreachable-code removal,
and preserves calls, stream operations, declarations, and global writes. It is
conservative around branches, calls, and I/O and does not perform interprocedural
analysis.

Global `Declare` and initializer `Assign` instructions appear before every
`FunctionBegin`/`FunctionEnd` region. They describe translation-unit storage
and initialization, not instructions inside an implicit `main` function. A
future assembly stage must allocate the global objects and arrange for any
dynamic initializer expressions to execute according to the language subset's
initialization rules. The current TAC does not specify a startup routine or
static data layout.

Operands retain their source types, while `Assign`, `Parameter`, and `Return`
do not carry explicit conversion instructions. Semantic analysis currently
permits widening conversions (for example, `int` to `float`/`double` and
`float` to `double`). A backend must apply the appropriate conversion at an
assignment or initializer destination, convert each argument to its formal
parameter type, and convert a returned value to the enclosing function's return
type. For defined functions, parameter types are represented by their typed
parameter `Declare` instructions, and the function return type is on
`FunctionBegin`. The current TAC does not retain signatures for declaration-only
external functions, so it is not self-contained for converting their arguments.

An explicit conversion opcode is therefore a recommended IR extension before
Week 7 consumes TAC independently of the AST/symbol table: add a `Convert`
instruction with a typed result temporary and one typed source operand, where
the result type is the conversion target; emit it before assignment, parameter,
or return boundaries whenever semantic analysis permits a widening conversion.
The optimizer should preserve the opcode unless it implements a type-correct
conversion fold. This extension is proposed here but is not part of the current
TAC implementation.

```powershell
.\build\cpp-frontend\optiq_cpp.exe --tac .\examples\cpp-subset\07-tac-control-flow.cpp
.\build\cpp-frontend\optiq_cpp.exe --optimize .\examples\cpp-subset\07-tac-control-flow.cpp
```

## Academic mini-language compiler

The mini language supports `int`, `float`, and `bool`; declarations,
assignments, `if`/`else`, `while`, `print`, nested blocks, expressions, comments,
semantic checks, and TAC generation. Its authoritative grammar and semantic
rules remain in [docs/language-spec.md](docs/language-spec.md).

```sh
./build/compiler/optiq_cli examples/06-manual-sample.mc
./build/compiler/optiq_cli --tokens examples/01-variables.mc
./build/compiler/optiq_cli --ast examples/03-if-else.mc
./build/compiler/optiq_cli --json examples/03-if-else.mc
./build/compiler/optiq_cli --check examples/04-while-loop.mc
```

Mini CLI exit codes remain `0` compiled · `2` lexical/syntax error · `3`
semantic error · `1` internal error.

## Repository structure

```text
├── compiler/
│   ├── CMakeLists.txt             # Standalone academic mini compiler
│   ├── include/optiq/             # Academic AST/parser/semantic/TAC interfaces
│   ├── src/                       # Academic Flex/Bison implementation
│   └── cpp-frontend/              # Primary C/C++ frontend
│       ├── CMakeLists.txt         # Standalone C++17/Flex/Bison build
│       ├── include/optiq/cpp/     # AST, visitor, symbols, types, semantics
│       └── src/                   # Flex, Bison, analysis, printers, CLI
├── tests/
│   ├── compiler/                  # Existing academic unit/golden tests
│   ├── programs/                  # Eleven academic test programs
│   ├── expected/                  # Academic golden outputs
│   └── cpp-frontend/              # C/C++ lexer/AST/semantic/symbol/CLI tests
├── examples/
│   ├── *.mc                       # Six academic examples
│   └── cpp-subset/                # Valid/error samples and token output
├── docs/
│   ├── cpp-subset-spec.md         # Grammar, semantic rules, and limitations
│   ├── architecture.md            # Independent frontend pipelines
│   ├── ast-design.md              # Ownership, ranges, visitor, and printer
│   ├── symbol-table.md            # Symbols, scopes, and visualization
│   ├── semantic-analysis.md       # Types, conversions, rules, SEM codes
│   ├── development-roadmap.md     # Completed and future phases
│   ├── verification.md            # Executed build/test records
│   ├── week1-completion.md        # Foundation report
│   ├── week2-completion.md        # Lexer report
│   ├── week3-completion.md        # Parser report
│   ├── week4-completion.md        # AST/semantic report with test results
│   └── project-report.md          # Original academic report
├── Makefile                       # Independent and combined build targets
└── README.md
```

## Verification

Week 4 executes **13 academic CTest tests** and **116 C/C++ CTest tests**. The
C/C++ total includes 18 lexer categories, 40 Week 3 parser/structural tests, 12
new AST visitor/structure tests, 26 semantic tests, 10 symbol/scope tests, and
10 CLI tests. The authoritative executed results are in
[docs/verification.md](docs/verification.md) and
[docs/week4-completion.md](docs/week4-completion.md). Windows commands are
provided but are not claimed as executed in that Linux record.

## Branch preservation

- `academic-baseline` freezes the original academic implementation and history.
- `main` is the primary C/C++ product.
- `sql-prototype` and `cpp-migration` remain untouched.
- Week 4 development uses normal commits on `week4-semantic-analysis`; no branch
  history is rewritten and no branch is deleted by the implementation workflow.

## Documentation

- [Architecture](docs/architecture.md)
- [C/C++ subset specification](docs/cpp-subset-spec.md)
- [AST design](docs/ast-design.md)
- [Symbol table](docs/symbol-table.md)
- [Semantic analysis](docs/semantic-analysis.md)
- [Development roadmap](docs/development-roadmap.md)
- [Week 1 report](docs/week1-completion.md)
- [Week 2 report](docs/week2-completion.md)
- [Week 3 report](docs/week3-completion.md)
- [Week 4 report](docs/week4-completion.md)
- [Academic project report](docs/project-report.md)

The academic project report describes the original mini-language submission; it
does not claim C/C++ frontend features.

## Out of scope after Week 6

Complete C or C++, full preprocessing, full standard-library semantics,
function overloading, complete return-path analysis, machine code, linking, and
executables. Parsing success alone does not imply
semantic validity; semantic success does not imply linking or runtime success.

## License

MIT
