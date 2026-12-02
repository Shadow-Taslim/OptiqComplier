# C/C++ AST Design

## Purpose and scope

The C/C++ AST is the typed structural output of the Week 3 Bison parser and the
input to Week 4 semantic analysis. It represents the supported OptiQ subset, not
token sequences and not the complete C++ language. The same tree is intended to
support Week 5 IR generation without changing node ownership.

## Hierarchy

`Node` (also exposed as `ASTNode`) stores a `NodeKind` and `SourceLocation`, has
a virtual destructor, and declares const visitor dispatch. `Expression`,
`Statement`, and `Declaration` provide the principal categories.

- Translation unit: `ProgramNode` (`TranslationUnitNode` alias), plus
  `PreprocessorNode` and `UsingNamespaceNode` leaves.
- Functions: `FunctionDeclarationNode`, `FunctionDefinitionNode`, and
  `ParameterNode`.
- Declarations: `VariableDeclarationNode`; each declarator is represented as a
  separate node sharing the parsed type spelling.
- Statements: blocks, expression/empty/error statements, `if`, `while`, `for`,
  `do`-`while`, `return`, `break`, `continue`, and stream statements.
- Expressions: identifiers, literals, unary/binary expressions, assignments, and
  calls.

A separate `TypeSpecifierNode` or array node would not represent additional
grammar information, so none is introduced. Types are interpreted by the Week 4
type system rather than stored as tree-owned strings beyond the parser boundary.

## Ownership and lifetime

Every child is a `NodePtr`, which is `std::unique_ptr<Node>`. Lists are
`std::vector<NodePtr>`. There are no owning raw pointers, parent pointers, or
cycles. `ProgramNode` owns the complete successful translation unit. Destruction
is recursive and virtual; copying and moving the polymorphic base are disabled
to prevent slicing and ambiguous ownership.

The Bison actions construct nodes directly with `std::make_unique`. A failed
parse does not expose its recovered partial AST through `ParseResult`. Semantic
analysis borrows a const tree and stores inferred types externally, so analysis
does not transfer ownership or mutate the program structure.

## Visitor traversal

Each concrete node implements:

```cpp
void accept(ASTVisitor& visitor) const override;
```

`ASTVisitor` has a virtual method for every concrete node. Week 4 uses this for
semantic analysis; the AST structural tests also contain a collecting visitor
that checks actual parent/child traversal. Future TAC generation can implement
the same interface and use explicit temporary/result maps rather than altering
AST ownership.

## Source information

`SourceLocation` contains filename, starting line/column, ending line/column,
and the original character offset field used by the lexer. Locations are
one-based. Bison supplies start and end positions; the parser driver applies the
optional source filename recursively after a successful parse. Empty-file and
synthetic locations remain usable, while all ordinary parsed nodes retain their
actual token or production range.

## Printing

`printAst(const Node&, std::ostream&)` emits a stable indented tree with node
kind, details such as names/operators/literal values, and start positions. The
printer is generated from the actual nodes and never from sample-specific text.
`--ast` intentionally stops after syntax analysis; `--check` performs the full
frontend through semantic validation.

## Error and malformed-node policy

The grammar may create `ErrorStatementNode` internally during recovery, but a
failed parse returns no public program. Semantic visitors check nullable child
pointers before traversal and propagate the internal `Error` type to suppress
secondary type errors. This avoids unsafe casts through malformed public trees.
