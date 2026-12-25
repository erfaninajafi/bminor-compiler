#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "bminor/symbol_table.h"

using namespace bminor;

void require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

int main() {
  SymbolTable table;
  const auto root = table.globalScope();
  const auto integer = SemanticType::primitive(TypeKind::Integer);
  const auto boolean = SemanticType::primitive(TypeKind::Boolean);
  const SourceSite def{"sample.bminor", SourceLocation{3, 1, 4, true}};
  const auto x = table.declare(root, "x", SymbolKind::Variable, integer, def);
  require(x.inserted && !x.duplicate && !x.shadowed, "global declaration");
  require(table.symbol(*x.inserted).definition.loc.column == 4, "declaration location");
  require(table.symbol(*x.inserted).definition.file == "sample.bminor", "declaration file");
  const auto duplicate = table.declare(root, "x", SymbolKind::Variable, boolean, def);
  require(!duplicate.inserted && duplicate.duplicate == x.inserted, "same-scope duplicate");
  require(table.symbolCount() == 1, "duplicate must not create another record");

  const auto functionScope = table.createScope(root);
  const auto block = table.createScope(functionScope);
  const auto sibling = table.createScope(root);
  require(table.scopeCount() == 4, "scope tree count");
  require(table.scope(block).parent == functionScope, "nested parent");
  require(table.scope(root).children.size() == 2, "root children");
  require(table.lookup(block, "x") == x.inserted, "outward lookup");
  require(!table.lookupLocal(block, "x"), "local-only lookup");

  const auto inner = table.declare(functionScope, "x", SymbolKind::Parameter, boolean, def, true);
  require(inner.inserted && inner.shadowed == x.inserted, "shadow detection");
  require(table.lookup(block, "x") == inner.inserted, "nearest lexical binding");
  require(table.lookup(sibling, "x") == x.inserted, "sibling isolation");
  require(table.symbol(*inner.inserted).initialized, "initialized parameter");
  const auto local = table.declare(block, "local", SymbolKind::Variable, integer, def);
  require(local.inserted.has_value(), "local declaration");
  require(!table.lookup(functionScope, "local"), "child inaccessible from parent");
  require(!table.lookup(sibling, "local"), "unrelated scope inaccessible");

  const auto signature = SemanticType::function(integer, {boolean});
  const auto f = table.declare(root, "f", SymbolKind::Function, signature, def);
  require(f.inserted && table.symbol(*f.inserted).type == signature, "function signature");

  const auto id = *local.inserted;
  table.recordReference(id, def, AccessKind::Write);
  require(!table.symbol(id).used, "write is not a read");
  require(!table.symbol(id).initialized, "reference tracking does not perform flow analysis");
  table.setInitialized(id);
  table.recordReference(id, def, AccessKind::Read);
  table.recordReference(id, def, AccessKind::ReadWrite);
  require(table.symbol(id).used && table.symbol(id).initialized, "read and initialization metadata");
  require(table.symbol(id).references.size() == 3, "all references retained");
  require(table.symbol(id).references[0].access == AccessKind::Write, "reference kind retained");
  require(!table.lookup(root, "absent"), "unknown symbol");

  bool invalidRejected = false;
  try { table.createScope(999); }
  catch (const std::out_of_range&) { invalidRejected = true; }
  require(invalidRejected && table.scopeCount() == 4, "invalid parent rejected without mutation");
  std::cout << "symbol table tests: PASS\n";
}
