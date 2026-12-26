# Name resolution (phase 2)

`bin/bminor --resolve-names --highlight=none file.bminor` resolves every
identifier expression in accepted declarations and prints reference lists
grouped by stable symbol ID. Use `--diagnostics=json` for JSON errors on
stderr. The flag may be combined with `--scan-scopes` and
`--scan-declarations`; the prerequisite passes run only once.

Resolution uses the nearest declaration visible at the identifier's byte
offset. This preserves lexical shadowing, parameter visibility, recursion,
and forward calls through an earlier prototype. A later declaration alone
does not authorize an earlier use. Unknown and not-yet-visible identifiers
produce semantic errors at the actual name token, without binding a symbol.

Each successful use records a symbol ID and access kind in the AST-keyed
result and a source site in the symbol table. Simple identifier assignment
is a write, compound assignment is read-write, and expressions/calls are
reads. A subscript assignment reads the array variable and index; an
element write is not a write to the variable holding the array reference.
The symbol's used flag reflects reads (including read-write). Definite
initialization is not inferred by this pass.

Synthetic names and rejected declaration initializers/bodies are skipped
to reduce cascading diagnostics. Type checking (including callable kinds,
lvalues, array indexing, argument/return types) and flow analysis follow
in separate passes. The default phase-one CLI remains unchanged.
