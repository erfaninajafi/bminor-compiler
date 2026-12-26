#include "bminor/statement_types.h"

#include <string>
#include <unordered_set>

namespace bminor {
namespace {

bool usableName(const Token& name) {
  return name.kind == TokenKind::Identifier && name.length != 0 && name.loc.valid;
}

class Checker {
 public:
  Checker(const NameResolution& names, const ExpressionTypes& expressions,
          DiagnosticBag& diagnostics)
      : names_(names), expressions_(expressions), diagnostics_(diagnostics) {}

  void visit(const Node& node) {
    const auto& scoped = names_.scoped;
    const auto scope = scoped.nodeScopes.find(&node);
    if (scope == scoped.nodeScopes.end()) return;

    switch (node.kind) {
      case NodeKind::FunctionDecl: {
        const auto& function = static_cast<const FunctionDecl&>(node);
        if (!scoped.globals.bindings.count(&function)) return;
        validateSpec(function.returnType.get(), true, "function return type");
        // Prototypes have no local binding table. Check each distinct
        // parameter name once in both declarations and definitions.
        std::unordered_set<std::string> seen;
        for (const auto& parameter : function.params) {
          if (!parameter || !usableName(parameter->name) ||
              !seen.insert(parameter->name.lexeme).second) continue;
          validateSpec(parameter->type.get(), false, "parameter type");
        }
        if (function.body) visit(*function.body);
        return;
      }
      case NodeKind::VarDecl: {
        const auto& var = static_cast<const VarDecl&>(node);
        if (scope->second == scoped.globals.symbols.globalScope()) {
          if (!scoped.globals.bindings.count(&var)) return;
        } else if (!scoped.localBindings.count(&var)) return;
        if (validateSpec(var.type.get(), false, "variable type") && var.initializer) {
          const auto expected = valueTypeFromSpec(var.type.get());
          const auto actual = expressions_.get(var.initializer.get()).type;
          if (expected.known() && actual.known() && expected != actual)
            expressionError(*var.initializer, "initializer type mismatch for '" +
                            var.name.lexeme + "': expected " + expected.toString() +
                            ", got " + actual.toString());
        }
        return;
      }
      case NodeKind::IfStmt: {
        const auto& stmt = static_cast<const IfStmt&>(node);
        checkCondition(stmt.condition.get(), "if");
        break;
      }
      case NodeKind::WhileStmt: {
        const auto& stmt = static_cast<const WhileStmt&>(node);
        checkCondition(stmt.condition.get(), "while");
        break;
      }
      case NodeKind::ForStmt: {
        const auto& stmt = static_cast<const ForStmt&>(node);
        checkCondition(stmt.condition.get(), "for"); // omitted condition is legal
        break;
      }
      case NodeKind::PrintStmt: {
        const auto& stmt = static_cast<const PrintStmt&>(node);
        for (const auto& arg : stmt.arguments) {
          if (!arg) continue;
          const auto type = expressions_.get(arg.get()).type;
          if (type.known() && (type.kind() == TypeKind::Array ||
                               type.kind() == TypeKind::Void ||
                               type.kind() == TypeKind::Function))
            expressionError(*arg, "print requires integer, boolean, char or string, got " +
                            type.toString());
        }
        break;
      }
      default: break;
    }
    // Expressions have already been checked recursively.
    if (dynamic_cast<const Expr*>(&node)) return;
    forEachChild(node, [&](const Node& child) { visit(child); });
  }

 private:
  const NameResolution& names_;
  const ExpressionTypes& expressions_;
  DiagnosticBag& diagnostics_;

  bool validateSpec(const TypeSpec* spec, bool allowVoid, const std::string& context) {
    if (!spec || spec->keyword.lexeme == "<missing>") return false;
    const auto& tok = spec->keyword;
    if (tok.kind == TokenKind::KwVoid && !allowVoid) {
      diagnostics_.error(tok.loc, context + " cannot be void", tok.length,
                         DiagnosticPhase::Semantic);
      return false;
    }
    if (tok.kind == TokenKind::KwArray) {
      if (!spec->element) {
        diagnostics_.error(tok.loc, context + " requires an array element type", tok.length,
                           DiagnosticPhase::Semantic);
        return false;
      }
      return validateSpec(spec->element.get(), false, "array element type");
    }
    return typeFromSpec(spec).known();
  }

  void checkCondition(const Expr* condition, const char* keyword) {
    if (!condition) return;
    const auto type = expressions_.get(condition).type;
    if (type.known() && type.kind() != TypeKind::Boolean)
      expressionError(*condition, std::string(keyword) +
                      " condition requires boolean, got " + type.toString());
  }

  void expressionError(const Expr& expr, const std::string& message) {
    if (auto* identifier = dynamic_cast<const IdentifierExpr*>(&expr)) {
      diagnostics_.error(identifier->name.loc, message, identifier->name.length,
                         DiagnosticPhase::Semantic);
    } else {
      diagnostics_.error(expr.loc, message, 1, DiagnosticPhase::Semantic);
    }
  }
};

} // namespace

void checkDeclarationAndStatementTypes(const Program& program,
                                       const NameResolution& names,
                                       const ExpressionTypes& expressions,
                                       DiagnosticBag& diagnostics) {
  Checker checker(names, expressions, diagnostics);
  checker.visit(program);
}

} // namespace bminor
