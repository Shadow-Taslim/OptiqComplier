# OptiQ C/C++ Common Subset Specification

## 1. Status and purpose

OptiQ's primary source language is an explicitly limited common subset of C and
C++. **Weeks 1–4 implement lexical analysis, syntax analysis, a typed AST,
scoped symbols, and semantic analysis.** `--check` proves conformance to the
rules in this document; it does not prove executability, linking, or runtime
behavior. `--parse` and `--ast` remain syntax-only modes.

The source character set is plain text. Keywords are lowercase and
case-sensitive. Source locations are one-based; a tab advances the column by one.
No complete C or C++ implementation is claimed.

## 2. Lexical structure

### 2.1 Keywords and parser-reserved names

The Flex lexer classifies these as `KEYWORD` tokens:

```text
int float double char bool void
if else while for do return break continue
true false
```

Week 4 parses `break;` and `continue;` and semantically requires them inside a
loop. The parser additionally reserves the identifier spellings `using`,
`namespace`, `std`, `cout`, `cin`, and `endl` for namespace and stream syntax.
They are not available as ordinary identifiers in this subset.

### 2.2 Identifiers

```text
identifier ::= (letter | "_") (letter | digit | "_")*
```

Examples: `x`, `total`, `studentName`, `_value`, and `counter123`.

### 2.3 Integer and floating-point literals

Decimal integer literals contain one or more digits: `0`, `42`, `1000`.
Hexadecimal, octal, binary, exponent, and integer-suffix forms are unsupported.
A leading minus is a separate unary operator.

```text
floating_literal ::= digit+ "." digit+ ("f" | "F")?
```

Examples: `3.14`, `0.5`, `25.50`, `1.25f`, and `2.0F`. Exponent notation, `.5`,
`1.`, and long-double suffixes are rejected. Forms such as `123abc`, `12.3.4`,
`1e3`, and `1.0ff` produce malformed-numeric-literal diagnostics.

### 2.4 Character and string literals

Simple character literals (`'a'`, `'Z'`) and string literals (`"Hello World"`)
are supported. A character literal contains exactly one character or one valid
escape. Supported escapes are:

```text
\n  \t  \\  \"  \'
```

Other escapes, raw newlines in literals, empty/multi-character character
literals, and unterminated literals are diagnosed.

### 2.5 Operators and delimiters

| Category | Operators |
| --- | --- |
| Arithmetic | `+` `-` `*` `/` `%` |
| Relational/equality | `<` `>` `<=` `>=` `==` `!=` |
| Logical | `&&` `||` `!` |
| Assignment | `=` `+=` `-=` `*=` `/=` |
| Increment/decrement | `++` `--` |
| Bitwise | `&` `|` `^` `~` |
| Stream insertion/extraction | `<<` `>>` |
| Tokenized but not parsed | `->` `.` `[` `]` `:` |

Delimiters used by the grammar are `( ) { } ; ,`. `::` is accepted only in the
documented qualified stream/manipulator forms. Flex longest-match behavior keeps
`==`, `+=`, `++`, `<<`, and `::` as single tokens.

### 2.6 Comments and whitespace

`//` starts a line comment. `/* ... */` is a non-nesting block comment. Comments
and whitespace are discarded while their characters still contribute to source
locations. An unterminated block comment is an error.

### 2.7 Limited preprocessor recognition

At the start of a line, optionally after spaces or tabs, these forms produce a
single `PREPROCESSOR` token and a corresponding AST node:

```cpp
#include <iostream>
#include <vector>
#include "local.hpp"
#define MAX 100
#define EMPTY
```

`#include` requires an angle-bracket or quoted header. `#define` requires a valid
identifier. Other directives are rejected. There is **no macro expansion, file
inclusion, conditional compilation, or full preprocessor**.

## 3. Program and declaration grammar

The following notation summarizes the implemented Bison grammar; it is not a
complete ISO C/C++ grammar.

```text
translation-unit       ::= external-declaration*
external-declaration   ::= preprocessor-directive
                         | "using" "namespace" "std" ";"
                         | variable-declaration
                         | function-prototype
                         | function-definition

variable-declaration   ::= value-type init-declarator ("," init-declarator)* ";"
init-declarator        ::= identifier ("=" assignment-expression)?
value-type             ::= "int" | "float" | "double" | "char" | "bool"
return-type            ::= value-type | "void"

function-prototype     ::= return-type identifier "(" parameters? ")" ";"
function-definition    ::= return-type identifier "(" parameters? ")" block
parameters             ::= parameter ("," parameter)*
parameter              ::= value-type identifier
```

An empty translation unit is valid. Global and local variable declarations are
supported. Multiple declarators are supported in ordinary declarations. A `for`
initializer permits only one declarator. `void` is accepted for function return
types and rejected for variables and parameters with an explicit diagnostic.
Function overloading, templates, default arguments, and unnamed parameters are
outside the subset.

## 4. Statements

```text
statement              ::= block
                         | expression ";"
                         | ";"
                         | if-statement
                         | while-statement
                         | for-statement
                         | do-while-statement
                         | "return" expression? ";"
                         | "break" ";"
                         | "continue" ";"
                         | stream-output ";"
                         | stream-input ";"

block                  ::= "{" (variable-declaration | statement)* "}"
if-statement           ::= "if" "(" expression ")" statement
                         | "if" "(" expression ")" statement "else" statement
while-statement        ::= "while" "(" expression ")" statement
do-while-statement     ::= "do" statement "while" "(" expression ")" ";"
for-statement          ::= "for" "(" for-init condition? ";" expression? ")" statement
for-init               ::= ";"
                         | value-type init-declarator ";"
                         | expression ";"
condition              ::= expression
```

The `for-init` notation includes its own first semicolon; `condition` is followed
by the second. Empty initialization, condition, and update clauses are accepted.
An `else` binds to the nearest unmatched `if`. Blocks may be nested and may mix
supported declarations and statements.

## 5. Expressions, precedence, and associativity

Expressions include integer, floating, character, string, and boolean literals;
identifiers; parentheses; unary and binary operators; assignment; calls; and
prefix/postfix increment/decrement. There is no comma operator.

From lowest to highest precedence:

| Level | Operators | Associativity |
| --- | --- | --- |
| 1 | `=`, `+=`, `-=`, `*=`, `/=` | Right; target must be an identifier |
| 2 | `||` | Left |
| 3 | `&&` | Left |
| 4 | `|` | Left |
| 5 | `^` | Left |
| 6 | `&` | Left |
| 7 | `==`, `!=` | Left |
| 8 | `<`, `>`, `<=`, `>=` | Left |
| 9 | `+`, `-` | Left |
| 10 | `*`, `/`, `%` | Left |
| 11 | Prefix `++`, `--`, `+`, `-`, `!`, `~` | Right |
| 12 | Calls, postfix `++`, postfix `--` | Left |
| 13 | Literals, identifiers, parenthesized expressions | Primary |

Therefore `10 + 5 * 2` has `+` at the AST root with `5 * 2` as its right child,
and `x = y = 1` nests the second assignment in the first assignment's value.
General shift expressions are deliberately unsupported: `<<` and `>>` belong to
stream statements. Week 4 validates operand types, assignment compatibility,
and modifiable targets according to Section 9.

## 6. Function calls

```text
postfix-expression     ::= primary-expression
                         | postfix-expression "(" arguments? ")"
                         | postfix-expression "++"
                         | postfix-expression "--"
arguments              ::= expression ("," expression)*
```

Empty and populated argument lists are recognized. Week 4 checks whether the
callee exists and is callable, then validates argument count and conversion.

## 7. C++ stream syntax

```text
stream-output          ::= output-stream "<<" stream-element
                           ("<<" stream-element)*
output-stream          ::= "cout" | "std" "::" "cout"
stream-element         ::= assignment-expression | "endl" | "std" "::" "endl"

stream-input           ::= input-stream ">>" identifier (">>" identifier)*
input-stream           ::= "cin" | "std" "::" "cin"
```

Examples:

```cpp
cout << "Hello World" << endl;
std::cout << "Hello World" << std::endl;
cin >> x;
std::cin >> x >> y;
```

These forms build `StreamOutputNode` or `StreamInputNode` objects. The TAC
backend lowers `Read`/`Write` through the C runtime `scanf`/`printf` functions
for the supported scalar and string-literal cases. `endl` is discarded by TAC,
so it currently has no generated newline or flush behavior.

## 8. Typed AST and traversal

The AST is separate from the grammar and uses `std::unique_ptr` ownership. Every
node stores a source filename and start/end range. Implemented categories are:

- `ProgramNode`, `FunctionDeclarationNode`, `FunctionDefinitionNode`, and
  `ParameterNode`.
- `VariableDeclarationNode`, `BlockStatementNode`, `ExpressionStatementNode`,
  `EmptyStatementNode`, and `ErrorStatementNode`.
- `IfStatementNode`, `WhileStatementNode`, `ForStatementNode`,
  `DoWhileStatementNode`, `ReturnStatementNode`, `BreakStatementNode`, and
  `ContinueStatementNode`.
- `IdentifierNode`, `LiteralNode`, `UnaryExpressionNode`,
  `BinaryExpressionNode`, `AssignmentExpressionNode`, and `FunctionCallNode`.
- `StreamOutputNode`, `StreamInputNode`, `PreprocessorNode`, and
  `UsingNamespaceNode`.

Every concrete node implements const `ASTVisitor` dispatch. `optiq_cpp --ast`
prints the actual parsed tree and does not run semantics. Recovered error nodes
may exist internally during parsing, but failed parses do not expose a partial
AST through `ParseResult` or the CLI. See [ast-design.md](ast-design.md).

## 9. Semantic validation

Semantic analysis runs only after successful parsing. Global variables and all
function signatures are pre-registered; global initializers and function bodies
are then checked using the real AST. Global, function, nested-block, and `for`
scopes support parent lookup, same-scope redeclaration errors, and legal nested
shadowing. Parameters belong to their function scope.

The declarable types are `int`, `float`, `double`, `char`, `bool`, and function
return `void`. Identity and documented widening conversions are implicit:
`char`→`int`, `char`/`int`→`float`, `char`/`int`/`float`→`double`. Other
conversions, including floating-to-integer and Boolean/numeric conversions, are
rejected. Numeric promotion chooses `double`, then `float`, then `int`; `char`
promotes to `int` for arithmetic/bitwise results.

Arithmetic requires numeric operands; `%` and bitwise operators require
`char`/`int`. Relational, equality, and logical operators return `bool`.
Conditions and logical operators accept scalar values. Assignment targets and
stream-input targets must be modifiable variables or parameters. Function calls
check existence, parameter count, and argument conversion. Return expressions
use the same conversion rules as assignment. `break` and `continue` require a
loop context.

Repeated identical function prototypes and a prototype followed by a matching
definition are valid. Overloading, conflicting signatures, and duplicate
definitions are invalid. The analyzer checks individual return statements, not
complete return-path coverage. Full rules and diagnostic codes are in
[semantic-analysis.md](semantic-analysis.md); scope storage is described in
[symbol-table.md](symbol-table.md).

## 10. Diagnostics, recovery, and CLI result

The lexer reports invalid characters, malformed numeric literals, invalid
escapes, malformed literals, unterminated comments, and unsupported directives.
The Bison parser reports unexpected tokens with one-based locations and concise
expected-token information where available. Semicolon recovery never converts
an invalid source into a successful result.

Semantic diagnostics have stable codes `SEM001`–`SEM017`, severity, filename,
line, column, and message. Related declaration notes are included where useful.
Independent statements are analyzed after an error, while the internal error
type suppresses most cascading operand diagnostics.

```sh
optiq_cpp --tokens program.cpp
optiq_cpp --parse program.cpp
optiq_cpp --ast program.cpp
optiq_cpp --symbols program.cpp
optiq_cpp --semantic program.cpp
optiq_cpp --check program.cpp
optiq_cpp --asm program.cpp -o build/output/program.s
optiq_cpp --exe program.cpp -o build/output/program.exe
optiq_cpp --exe --optimized program.cpp -o build/output/program-opt.exe
```

The default is `--tokens`. All modes accept standard input when no file is given.
`--symbols` prints actual declarations after analysis; `--semantic` prints
semantic status/diagnostics; `--check` prints every frontend stage. Exit `0`
means the requested operation succeeded, `2` means lexical/syntax failure, `3`
means semantic failure, and `1` means command-line, file-I/O, or internal
failure. `--exe` also requires a native 64-bit Windows MinGW-w64 environment;
backend and toolchain errors return `1`. Later phases never run after an
earlier-phase failure.

## 11. Backend contract and remaining limits

The backend consumes structured TAC and emits x86-64 Windows GNU assembler
syntax for MinGW-w64. It uses Windows x64 register/stack calling rules, stack
slots for locals and temporaries, zero-initialized globals, static data for
same-typed literal global initializers, a CRT constructor for remaining global
initializer TAC, and `printf`/`scanf`/`fflush` for stream I/O.
`--exe` invokes the MinGW-w64 `g++` driver to assemble and link. The optional
`--optimized` flag feeds the existing optimizer's TAC copy into either backend
mode.

Executable generation requires a 64-bit Windows MinGW-w64 installation with
`g++`, GNU assembler/linker support, and the C runtime. String input is rejected
because the subset does not define bounded string buffers. Frames requiring
Windows stack probing are also rejected instead of emitting an unsafe prologue.

The current TAC does not carry explicit conversion instructions or prototype
signatures. The backend applies widening conversions where the target type is
available from the destination, a defined function's parameter declarations,
or `FunctionBegin`; prototype-only calls are rejected. It does not change TAC.
`endl` is lost before backend lowering. Global initialization order across
translation units and the full C++ runtime model are not implemented.

## 12. Language features outside the implemented subset

Complete C or C++, pointers, arrays, structs/unions/enums, classes, inheritance,
templates, function overloading, exceptions, references, casts, switch
statements, general member/namespace qualification, general shift expressions,
full preprocessing, full standard-library semantics, return-path completeness,
function overloading, object-file generation controls, and general-purpose
linking/runtime support are outside the subset. The academic `.mc` frontend
continues to stop at its own TAC output.
