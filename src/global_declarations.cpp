#include "bminor/global_declarations.h"

#include <ostream>
#include <utility>

namespace bminor {
namespace {

bool usableName(const Token& name) {
  return name.kind == TokenKind::Identifier && name.loc.valid &&
         !name.lexeme.empty() && name.length != 0;
}

void report(DiagnosticBag& diagnostics, const Token& name, const std::string& message) {
  diagnostics.error(name.loc, message, name.length, DiagnosticPhase::Semantic);
}

std::string location(const SourceSite& site) {
  return site.loc.toString(site.file);
}

SemanticType signature(const FunctionDecl& decl) {
  std::vector<SemanticType> params;
  for (const auto& param : decl.params)
    params.push_back(valueTypeFromSpec(param ? param->type.get() : nullptr));
  return SemanticType::function(resultTypeFromSpec(decl.returnType.get()), std::move(params));
}

}  // namespace

GlobalDeclarations scanGlobalDeclarations(const Program& program, DiagnosticBag& diagnostics) {
  GlobalDeclarations result;
  const auto global = result.symbols.globalScope();
  for (const auto& node : program.declarations) {
    if (!node) continue;
    if (node->kind == NodeKind::VarDecl) {
      const auto& decl = static_cast<const VarDecl&>(*node);
      if (!usableName(decl.name)) continue;
      const auto type = valueTypeFromSpec(decl.type.get());
      const SourceSite site{diagnostics.fileName(), decl.name.loc};
      const auto added = result.symbols.declare(global, decl.name.lexeme, SymbolKind::Variable,
                                                type, site);
      if (added.inserted) {
        result.bindings.emplace(&decl, *added.inserted);
      } else {
        const auto& previous = result.symbols.symbol(*added.duplicate);
        report(diagnostics, decl.name, "duplicate global declaration '" + decl.name.lexeme +
               "' (first declared at " + location(previous.definition) + ")");
      }
      continue;
    }
    if (node->kind != NodeKind::FunctionDecl) continue;
    const auto& decl = static_cast<const FunctionDecl&>(*node);
    if (!usableName(decl.name)) continue;
    const auto type = signature(decl);
    const SourceSite site{diagnostics.fileName(), decl.name.loc};
    auto id = result.symbols.lookupLocal(global, decl.name.lexeme);
    if (!id) {
      const auto added = result.symbols.declare(global, decl.name.lexeme, SymbolKind::Function,
                                                type, site, true);
      id = added.inserted;
      result.functions.emplace(*id, FunctionDeclarations{});
    } else {
      const auto& previous = result.symbols.symbol(*id);
      if (previous.kind != SymbolKind::Function) {
        report(diagnostics, decl.name, "global name '" + decl.name.lexeme +
               "' is already declared as a variable at " + location(previous.definition));
        continue;
      }
      // Error types are handled by the type pass; do not emit a cascading
      // incompatible-signature error when the parser could not recover a type.
      if (type.known() && previous.type.known() && type != previous.type) {
        report(diagnostics, decl.name, "incompatible declaration of function '" + decl.name.lexeme +
               "': expected " + previous.type.toString() + ", got " + type.toString());
        continue;
      }
    }
    auto& records = result.functions.at(*id);
    if (decl.isPrototype()) {
      records.prototypes.push_back(site);
    } else {
      if (records.definition) {
        report(diagnostics, decl.name, "duplicate definition of function '" + decl.name.lexeme +
               "' (first defined at " + location(*records.definition) + ")");
        continue;
      }
      records.definition = site;
    }
    result.bindings.emplace(&decl, *id);
  }
  return result;
}

void dumpGlobalDeclarations(const GlobalDeclarations& result, std::ostream& out) {
  out << "Global declarations:\n";
  for (SymbolId id = 0; id < result.symbols.symbolCount(); ++id) {
    const auto& symbol = result.symbols.symbol(id);
    out << "  [" << (symbol.kind == SymbolKind::Function ? "function" : "var") << "] "
        << symbol.name << ": " << symbol.type.toString() << " declared at "
        << location(symbol.definition);
    const auto found = result.functions.find(id);
    if (found != result.functions.end()) {
      const auto& records = found->second;
      out << " (prototypes=" << records.prototypes.size() << ")";
      if (records.definition) out << " defined at " << location(*records.definition);
      else out << " [prototype only]";
    }
    out << '\n';
  }
}

}  // namespace bminor
