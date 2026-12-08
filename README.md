# OptiQ — C/C++  Compiler

OptiQ's primary product is a C++17 compiler frontend for a clearly defined common
subset of C and C++. The repository also preserves the original academic
mini-language compiler as an independent implementation.

> **Current status:** The repository provides the C/C++ architecture, explicit subset
> specification, Flex lexer, Bison parser, typed AST and visitor, AST printer,
> scoped symbol table, semantic analyzer, structured diagnostics, CLI modes,
> examples, automated tests, structured TAC generation, TAC optimization, a
> Windows x86-64 GNU assembly backend, and MinGW-w64 executable generation.
> The MinGW build and current Windows test suites passed; see the verification
> record for automated test counts and separate manual smoke checks.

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

Executable generation uses the MinGW-w64 `g++` driver and its GNU assembler,
linker, and runtime libraries. The CLI can use `OPTIQ_CXX` or `--driver` to
select a non-default driver.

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
New-Item -ItemType Directory -Force .\build\output | Out-Null
.\build\cpp-frontend\optiq_cpp.exe --asm .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\output\backend-smoke.s
.\build\cpp-frontend\optiq_cpp.exe --exe .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\output\backend-smoke.exe
.\build\cpp-frontend\optiq_cpp.exe --exe --optimized .\examples\cpp-subset\08-backend-smoke.cpp -o .\build\output\backend-smoke-opt.exe
.\build\output\backend-smoke.exe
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
- `--asm` emits x86-64 Windows GNU assembly to stdout or to `-o OUTPUT`.
- `--exe` asks MinGW-w64 `g++` to assemble and link a Windows executable. With
  no `-o`, it writes `build/output/<source-stem>.exe`.
- `--optimized` selects optimized TAC as the backend input for `--asm` or
  `--exe`. Existing `--optimize` behavior remains optimized TAC display.
- `--driver PATH` or `OPTIQ_CXX` selects the compiler driver for `--exe`.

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
function boundaries. The printer is separate from the IR, so optimization and
assembly consume instructions directly. TAC generation itself
does not optimize. Preprocessor and namespace directives have no runtime TAC.
The separate optimizer works within basic blocks for value propagation and
simplification, builds per-function control flow for unreachable-code removal,
and preserves calls, stream operations, declarations, and global writes. It is
conservative around branches, calls, and I/O and does not perform interprocedural
analysis.

Global declarations use zero-initialized storage; same-typed literal global
initializers are emitted as static data. Other global initializer TAC runs from
a MinGW CRT constructor before `main`, preserving its generated instruction
order. Locals and temporaries use stack slots. Cross-translation-unit C++
static initialization ordering is outside the backend.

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

The backend applies supported widening conversions at assignment, defined
function argument, and return boundaries using typed TAC operands and parameter
declarations. Calls to prototype-only functions are rejected because TAC does
not retain their parameter signatures.

TAC currently discards `endl`, so the backend cannot reproduce its newline or
flush behavior. The backend uses MinGW-w64 x86-64 COFF assembly, Windows x64
calling rules, and C runtime `printf`/`scanf`/`fflush` for stream operations. Assembly
text can be emitted without the external toolchain; executable generation is
Windows-only and requires a 64-bit MinGW-w64 `g++` driver with GNU assembler,
linker, and C runtime support. GCC and C++ standard-library runtimes are linked
statically where available. String input is rejected because the language has no
bounded string-buffer model, and stack frames requiring Windows stack probing are
rejected explicitly.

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

The historical Week 4 record reports **13 academic CTest tests** and **116
C/C++ CTest tests**. On the MinGW-w64 Windows build, both projects built
successfully; CTest passed **13/13 Mini compiler tests** and **125/125 C++
frontend tests**. The frontend count includes optimized and unoptimized
executable integration tests and standard-input runtime coverage.

Separate manual smoke checks successfully generated assembly, generated and ran
normal and optimized executables, and ran an executable reading standard input.
Both smoke executables printed `answer=42:1.75` and exited with code 42; the
input executable read `21`, printed `42`, and exited with code 0. These checks
cover the documented smoke programs only; they do not verify unsupported
language or runtime features. See [docs/verification.md](docs/verification.md)
for commands, outcomes, and the distinction between manual checks and CTest.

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
function overloading, complete return-path analysis, machine code, and general
link/runtime support beyond the MinGW CRT path. Parsing success alone does not imply
semantic validity; semantic success does not imply linking or runtime success.

## Compiler API and OptiQ Studio

The repository includes an Express compiler API (`server/`) and the OptiQ Studio
web IDE (`frontend/`, React + TypeScript + Vite + CodeMirror).

Build the C/C++ frontend first (see above), then start the API:

```sh
cd server
npm install
npm start          # http://localhost:3001
```

Endpoints: `GET /api/health` and `POST /api/compile` with JSON
`{ "source": "...", "mode": "--check" }`. Supported modes: `--tokens`, `--parse`,
`--ast`, `--symbols`, `--semantic`, `--check`, `--tac`, `--optimize`.

Run the Studio frontend in development (Vite proxies `/api` to port 3001):

```sh
cd frontend
npm install
npm run dev
```

For a single-port production setup, build the frontend first
(`cd frontend && npm run build`); `node server/index.js` then serves
`frontend/dist` alongside the API.

Configuration: `PORT` (default 3001), `OPTIQ_COMPILER` (explicit path to the
`optiq_cpp` binary; defaults to `build/cpp-frontend/optiq_cpp`, with `.exe` on
Windows), and `OPTIQ_COMPILER_PATH` (extra directories prepended to the compiler
process `PATH`, for example a MinGW-w64 `bin` directory).

### Docker

```sh
docker build -t optiq-studio .
docker run -p 3001:3001 optiq-studio
```

The image builds the C/C++ compiler and the Studio frontend, then serves the
IDE and the compiler API together on port 3001.

## License

MIT
