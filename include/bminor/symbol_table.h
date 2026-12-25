#pragma once

#include <cstddef>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "bminor/semantic_type.h"
#include "bminor/source.h"

namespace bminor {

using SymbolId = std::size_t;
using ScopeId = std::size_t;

enum class SymbolKind { Variable, Function, Parameter };
enum class AccessKind { Read, Write, ReadWrite };

struct SourceSite {
  std::string file;
  SourceLocation loc;
};

struct SymbolReference {
  SourceSite site;
  AccessKind access;
};

struct Symbol {
  SymbolId id;
  std::string name;
  SymbolKind kind;
  SemanticType type; // Function types carry the complete signature.
  ScopeId scope;
  SourceSite definition;
  std::vector<SymbolReference> references;
  bool initialized = false;
  bool used = false;
};

struct Scope {
  ScopeId id;
  std::optional<ScopeId> parent;
  std::vector<ScopeId> children;
  std::map<std::string, SymbolId> names;
};

struct DeclareResult {
  std::optional<SymbolId> inserted;
  std::optional<SymbolId> duplicate;
  std::optional<SymbolId> shadowed;
};

// Owns persistent scope and symbol records. IDs are local to this table.
// Lookup is structural; declaration-order and prototype rules belong to
// the later semantic resolution pass.
class SymbolTable {
 public:
  SymbolTable();
  ScopeId globalScope() const { return 0; }
  ScopeId createScope(ScopeId parent);
  const Scope& scope(ScopeId id) const;
  const Symbol& symbol(SymbolId id) const;
  std::size_t scopeCount() const { return scopes_.size(); }
  std::size_t symbolCount() const { return symbols_.size(); }

  DeclareResult declare(ScopeId scope, std::string name, SymbolKind kind,
                        SemanticType type, SourceSite definition,
                        bool initialized = false);
  std::optional<SymbolId> lookupLocal(ScopeId scope, const std::string& name) const;
  std::optional<SymbolId> lookup(ScopeId scope, const std::string& name) const;

  void recordReference(SymbolId id, SourceSite site, AccessKind access);
  // Initialization is assigned by the later flow analysis, not by lookup.
  void setInitialized(SymbolId id, bool initialized = true);

 private:
  std::deque<Scope> scopes_;
  std::deque<Symbol> symbols_;
};

} // namespace bminor
