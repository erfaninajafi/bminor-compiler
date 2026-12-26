#pragma once

#include "bminor/expression_types.h"

namespace bminor {

// Validate declaration syntax types and context-specific expression types.
// Expression errors are not repeated. Returns are checked by a separate pass.
void checkDeclarationAndStatementTypes(const Program& program,
                                       const NameResolution& names,
                                       const ExpressionTypes& expressions,
                                       DiagnosticBag& diagnostics);

} // namespace bminor
