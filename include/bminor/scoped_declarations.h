#pragma once

#include <iosfwd>
#include <unordered_map>
#include <vector>

#include "bminor/global_declarations.h"

namespace bminor {

// Inclusive offsets: a closing brace (or recovered EOF) is inside its block.
struct ScopeRange {
  ScopeId scope;
  std::size_t begin;
  std::size_t end;
};

struct ScopedDeclarations {
  GlobalDeclarations globals;
  // AST pointer keys remain valid for the lifetime of the parsed Program.
  std::unordered_map<const Node*, ScopeId> nodeScopes;
  std::unordered_map<const Node*, SymbolId> localBindings;
  std::vector<ScopeRange> ranges;

  ScopeId scopeAt(std::size_t offset) const;
};

// Lexical lookup with declaration-before-use; continue searching outer
// scopes if a nearer declaration is still ahead of the requested offset.
std::optional<SymbolId> lookupVisible(const SymbolTable& symbols, ScopeId scope,
                                      const std::string& name, std::size_t offset);

ScopedDeclarations buildScopes(const Program& program, GlobalDeclarations globals,
                                DiagnosticBag& diagnostics);
void dumpScopes(const ScopedDeclarations& result, std::ostream& out);

} // namespace bminor
