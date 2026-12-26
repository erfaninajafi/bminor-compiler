# Expression type checking (phase 2)

Run `bin/bminor --check-types --ast --highlight=none file.bminor` to
annotate expression AST nodes and print their inferred types. Use
`--diagnostics=json` for structured errors. The flag automatically runs
global declaration collection, lexical scope construction and name
resolution, once each. Default phase-one behavior is unchanged.

Rules:
- Literals: integer, boolean, char, string. Identifiers use their symbol's type.
- Unary +/- and binary + - * / % require integers.
- Unary ! and binary && || require booleans.
- Ordering comparisons require integers and produce boolean.
- Equality/inequality require matching integer, boolean, char, or string.
  Arrays, void and functions cannot be compared.
- Assignment requires a writable variable or index expression with exactly
  the same structural type as its right operand. Compound assignment
  additionally requires integer operands. Assignment results are not lvalues.
  This implementation interprets the assignment requirement in the phase-two
  brief as exact structural matching, including same-type array variables.
- Indexing requires an array and integer index, and yields its element type.
  Nested arrays are handled recursively. An element is writable when its
  base is writable.
- Calls require a function type, exact arity and argument types, and yield
  the declared result type (including void).

No implicit conversion is performed. Invalid or unresolved expressions
are annotated with an error type, which suppresses dependent error
messages. Independent child expressions are still visited. Diagnostic
locations point at operator tokens, opening call/subscript delimiters or
the first token of a mismatched argument.

The result exposes typed expressions and assignability separately from
the textual AST annotation, for future statement/flow/IntelliSense passes.
Declaration types, initializer compatibility, and condition types are
validated by the separate [statement type pass](phase2_statement_types.md).
Return checking and definite initialization follow later. The original
phase-one syntax fixtures are not necessarily semantically valid.
