# OptiQ Compiler — Week 1 & Week 2 Implementation Prompt

**Completion date:** 27 November 2026


## Role

Act as a senior compiler engineer, C++ developer, and software architect with expertise in compiler construction, Flex, Bison, CMake, and LLVM-based compiler architecture.

Your task is to develop the first two weeks of my university Compiler Construction project while preserving the existing repository.

## Project Information

- **Project name:** OptiQ — C/C++ Subset Compiler
- **GitHub repository:** https://github.com/Shadow-Taslim/OptiqComplier
- **Implementation language:** C++17
- **Lexical analyzer:** Flex
- **Parser technology:** Bison (later development phase)
- **Build system:** CMake
- **Target source languages:** A clearly defined common subset of C and C++
- **Development environment:** Windows, VS Code, and compatible Linux/WSL environments.

## Critical Repository Instructions

1. Inspect the entire existing repository before changing anything.
2. Understand its current architecture, source files, grammar, lexer, tests, and build configuration.
3. Preserve all existing working code and Git history.
4. Do not delete or replace the existing OptiQ Mini Language compiler.
5. Retain the existing custom language compiler as an independent academic baseline.
6. Develop the C/C++ subset as a separate frontend or isolated compiler mode.
7. Do not introduce unnecessary dependencies.
8. Do not fabricate test results or claim that unexecuted tests passed.
9. Do not commit, push, delete branches, or change repository visibility without my permission.

If the current implementation conflicts with the proposed architecture, document the conflict and implement the safest backward-compatible solution.

---

# WEEK 1 — Project Foundation and Architecture

## Objective

Establish a maintainable foundation for extending OptiQ into a C/C++ subset compiler without breaking its existing compiler.

### Task 1: Repository audit

Inspect:

- Existing directory structure.
- C++ source and header files.
- Flex lexer.
- Bison grammar.
- AST implementation.
- Symbol table.
- Semantic analyzer.
- TAC generator.
- CMake configuration.
- Makefile.
- Existing tests.
- README and language specification.

Produce a technical audit identifying:

- Implemented features.
- Missing features.
- Architectural problems.
- Existing reusable components.
- Potential compatibility issues.

### Task 2: Define the initial C/C++ language specification

Define a limited and explicit C/C++ common subset.

Initially support:

**Data types**
- int
- float
- double
- char
- bool

**Variables**
- Variable declarations.
- Variable initialization.
- Variable assignment.

**Operators**
- Arithmetic: +, -, *, /, %
- Relational: <, >, <=, >=, ==, !=
- Logical: &&, ||, !
- Assignment: =

**Statements**
- Expression statements.
- Compound blocks.
- Basic declarations.

**Input/output syntax**
- Basic C-style input/output tokens and syntax foundations.
- C++ stream tokens such as cout and cin, with << and >>.

Do not claim that these constructs are fully parsed or executable during Week 1.

### Task 3: Architecture design

Design the compiler architecture with separate language frontends:

Existing frontend:
- OptiQ Mini Language
- Existing Flex/Bison implementation.

New frontend:
- C/C++ subset.
- Separate lexer configuration and token definitions.
- Future parser integration.

Proposed pipeline:

Source Code → Lexer → Parser → AST → Semantic Analysis → Intermediate Representation → Optimization → Backend.

Document the architecture and explain the responsibility of each component.

### Task 4: Project structure

Create or adapt a maintainable structure based on the existing repository.

A possible structure:

```text
OptiQ/
├── compiler/
│   ├── existing-mini-language/
│   └── cpp-frontend/
│       ├── lexer/
│       │   └── lexer.l
│       ├── parser/
│       ├── include/
│       ├── src/
│       └── tests/
├── docs/
│   ├── architecture.md
│   ├── language-spec.md
│   ├── cpp-subset-spec.md
│   └── development-roadmap.md
├── examples/
│   ├── mini-language/
│   └── cpp-subset/
├── tests/
├── CMakeLists.txt
├── Makefile
└── README.md
```

This is a proposed structure, not an instruction to move existing files unnecessarily. Adapt it to the actual repository.

### Task 5: Build system

Ensure:

- C++17 compatibility.
- Flex integration.
- Bison compatibility for future parser work.
- CMake configuration.
- Separate build targets where appropriate.
- Existing compiler builds remain functional.
- Existing tests remain runnable.

### Week 1 deliverables

1. Repository audit.
2. Architecture documentation.
3. Initial C/C++ subset specification.
4. Maintainable frontend directory structure.
5. Build-system foundation.
6. Updated README.
7. Successful baseline build and regression-test results.

---

# WEEK 2 — C/C++ Lexical Analyzer Using Flex

## Objective

Implement a reliable lexical analyzer for the explicitly defined C/C++ subset.

Use Flex for tokenization and C++17 for supporting implementation.

### Task 1: Keywords

Recognize:

```cpp
int
float
double
char
bool
void
if
else
while
for
do
return
break
continue
true
false
```

Additional keywords may be introduced only when documented in the language specification.

### Task 2: Identifiers

Support identifiers following C/C++-style rules:

```text
letter_or_underscore
followed_by_letters_digits_or_underscores
```

Examples:

```cpp
x
total
studentName
_value
counter123
```

### Task 3: Numeric literals

Support:

- Integer literals.
- Decimal floating-point literals.
- Double-compatible floating-point literals.
- Basic suffix handling where included in the documented subset.

Detect malformed numeric literals.

### Task 4: Character and string literals

Recognize:

```cpp
'a'
'Z'
"Hello World"
"OptiQ Compiler"
```

Handle common escape sequences such as:

```text
\n
\t
\\
\"
\'
```

Report invalid or unterminated literals.

### Task 5: Operators

Implement recognition of:

**Arithmetic**
```text
+ - * / %
```

**Relational**
```text
< > <= >= == !=
```

**Logical**
```text
&& || !
```

**Assignment**
```text
= += -= *= /=
```

**Increment/decrement**
```text
++ --
```

**Bitwise**
```text
& | ^ ~ << >>
```

**Other**
```text
-> .
::
```

Use longest-match behavior correctly. For example, `==` must be recognized as one token rather than two assignment tokens.

### Task 6: Delimiters

Recognize:

```text
( )
{ }
[ ]
;
,
:
```

### Task 7: Comments and whitespace

Support:

```cpp
// Single-line comment

/*
   Multi-line comment
*/
```

Ignore whitespace while maintaining accurate source locations.

### Task 8: Preprocessor handling

Recognize basic preprocessor directives such as:

```cpp
#include <iostream>
#define MAX 100
```

Do not claim to implement the complete C/C++ preprocessor. Document the limitations and do not silently misinterpret unsupported directives.

### Task 9: Error handling

Detect:

- Invalid characters.
- Malformed numbers.
- Unterminated strings.
- Unterminated character literals.
- Unterminated block comments.
- Invalid escape sequences.

Every diagnostic should include line and column information wherever possible.

### Task 10: Lexer output

Provide a CLI command that accepts a source file and displays:

```text
TOKEN TYPE          LEXEME             LINE    COLUMN

KEYWORD             int                1       1
IDENTIFIER          main               1       5
LEFT_PAREN          (                  1       9
RIGHT_PAREN         )                  1       10
LEFT_BRACE          {                  1       12
KEYWORD             int                2       5
IDENTIFIER          x                  2       9
ASSIGNMENT          =                  2       11
INTEGER_LITERAL     10                 2       13
SEMICOLON           ;                  2       15
```

Use actual token names from the implementation. This is an illustrative output format.

### Task 11: Lexer testing

Create automated tests for:

1. Keywords.
2. Identifiers.
3. Integer literals.
4. Floating-point literals.
5. Character literals.
6. String literals.
7. Arithmetic operators.
8. Relational operators.
9. Logical operators.
10. Assignment operators.
11. Increment/decrement.
12. Bitwise operators.
13. Delimiters.
14. Comments.
15. Preprocessor directives.
16. Invalid characters.
17. Malformed literals.
18. Line and column tracking.

Include both positive and negative test cases.

### Example test input

```cpp
#include <iostream>

int main() {
    int x = 10;
    double price = 25.50;
    bool active = true;

    x++;

    if (x >= 10 && active) {
        std::cout << "OptiQ Compiler" << std::endl;
    }

    return 0;
}
```

The lexer should correctly tokenize this example, including `std`, `cout`, `<<`, `::`, and `endl`, without claiming that the parser or compiler can already process the complete program.

---

# Technical Requirements

- Use C++17.
- Use Flex for lexical analysis.
- Follow maintainable naming conventions.
- Separate token definitions from implementation where practical.
- Avoid unnecessary global state.
- Maintain accurate source locations.
- Provide meaningful compiler diagnostics.
- Keep the existing frontend independent.
- Avoid hardcoding example-specific behavior.
- Use automated tests.
- Document unsupported syntax.

# Development Workflow

Follow this sequence:

1. Inspect the repository.
2. Report the existing implementation.
3. Identify the safest architecture.
4. Establish a working baseline build.
5. Implement Week 1 foundations.
6. Test Week 1 changes.
7. Implement Week 2 lexer.
8. Test every lexer feature.
9. Run all existing regression tests.
10. Fix regressions before finishing.
11. Update documentation.
12. Produce a final implementation report.

Do not begin Week 3 parser implementation.

# Final Deliverables

At the end, provide:

1. Complete repository audit.
2. Updated directory structure.
3. All created and modified files.
4. Complete Flex lexer implementation.
5. CMake and Makefile changes.
6. Lexer test suite.
7. Sample C/C++ source files.
8. Sample tokenization outputs.
9. Updated README.
10. Architecture documentation.
11. Week 1 completion report.
12. Week 2 completion report.

# Acceptance Criteria

Week 1 is complete when:
- Existing OptiQ functionality remains intact.
- New frontend architecture is documented.
- C/C++ subset is explicitly specified.
- Build configuration works.

Week 2 is complete when:
- Flex recognizes all specified lexical categories.
- Valid source files produce correct tokens.
- Invalid input produces useful diagnostics.
- Line and column tracking work.
- Automated lexer tests pass.
- Existing compiler regression tests pass.

For every test, report:
- Test name.
- Input.
- Expected result.
- Actual result.
- PASS or FAIL.

Never report a test as PASS unless it was actually executed.

## Final Instruction

Focus exclusively on Week 1 and Week 2. Build a clean, maintainable, academically defensible foundation for OptiQ's C/C++ subset compiler while preserving the existing university mini-language compiler.

Do not implement the complete C or C++ language. Do not implement the parser, semantic analyzer, TAC generator, optimizer, or backend in this phase.
