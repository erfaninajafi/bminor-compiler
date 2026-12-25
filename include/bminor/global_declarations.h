#pragma once

#include <iosfwd>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "bminor/ast.h"
#include "bminor/diagnostics.h"
#include "bminor/symbol_table.h"

namespace bminor {

// The symbol's original declaration remains the first visibility location.
// Definition and prototype sites are tracked separately for functions.
struct FunctionDeclarations {
  std::vector<SourceSite> prototypes;
  std::optional<SourceSite> definition;
};

struct GlobalDeclarations {
  SymbolTable symbols;
  std::map<SymbolId, FunctionDeclarations> functions;
  // The parsed Program must outlive consumers of these AST pointer keys.
  // Only accepted declarations are bound; rejected duplicates stay absent.
  std::unordered_map<const Decl*, SymbolId> bindings;
};

// Pass one: collect every global name without traversing bodies/initializers.
// Presence in this table alone does not grant source-order visibility.
GlobalDeclarations scanGlobalDeclarations(const Program& program, DiagnosticBag& diagnostics);
void dumpGlobalDeclarations(const GlobalDeclarations& result, std::ostream& out);

}  // namespace bminor
