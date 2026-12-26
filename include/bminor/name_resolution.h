#pragma once

#include <iosfwd>
#include <unordered_map>

#include "bminor/scoped_declarations.h"

namespace bminor {

struct ResolvedUse {
  SymbolId symbol;
  AccessKind access;
};

struct NameResolution {
  ScopedDeclarations scoped;
  // Only successfully resolved identifier expressions are bound.
  // The parsed Program must outlive these AST pointer keys.
  std::unordered_map<const IdentifierExpr*, ResolvedUse> bindings;
};

// Resolves identifier uses once over the previously built lexical scopes.
// Type checking and definite initialization remain separate passes.
NameResolution resolveNames(const Program& program, ScopedDeclarations scoped,
                            DiagnosticBag& diagnostics);
void dumpReferences(const NameResolution& result, std::ostream& out);

} // namespace bminor
