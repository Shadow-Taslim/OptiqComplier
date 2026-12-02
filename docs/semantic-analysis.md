# C/C++ Semantic Analysis

## Phase contract

`SemanticAnalyzer::analyze` accepts the real `ProgramNode` returned by the Flex
and Bison frontend. It builds a scoped symbol table, validates names/types, and
returns false if any error diagnostic was emitted. Parsing and semantic analysis
are separate: no semantic phase runs after lexical or syntax failure.

The analyzer may be reused; each call resets scopes, symbols, diagnostics, and
expression-type cache. Independent statements continue after errors. The
internal `Error` type prevents most follow-on diagnostics from an already
invalid expression.

## Types and literals

The maintainable `Type`/`TypeKind` model supports `int`, `float`, `double`,
`char`, `bool`, and `void`, plus internal `string` and `Error` types. String is
used only to diagnose literal misuse and to permit stream output; it is not a
declarable subset type. Unsuffixed floating literals are `double`; `f`/`F`
suffixes produce `float`. Integer, character, and Boolean literals have their
corresponding types.

## Assignment and conversion

Implicit assignment/return/argument conversion permits identity and these
widening conversions:

| Source | Permitted destinations |
| --- | --- |
| `char` | `char`, `int`, `float`, `double` |
| `int` | `int`, `float`, `double` |
| `float` | `float`, `double` |
| `double` | `double` |
| `bool` | `bool` |

Narrowing, Boolean/numeric conversion, string assignment, and void assignment
are rejected. Assignment targets must resolve to variables or parameters, not
functions. Compound assignments require numeric operands and reject a promoted
result that would narrow back to the destination. No implicit conversion outside
this table is assumed.

## Expression rules

- `+`, `-`, `*`, `/`: numeric operands (`char` and `int`, optionally with
  `float`/`double`); usual subset promotion chooses `double`, then `float`, then
  `int`. Boolean arithmetic is invalid.
- `%`: `char`/`int` operands only; result is `int`.
- `<`, `>`, `<=`, `>=`: numeric operands; result is `bool`.
- `==`, `!=`: two numeric operands or two `bool` operands; result is `bool`.
- `&&`, `||`, and `!`: scalar operands (`bool` or numeric); result is `bool`.
- `&`, `|`, `^`, and `~`: `char`/`int` operands; result is `int`.
- Unary `+`/`-`: numeric operand; `char` promotes to `int`, other numeric types
  are preserved.
- Prefix/postfix `++`/`--`: a modifiable numeric variable; result preserves its
  type.

An identifier used as a value must name a variable or parameter. A function
name cannot be used as a value.

## Conditions and loop control

`if`, `while`, `for`, and `do`-`while` conditions accept scalar values and reject
strings, void expressions, and erroneous expressions. An omitted `for`
condition is valid. `break` and `continue` are accepted only inside a loop body;
there is no `switch` context.

## Functions and returns

All function declarations/definitions are pre-registered. Calls must name a
function and match its ordered parameter count. Each argument uses the explicit
assignment-conversion table. Conflicting declarations and duplicate definitions
are diagnosed; identical repeated prototypes and a prototype/definition pair
are valid.

A void function may use `return;` but not return a value. A non-void `return`
must contain an expression compatible with the declared return type. `return;`
in a non-void function is rejected. The analyzer does **not** claim control-flow
path completeness: a non-void function that reaches its closing brace without a
return is not currently diagnosed. Calls to declared-but-undefined functions
pass this frontend phase because linking is outside OptiQ Week 4.

## Streams

`cout`/`std::cout` output accepts supported scalar and string expressions and
recognizes `endl`/`std::endl`. `cin`/`std::cin` targets must be declared,
modifiable variables or parameters. This is subset validation only; no standard
library implementation, overload resolution, formatting, or runtime I/O is
modeled.

## Stable diagnostic codes

| Code | Meaning |
| --- | --- |
| `SEM001` | Undeclared identifier |
| `SEM002` | Same-scope redeclaration or declaration conflict |
| `SEM003` | Incompatible initialization or assignment |
| `SEM004` | Invalid declaration/parameter/return type |
| `SEM005` | Invalid operator or operand types |
| `SEM006` | Invalid condition type |
| `SEM007` | Conflicting function declaration |
| `SEM008` | Duplicate function definition |
| `SEM009` | Function argument count mismatch |
| `SEM010` | Function argument type mismatch |
| `SEM011` | Invalid or incompatible return |
| `SEM012` | Return outside a function |
| `SEM013` | `break`/`continue` outside a loop |
| `SEM014` | Invalid stream operation |
| `SEM015` | Undeclared function call |
| `SEM016` | Invalid symbol reference or non-function call |
| `SEM017` | Non-modifiable or invalid assignment target |

Diagnostics contain severity, stable code, filename, line, column, and message.
Redeclaration/signature errors include a related note with the previous
declaration location. CLI form:

```text
program.cpp:5:5: error[SEM001]: use of undeclared identifier 'x'
program.cpp:8:9: error[SEM002]: redeclaration of 'total'
program.cpp:3:9: note: previous declaration of 'total'
```
