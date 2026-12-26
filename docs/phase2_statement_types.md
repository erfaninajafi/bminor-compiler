# Declaration and statement type checking

The existing `--check-types` flag now checks declaration and statement
contexts after expression inference. The phase-one default remains unchanged.

* Variables and named parameters require a value type: integer, boolean,
  char, string, or a recursively valid array. Bare `array` and arrays of
  void are rejected. Only a function result may be void.
* An initializer must have exactly the declared type; there is no implicit
  conversion. Nested arrays use structural type equality as in expression
  checking.
* If, while, and a present for-condition must be boolean. Omitted
  for-conditions are allowed.
* Print arguments must be scalar values (integer, boolean, char, string);
  printing an array, function, or void expression is rejected.

Invalid declarations carry an error type in the symbol table, so references
to them do not cause secondary expression diagnostics. A missing parser
type, rejected duplicate declaration, or missing expression type does not
cause additional dependent errors. Explicit invalid types are located at
the relevant type token; context mismatches point at the expression's
first source token.

Return statements and definite initialization remain separate later
passes. This step does not enforce that control-flow paths return a value.
