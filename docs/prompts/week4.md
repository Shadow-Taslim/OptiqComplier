# OptiQ Compiler — Week 4: AST and Semantic Analysis Implementation

**Completion date:** 2 December 2026


## 1. Role

Act as a senior compiler engineer and C++17 software architect specializing in:

- Compiler construction.
- Abstract Syntax Trees (AST).
- Semantic analysis.
- Symbol tables and scope management.
- Type systems and type checking.
- Flex and Bison integration.
- Compiler diagnostics.
- Automated compiler testing.

Your task is to implement Week 4 of OptiQ: complete the AST infrastructure and build a robust semantic analyzer for the supported C/C++ subset.

## 2. Project Context

- Project: OptiQ — C/C++ Subset Compiler.
- Repository: https://github.com/Shadow-Taslim/OptiqComplier
- Implementation language: C++17.
- Lexer: Flex.
- Parser: Bison.
- Build system: CMake.
- AST: C++.
- Target language: Defined C/C++ subset.

### Existing compiler pipeline

```text
C/C++ Source Code
       |
       v
Lexical Analysis (Flex)
       |
       v
Syntax Analysis (Bison)
       |
       v
Abstract Syntax Tree
       |
       v
Semantic Analysis
       |
       v
Symbol Table
       |
       v
Intermediate Representation (Future Week 5)
```

## 3. Critical Repository Instructions

Before implementation:

1. Inspect the entire existing repository.
2. Review Week 1 architecture.
3. Review Week 2 Flex lexer.
4. Review Week 3 Bison grammar and parser.
5. Inspect existing AST classes and interfaces.
6. Inspect the current test suite.
7. Run existing tests before making modifications.
8. Identify incomplete or inconsistent AST nodes.

Preserve existing working functionality.

Git requirements:

- Keep C/C++ as the primary OptiQ development direction.
- Preserve the original academic mini-language compiler.
- Do not delete or overwrite existing branches.
- Do not force-push.
- Do not commit or push without permission.
- Work on the approved development branch.

If the actual repository architecture differs from this prompt, adapt the implementation without unnecessarily restructuring working code.

---

# PART A — AST IMPLEMENTATION

## 4. Objective

Complete a maintainable Abstract Syntax Tree capable of representing every construct supported by the Week 3 parser.

The AST must represent program structure rather than merely storing token sequences.

### 4.1 AST node hierarchy

Create or improve the following node categories as required by the actual grammar.

**Base nodes**

- ASTNode
- Statement
- Expression
- Declaration

**Program nodes**

- ProgramNode
- TranslationUnitNode
- FunctionDefinitionNode
- FunctionDeclarationNode
- ParameterNode

**Declaration nodes**

- VariableDeclarationNode
- VariableDeclaratorNode
- TypeSpecifierNode

**Statement nodes**

- BlockStatementNode
- ExpressionStatementNode
- IfStatementNode
- WhileStatementNode
- ForStatementNode
- DoWhileStatementNode
- ReturnStatementNode
- BreakStatementNode
- ContinueStatementNode

**Expression nodes**

- BinaryExpressionNode
- UnaryExpressionNode
- AssignmentExpressionNode
- IdentifierNode
- LiteralNode
- FunctionCallNode
- ArrayAccessNode, only if arrays are supported.
- StreamOutputNode
- StreamInputNode

Do not create unused nodes merely to increase the class count.

### 4.2 AST ownership and memory management

Use modern C++ ownership:

- Prefer std::unique_ptr for AST ownership.
- Avoid unnecessary raw-pointer ownership.
- Ensure AST destruction is safe.
- Avoid memory leaks.
- Avoid circular ownership.
- Use virtual destructors for polymorphic base classes.
- Keep interfaces compatible with the existing Bison parser.

### 4.3 Source locations

Every relevant AST node should preserve source information:

- Filename where available.
- Starting line.
- Starting column.
- Ending line.
- Ending column.

Use the source-location mechanism already established in the lexer and parser.

### 4.4 AST visitor pattern

Implement an extensible AST traversal mechanism.

A visitor interface should support:

- Program traversal.
- Function traversal.
- Declaration traversal.
- Statement traversal.
- Expression traversal.

Design it so that Week 5 TAC generation can reuse the AST without modifying its fundamental structure.

### 4.5 AST printer

Implement a readable AST printer.

For example:

```text
Program
└── FunctionDefinition: main
    ├── ReturnType: int
    └── Block
        ├── VariableDeclaration
        │   ├── Type: int
        │   └── Variable: total
        │       └── Initializer: 0
        ├── ForStatement
        │   ├── Initialization
        │   ├── Condition
        │   ├── Increment
        │   └── Body
        │       └── CompoundAssignment
        └── ReturnStatement
            └── Literal: 0
```

The printer must reflect the actual parsed program.

Do not hardcode this example.

---

# PART B — SYMBOL TABLE

## 5. Objective

Implement a symbol table that stores declarations and supports nested scopes.

### 5.1 Symbol information

Each symbol should contain the information appropriate to its category:

- Symbol name.
- Symbol category.
- Data type.
- Scope identifier.
- Declaration line and column.
- Storage or parameter information where applicable.
- Function return type and parameter types for functions.

Supported symbol categories should include:

- Variables.
- Functions.
- Parameters.

### 5.2 Scope management

Support:

- Global scope.
- Function scope.
- Nested block scope.
- Scope entry.
- Scope exit.
- Parent scope relationships.
- Symbol lookup.
- Current-scope lookup.

Example:

```cpp
int globalValue = 10;

int main() {
    int x = 20;

    {
        int y = 30;
        x = x + y;
    }

    return 0;
}
```

The symbol table must correctly distinguish global, function, and nested-block declarations.

### 5.3 Redeclaration rules

Detect duplicate declarations in the same scope.

Example:

```cpp
int main() {
    int x = 10;
    int x = 20;
    return 0;
}
```

Report the second declaration as a semantic error.

Do not incorrectly reject legal shadowing in nested scopes.

Example:

```cpp
int main() {
    int x = 10;

    {
        int x = 20;
    }

    return 0;
}
```

### 5.4 Symbol table visualization

Provide a CLI representation:

```text
SYMBOL TABLE

Name       Category    Type       Scope
---------------------------------------
globalValue Variable   int        Global
main       Function    int        Global
x          Variable    int        Function:main
y          Variable    int        Block:2
```

Use actual information from the parsed program.

---

# PART C — SEMANTIC ANALYSIS

## 6. Objective

Implement semantic validation over the AST using the symbol table.

Semantic analysis must be a separate compiler phase after successful parsing.

### 6.1 Type system

Initially support:

- int
- float
- double
- char
- bool
- void

Implement type representation using a maintainable C++ type system.

Define explicit rules for numeric promotion and assignment compatibility.

Do not silently assume that all types are interchangeable.

### 6.2 Declaration checking

Detect:

- Duplicate declarations in the same scope.
- Invalid declaration types.
- Invalid variable initialization.
- Invalid function declarations where covered by the subset.

### 6.3 Identifier checking

Detect:

- Use of undeclared variables.
- Use of undeclared functions.
- Invalid symbol references.
- Invalid variable usage in expressions.

Example:

```cpp
int main() {
    x = 10;
    return 0;
}
```

Expected: undeclared identifier `x`.

### 6.4 Assignment checking

Validate:

- Assignment target is a modifiable variable.
- Source and destination types are compatible.
- Compound assignments use compatible operands.
- Invalid assignment expressions are rejected.

Example:

```cpp
int main() {
    int x;
    x = "hello";
    return 0;
}
```

Expected: incompatible assignment types.

### 6.5 Expression type checking

Validate binary and unary expressions.

Arithmetic operators:

- + 
- -
- *
- /
- %

Relational operators:

- <
- >
- <=
- >=

Equality operators:

- ==
- !=

Logical operators:

- &&
- ||

Unary operators:

- !
- unary +
- unary -

Bitwise operators only if they are included in the implemented subset.

Define the result type of each supported operation.

Examples:

```cpp
int x = 10 + 20;
double y = 10.5 + 20.5;
bool result = x > 10;
```

Detect invalid operations:

```cpp
int main() {
    bool result = true + false;
    return 0;
}
```

### 6.6 Numeric conversions

Define and implement supported conversions.

At minimum, explicitly handle:

- char to int where supported.
- int to float.
- int to double.
- float to double.

Distinguish valid widening conversions from potentially unsafe narrowing conversions.

Do not silently introduce implicit conversions that are outside the documented subset.

### 6.7 Condition checking

Conditions in:

- if
- if-else
- while
- for
- do-while

must follow the subset's defined condition-conversion rules.

Document whether conditions require bool or allow scalar conversion.

### 6.8 Function checking

Implement semantic checks for supported functions:

- Function declaration registration.
- Function definition registration.
- Duplicate function definitions.
- Parameter type validation.
- Argument count validation.
- Argument type compatibility.
- Return type validation.
- Return statement validity.

Example:

```cpp
int add(int a, int b) {
    return a + b;
}

int main() {
    int result = add(10, 20);
    return 0;
}
```

The analyzer should validate the function call against its declaration or definition.

### 6.9 Return checking

Detect:

- Return value in void functions, according to the subset's rules.
- Missing return expression in non-void functions.
- Incompatible return types.
- Invalid return statements outside functions.

Implement control-flow completeness checks only if the language specification explicitly requires them. Do not claim complete C++ return-path analysis.

### 6.10 Stream operations

Validate supported C++ stream operations only to the extent that their semantics are defined in the subset.

Recognize supported identifiers such as:

- cout
- cin
- endl
- std::cout
- std::cin
- std::endl

Do not claim full standard-library semantic analysis.

---

# PART D — SEMANTIC DIAGNOSTICS

## 7. Error Reporting

Implement structured diagnostics with:

- Severity.
- Error code.
- Filename.
- Line.
- Column.
- Clear message.
- Related declaration location where applicable.

Example:

```text
program.cpp:5:5: error[SEM001]:
use of undeclared identifier 'x'

program.cpp:8:9: error[SEM002]:
redeclaration of variable 'total'

program.cpp:12:14: error[SEM003]:
incompatible types in assignment:
cannot assign string to int
```

Use stable diagnostic codes.

Avoid duplicate or cascading semantic errors.

Where appropriate, continue analyzing independent statements after an error so multiple useful diagnostics can be reported in one compilation.

Do not perform unsafe AST operations after encountering malformed nodes.

---

# PART E — CLI INTEGRATION

## 8. Required CLI Commands

Add or extend:

```bash
optiq --ast program.cpp
optiq --symbols program.cpp
optiq --semantic program.cpp
optiq --check program.cpp
```

Expected behavior:

- `--ast`: Parse and display the AST.
- `--symbols`: Display symbol table information.
- `--semantic`: Run semantic analysis and display diagnostics.
- `--check`: Run the complete frontend pipeline through semantic validation.

Use the existing CLI conventions where possible.

Example:

```text
OptiQ Compiler

Source: program.cpp

Lexer: SUCCESS
Parser: SUCCESS
AST: GENERATED
Symbol Table: GENERATED
Semantic Analysis: SUCCESS

No semantic errors found.
```

---

# PART F — TESTING

## 9. Automated Tests

Create a comprehensive semantic and AST test suite.

### AST tests

1. Simple program AST.
2. Variable declaration AST.
3. Function AST.
4. Binary expression AST.
5. Unary expression AST.
6. If statement AST.
7. While loop AST.
8. For loop AST.
9. Function call AST.
10. Return statement AST.
11. Nested block AST.
12. Stream operation AST.

### Symbol table tests

1. Global declarations.
2. Function scope.
3. Nested block scope.
4. Scope entry and exit.
5. Variable lookup.
6. Parent scope lookup.
7. Same-scope redeclaration.
8. Legal nested shadowing.
9. Function registration.
10. Parameter registration.

### Semantic tests

1. Valid declaration.
2. Undeclared variable.
3. Duplicate declaration.
4. Valid assignment.
5. Invalid assignment.
6. Valid arithmetic expression.
7. Invalid arithmetic expression.
8. Valid logical expression.
9. Invalid logical expression.
10. Valid relational expression.
11. Valid numeric conversion.
12. Invalid numeric conversion.
13. Valid function call.
14. Incorrect argument count.
15. Incorrect argument type.
16. Valid return statement.
17. Invalid return type.
18. Invalid condition type.
19. Valid nested scope.
20. Invalid nested-scope access.

For every test, record:

- Test name.
- Source input.
- Expected result.
- Actual result.
- PASS or FAIL.

Test AST structure, not only printed output.

---

# PART G — DOCUMENTATION

## 10. Update Documentation

Update:

- README.md
- docs/architecture.md
- docs/cpp-subset-spec.md
- docs/ast-design.md
- docs/symbol-table.md
- docs/semantic-analysis.md
- docs/development-roadmap.md

Document:

- AST hierarchy.
- AST ownership.
- Visitor architecture.
- Symbol categories.
- Scope rules.
- Type system.
- Type conversion rules.
- Function semantics.
- Diagnostic codes.
- Supported and unsupported constructs.
- Build and testing instructions.

Never describe OptiQ as a complete C++ compiler.

---

# PART H — DEVELOPMENT WORKFLOW

## 11. Required Implementation Sequence

Follow this exact sequence:

1. Inspect repository.
2. Identify Week 3 parser and AST state.
3. Run existing tests.
4. Review grammar-to-AST compatibility.
5. Finalize AST hierarchy.
6. Complete AST construction.
7. Implement AST visitor/traversal.
8. Implement AST printer.
9. Implement symbol table.
10. Implement scope management.
11. Implement type representation.
12. Implement semantic analyzer.
13. Implement function checking.
14. Implement structured diagnostics.
15. Integrate CLI commands.
16. Add automated tests.
17. Run all new tests.
18. Run all existing regression tests.
19. Fix regressions.
20. Update documentation.
21. Produce final Week 4 report.

Do not begin Week 5 TAC generation.

---

# PART I — ACCEPTANCE CRITERIA

## 12. Week 4 Completion Requirements

Week 4 is complete only when:

- All supported parser constructs have appropriate AST representations.
- AST ownership is memory-safe.
- AST traversal works.
- AST printer works.
- Source locations are preserved.
- Symbol table supports nested scopes.
- Same-scope redeclaration is detected.
- Legal shadowing works.
- Undeclared identifiers are detected.
- Assignment types are checked.
- Expression types are checked.
- Numeric conversion rules are enforced.
- Function arguments are validated.
- Return types are checked.
- Condition types are checked.
- Diagnostics include source locations.
- CLI semantic commands work.
- Automated tests pass.
- Week 1–3 regression tests remain successful.
- Existing academic compiler remains functional.

Do not claim completion without executing tests.

---

# PART J — FINAL DELIVERABLES

## 13. Required Outputs

Provide:

1. Updated AST header and source files.
2. AST visitor implementation.
3. AST printer.
4. Symbol table implementation.
5. Scope management implementation.
6. Type system implementation.
7. Semantic analyzer implementation.
8. Diagnostic infrastructure.
9. CLI integration.
10. Automated tests.
11. Sample valid C/C++ programs.
12. Sample semantically invalid programs.
13. Updated documentation.
14. Build instructions.
15. Week 4 completion report.

The final report must include:

- Files created.
- Files modified.
- Architecture changes.
- Implemented semantic rules.
- Unsupported features.
- Build results.
- Test results.
- Known limitations.
- Recommended Week 5 tasks.

## Final Instruction

Implement only Week 4: AST completion and semantic analysis.

Use the actual AST produced by the Week 3 parser. Do not replace the parser with hardcoded examples or simulated analysis.

Prioritize correctness, memory safety, clear scope handling, type-system consistency, useful diagnostics, and compatibility with future TAC generation.

Do not implement Week 5 TAC generation or Week 6 optimization.
