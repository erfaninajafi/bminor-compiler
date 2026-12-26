#include "bminor/name_resolution.h"

#include <ostream>
#include <utility>

namespace bminor {
namespace {

class Resolver {
 public:
  Resolver(NameResolution& result, DiagnosticBag& diagnostics)
      : result_(result), diagnostics_(diagnostics) {}

  void visit(const Node& node, AccessKind access = AccessKind::Read) {
    // Rejected function bodies were intentionally not assigned scopes.
    const auto scope = result_.scoped.nodeScopes.find(&node);
    if (scope == result_.scoped.nodeScopes.end()) return;

    if (node.kind == NodeKind::IdentifierExpr) {
      bind(static_cast<const IdentifierExpr&>(node), scope->second, access);
      return;
    }
    if (node.kind == NodeKind::VarDecl) {
      // Avoid secondary errors in the initializer of a rejected declaration.
      const auto& decl = static_cast<const VarDecl&>(node);
      if (scope->second == result_.scoped.globals.symbols.globalScope()) {
        if (!result_.scoped.globals.bindings.count(&decl)) return;
      } else if (!result_.scoped.localBindings.count(&decl)) {
        return;
      }
    }
    if (node.kind == NodeKind::AssignmentExpr) {
      const auto& expr = static_cast<const AssignmentExpr&>(node);
      if (expr.target) visit(*expr.target, expr.op.kind == TokenKind::Assign
                            ? AccessKind::Write : AccessKind::ReadWrite);
      if (expr.value) visit(*expr.value);
      return;
    }
    // A subscript target reads the array reference and index. Writing an
    // element does not write/reinitialize the variable holding the array.
    // Other non-identifier targets are checked by the later type pass.
    forEachChild(node, [&](const Node& child) { visit(child); });
  }

 private:
  NameResolution& result_;
  DiagnosticBag& diagnostics_;

  void bind(const IdentifierExpr& expr, ScopeId scope, AccessKind access) {
    const Token& name = expr.name;
    if (name.kind != TokenKind::Identifier || !name.loc.valid ||
        name.lexeme.empty() || name.length == 0) return;

    auto& symbols = result_.scoped.globals.symbols;
    const auto id = lookupVisible(symbols, scope, name.lexeme, name.loc.offset);
    if (!id) {
      const auto later = symbols.lookup(scope, name.lexeme);
      std::string message;
      if (later) {
        const auto& site = symbols.symbol(*later).definition;
        message = "identifier '" + name.lexeme + "' used before declaration at " +
                  site.loc.toString(site.file);
      } else {
        message = "undefined identifier '" + name.lexeme + "'";
      }
      diagnostics_.error(name.loc, message, name.length, DiagnosticPhase::Semantic);
      return;
    }
    result_.bindings.emplace(&expr, ResolvedUse{*id, access});
    symbols.recordReference(*id, {diagnostics_.fileName(), name.loc}, access);
  }
};

const char* accessName(AccessKind access) {
  switch (access) {
    case AccessKind::Read: return "read";
    case AccessKind::Write: return "write";
    case AccessKind::ReadWrite: return "read-write";
  }
  return "unknown";
}

} // namespace

NameResolution resolveNames(const Program& program, ScopedDeclarations scoped,
                            DiagnosticBag& diagnostics) {
  NameResolution result{std::move(scoped), {}};
  Resolver resolver(result, diagnostics);
  resolver.visit(program);
  return result;
}

void dumpReferences(const NameResolution& result, std::ostream& out) {
  const auto& symbols = result.scoped.globals.symbols;
  out << "Resolved references:\n";
  for (SymbolId id = 0; id < symbols.symbolCount(); ++id) {
    const auto& symbol = symbols.symbol(id);
    out << "  " << symbol.name << " id=" << id << " scope=" << symbol.scope
        << " references=" << symbol.references.size()
        << " used=" << (symbol.used ? "true" : "false") << '\n';
    for (const auto& reference : symbol.references)
      out << "    " << accessName(reference.access) << " at "
          << reference.site.loc.toString(reference.site.file) << '\n';
  }
}

} // namespace bminor
