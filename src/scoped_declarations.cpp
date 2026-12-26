#include "bminor/scoped_declarations.h"

#include <ostream>
#include <utility>
#include <unordered_set>

namespace bminor {

std::optional<SymbolId> lookupVisible(const SymbolTable& symbols, ScopeId scope,
                                      const std::string& name, std::size_t offset) {
  while (true) {
    if (auto id = symbols.lookupLocal(scope, name)) {
      const auto& loc = symbols.symbol(*id).definition.loc;
      if (loc.valid && loc.offset <= offset) return id;
    }
    const auto parent = symbols.scope(scope).parent;
    if (!parent) return std::nullopt;
    scope = *parent;
  }
}

ScopeId ScopedDeclarations::scopeAt(std::size_t offset) const {
  auto best = globals.symbols.globalScope();
  // Ranges are emitted in preorder; a matching descendant follows its parent.
  for (const auto& range : ranges)
    if (range.begin <= offset && offset <= range.end) best = range.scope;
  return best;
}

namespace {

bool usable(const Token& token) {
  return token.kind == TokenKind::Identifier && token.loc.valid &&
         !token.lexeme.empty() && token.length != 0;
}

class ScopeBuilder {
 public:
  ScopeBuilder(ScopedDeclarations& result, DiagnosticBag& diagnostics)
      : result_(result), diagnostics_(diagnostics) {}

  void visit(const Node& node, ScopeId scope) {
    auto& symbols = result_.globals.symbols;
    if (node.kind == NodeKind::FunctionDecl) {
      const auto& decl = static_cast<const FunctionDecl&>(node);
      result_.nodeScopes.emplace(&node, scope);
      if (!result_.globals.bindings.count(&decl)) return;
      if (!decl.body) {
        // Prototype parameter names are not visible in any function body.
        std::unordered_set<std::string> names;
        for (const auto& param : decl.params) {
          if (!param) continue;
          if (usable(param->name) && !names.insert(param->name.lexeme).second)
            diagnostics_.error(param->name.loc, "duplicate parameter '" + param->name.lexeme +
                               "'", param->name.length, DiagnosticPhase::Semantic);
          visitChildren(*param, scope);
          result_.nodeScopes.emplace(param.get(), scope);
        }
        if (decl.returnType) visit(*decl.returnType, scope);
        return;
      }
      const auto fnScope = symbols.createScope(scope);
      for (const auto& param : decl.params)
        if (param) visit(*param, fnScope);
      if (decl.returnType) visit(*decl.returnType, scope);
      // Parameters and the outer function block share one lexical scope.
      enterBlock(static_cast<const Block&>(*decl.body), fnScope);
      return;
    }
    if (node.kind == NodeKind::Block) {
      enterBlock(static_cast<const Block&>(node), symbols.createScope(scope));
      return;
    }
    result_.nodeScopes.emplace(&node, scope);
    if (node.kind == NodeKind::Param) {
      const auto& param = static_cast<const Param&>(node);
      declare(node, param.name, param.type.get(), scope, SymbolKind::Parameter);
    } else if (node.kind == NodeKind::VarDecl && scope != symbols.globalScope()) {
      const auto& var = static_cast<const VarDecl&>(node);
      declare(node, var.name, var.type.get(), scope, SymbolKind::Variable);
    }
    visitChildren(node, scope);
  }

 private:
  ScopedDeclarations& result_;
  DiagnosticBag& diagnostics_;

  void visitChildren(const Node& node, ScopeId scope) {
    forEachChild(node, [&](const Node& child) { visit(child, scope); });
  }

  void enterBlock(const Block& block, ScopeId scope) {
    result_.nodeScopes.emplace(&block, scope);
    if (block.loc.valid && block.end.valid && block.loc.offset <= block.end.offset)
      result_.ranges.push_back({scope, block.loc.offset, block.end.offset});
    visitChildren(block, scope);
  }

  void declare(const Node& node, const Token& name, const TypeSpec* type,
               ScopeId scope, SymbolKind kind) {
    if (!usable(name)) return;
    auto& symbols = result_.globals.symbols;
    const auto added = symbols.declare(scope, name.lexeme, kind, valueTypeFromSpec(type),
                                      {diagnostics_.fileName(), name.loc},
                                      kind == SymbolKind::Parameter);
    if (!added.inserted) {
      const auto& previous = symbols.symbol(*added.duplicate);
      diagnostics_.error(name.loc, "duplicate local declaration '" + name.lexeme +
                         "' (first declared at " + previous.definition.loc.toString(previous.definition.file) +
                         ")", name.length, DiagnosticPhase::Semantic);
      return;
    }
    result_.localBindings.emplace(&node, *added.inserted);
    const auto parent = symbols.scope(scope).parent;
    if (parent) {
      if (auto hidden = lookupVisible(symbols, *parent, name.lexeme, name.loc.offset)) {
        const auto& previous = symbols.symbol(*hidden);
        diagnostics_.warning(name.loc, "declaration '" + name.lexeme +
                            "' shadows outer declaration at " +
                            previous.definition.loc.toString(previous.definition.file),
                            name.length, DiagnosticPhase::Semantic);
      }
    }
  }
};

} // namespace

ScopedDeclarations buildScopes(const Program& program, GlobalDeclarations globals,
                                DiagnosticBag& diagnostics) {
  ScopedDeclarations result;
  result.globals = std::move(globals);
  ScopeBuilder builder(result, diagnostics);
  builder.visit(program, result.globals.symbols.globalScope());
  return result;
}

void dumpScopes(const ScopedDeclarations& result, std::ostream& out) {
  const auto& symbols = result.globals.symbols;
  for (ScopeId id = 0; id < symbols.scopeCount(); ++id) {
    const auto& scope = symbols.scope(id);
    out << "Scope " << id;
    if (scope.parent) out << " parent=" << *scope.parent;
    else out << " global";
    out << '\n';
    for (const auto& entry : scope.names) {
      const auto& symbol = symbols.symbol(entry.second);
      const char* kind = symbol.kind == SymbolKind::Parameter ? "parameter" :
                         symbol.kind == SymbolKind::Function ? "function" : "var";
      out << "  [" << kind << "] " << symbol.name << ": " << symbol.type.toString()
          << " id=" << symbol.id << " at "
          << symbol.definition.loc.toString(symbol.definition.file) << '\n';
    }
  }
}

} // namespace bminor
