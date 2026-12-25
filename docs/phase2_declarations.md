# Phase two: global declaration scan

Usage: `bin/bminor --scan-declarations --highlight=none source.bminor`.

The parser accepts a function header followed by a semicolon as a prototype,
for example `function f(x: integer): integer;`. A function with a block is a
definition. Omitting the return type still means void. A matching prototype and
definition share one global symbol; parameter names do not affect a signature.
Compatible repeated prototypes are accepted; multiple definitions, collisions
with variables, and incompatible signatures are errors. The symbol records its
first declaration site, while function metadata separately records each
prototype and the actual definition site.

Pass one scans the top-level AST only and does not resolve calls, evaluate
initializers, initialize variables, or create local scopes. Global collection
does not by itself permit forward references: source-order visibility and
reference binding are the responsibility of pass two. The scan is currently
opt-in to preserve phase-one behavior while semantic passes are developed.
