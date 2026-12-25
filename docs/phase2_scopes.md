# Lexical scopes (phase 2)

Run `bin/bminor --scan-scopes --highlight=none file.bminor` to inspect
the global scope, function-body scopes and nested block scopes. Combine
with `--diagnostics=json` for machine-readable diagnostics.

Global declarations are scanned first. Each accepted function definition
has one child scope containing its parameters and outer body locals.
Nested blocks introduce separate child scopes; siblings do not share
locals. Prototype parameter names are checked for duplicates but do not
introduce body bindings. Rejected function definitions are not traversed.

AST nodes in accepted bodies map to a scope; accepted local declarations
and parameters also map to persistent symbol IDs. The function header
node itself belongs to the enclosing global scope. Block ranges include
the closing brace or EOF for incomplete blocks. Cursor lookup returns the
deepest matching block or the global scope outside blocks.

Structural lookup is distinct from source-order visibility:
`lookupVisible` ignores declarations whose name token is after the query
byte offset and continues searching enclosing scopes. Thus a prior
prototype permits forward calls, and an earlier outer variable remains
visible before a shadowing declaration. A variable is visible from its
name token (including its initializer); definite initialization is a
separate future analysis. Parameters begin initialized; local variable
initialization is not yet inferred.

Duplicates in one lexical scope are errors. Shadowing an already visible
outer declaration is a warning, with distinct symbol IDs. Later global
declarations do not cause false shadow warnings.

This pass builds scopes and provides lookup; it does not yet resolve
identifier uses, check expression types or perform flow analysis.
The default phase-one CLI remains unchanged.
