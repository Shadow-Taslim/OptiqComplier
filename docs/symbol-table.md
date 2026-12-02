# C/C++ Symbol Table and Scopes

## Data model

The Week 4 table stores variables, functions, and parameters. Each `Symbol`
contains its name, category, type, numeric scope ID, declaration location, and
applicable function/parameter information. Function records additionally contain
return type, ordered parameter types, and whether a definition has been seen.

A `Scope` owns only its name-to-symbol index. The table owns scope objects with
`unique_ptr` and symbol records with a `deque`, keeping symbol addresses stable.
Scope parent links are non-owning and always point to table-owned scopes.

## Scope rules

- Scope 0 is the global scope.
- Each function definition receives `Function:name`, containing parameters and
  the outermost function-body declarations.
- Each nested compound statement receives a distinct `Block:N` scope.
- A `for` statement has its own block scope so its initializer remains visible
  in the condition, update, and body, but not after the loop.
- Leaving a scope restores its parent. Lookup searches current-to-parent scopes;
  current-scope lookup searches only one map.

A declaration in the current scope duplicates an existing name and is rejected.
A declaration in a nested scope may legally shadow an outer variable. There is
no function overloading: repeated compatible prototypes are accepted, a
prototype followed by a matching definition is accepted, conflicting signatures
are rejected, and a second definition is rejected.

## Analysis order

The semantic analyzer first pre-registers global variables and all function
signatures. It then analyzes global initializers and function bodies. This
allows calls to functions defined later in the translation unit while retaining
same-scope conflict detection. Parameters are registered before the body is
traversed.

## Visualization

`optiq_cpp --symbols program.cpp` runs semantic analysis and prints every
retained declaration in registration order:

```text
Name       Category   Type            Scope          Declaration
global     Variable   int             Global         1:5
add        Function   int(int, int)   Global         3:1
a          Parameter  int             Function:add   3:9
```

Function types use `return-type(parameter-types)`. Declaration positions are
one-based. The table is still printed when independent semantic errors occur;
the command then exits with status 3. The in-memory `scopes()` and `symbols()`
views support structural tests and future compiler phases.
