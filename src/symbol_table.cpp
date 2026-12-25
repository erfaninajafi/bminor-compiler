#include "bminor/symbol_table.h"

#include <stdexcept>
#include <utility>

namespace bminor {

SymbolTable::SymbolTable() {
  scopes_.push_back(Scope{0, std::nullopt, {}, {}});
}

ScopeId SymbolTable::createScope(ScopeId parent) {
  scopes_.at(parent); // Reject invalid parent before modifying the table.
  const ScopeId id = scopes_.size();
  scopes_.push_back(Scope{id, parent, {}, {}});
  scopes_.at(parent).children.push_back(id);
  return id;
}

const Scope& SymbolTable::scope(ScopeId id) const {
  return scopes_.at(id);
}

const Symbol& SymbolTable::symbol(SymbolId id) const {
  return symbols_.at(id);
}

std::optional<SymbolId> SymbolTable::lookupLocal(ScopeId id,
                                                const std::string& name) const {
  const auto& names = scope(id).names;
  const auto match = names.find(name);
  if (match == names.end()) return std::nullopt;
  return match->second;
}

std::optional<SymbolId> SymbolTable::lookup(ScopeId id,
                                           const std::string& name) const {
  std::optional<ScopeId> current = id;
  while (current) {
    if (auto match = lookupLocal(*current, name)) return match;
    current = scope(*current).parent;
  }
  return std::nullopt;
}

DeclareResult SymbolTable::declare(ScopeId id, std::string name,
                                   SymbolKind kind, SemanticType type,
                                   SourceSite definition, bool initialized) {
  if (name.empty()) throw std::invalid_argument("empty symbol name");
  auto& current = scopes_.at(id);
  if (auto existing = lookupLocal(id, name))
    return {std::nullopt, existing, std::nullopt};

  std::optional<SymbolId> shadowed;
  if (current.parent) shadowed = lookup(*current.parent, name);
  const SymbolId newId = symbols_.size();
  symbols_.push_back(Symbol{newId, std::move(name), kind, std::move(type),
                            id, std::move(definition), {}, initialized, false});
  current.names.emplace(symbols_.back().name, newId);
  return {newId, std::nullopt, shadowed};
}

void SymbolTable::recordReference(SymbolId id, SourceSite site,
                                  AccessKind access) {
  auto& entry = symbols_.at(id);
  entry.references.push_back(SymbolReference{std::move(site), access});
  if (access != AccessKind::Write) entry.used = true;
}

void SymbolTable::setInitialized(SymbolId id, bool initialized) {
  symbols_.at(id).initialized = initialized;
}

} // namespace bminor
