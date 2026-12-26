#include "bminor/expression_types.h"

#include <utility>
#include <vector>

namespace bminor {

ExpressionInfo ExpressionTypes::get(const Expr* expr) const {
  auto found = values.find(expr);
  return found == values.end() ? ExpressionInfo{} : found->second;
}

namespace {

ExpressionInfo primitive(TypeKind kind) {
  return {SemanticType::primitive(kind), false};
}

bool comparable(TypeKind kind) {
  return kind == TypeKind::Integer || kind == TypeKind::Boolean ||
         kind == TypeKind::Char || kind == TypeKind::String;
}

class Checker {
 public:
  Checker(const NameResolution& names, DiagnosticBag& diagnostics)
      : names_(names), diagnostics_(diagnostics) {}

  ExpressionTypes run(Program& program) {
    visit(program);
    return std::move(result_);
  }

 private:
  const NameResolution& names_;
  DiagnosticBag& diagnostics_;
  ExpressionTypes result_;

  void visit(Node& node) {
    const auto& scoped = names_.scoped;
    const auto scope = scoped.nodeScopes.find(&node);
    if (scope == scoped.nodeScopes.end()) return;
    if (node.kind == NodeKind::VarDecl) {
      const auto& var = static_cast<const VarDecl&>(node);
      if (scope->second == scoped.globals.symbols.globalScope()) {
        if (!scoped.globals.bindings.count(&var)) return;
      } else if (!scoped.localBindings.count(&var)) return;
    }
    if (auto* expr = dynamic_cast<Expr*>(&node)) {
      infer(expr);
      return;
    }
    // Program is mutable and owns all children; the existing traversal
    // helper exposes const references, so restore their original cv type.
    forEachChild(node, [&](const Node& child) { visit(const_cast<Node&>(child)); });
  }

  void error(const Token& token, const std::string& message) {
    diagnostics_.error(token.loc, message, token.length, DiagnosticPhase::Semantic);
  }

  void argumentError(const Expr& expr, const std::string& message) {
    if (expr.kind == NodeKind::IdentifierExpr)
      error(static_cast<const IdentifierExpr&>(expr).name, message);
    else
      diagnostics_.error(expr.loc, message, 1, DiagnosticPhase::Semantic);
  }

  ExpressionInfo infer(Expr* expr) {
    if (!expr) return {};
    auto found = result_.values.find(expr);
    if (found != result_.values.end()) return found->second;
    auto info = compute(*expr);
    expr->typeAnnotation = info.type.toString();
    result_.values.emplace(expr, info);
    return info;
  }

  ExpressionInfo compute(Expr& expr) {
    switch (expr.kind) {
      case NodeKind::IntLiteral: return primitive(TypeKind::Integer);
      case NodeKind::BoolLiteral: return primitive(TypeKind::Boolean);
      case NodeKind::CharLiteral: return primitive(TypeKind::Char);
      case NodeKind::StringLiteral: return primitive(TypeKind::String);
      case NodeKind::IdentifierExpr: {
        const auto& id = static_cast<const IdentifierExpr&>(expr);
        auto found = names_.bindings.find(&id);
        if (found == names_.bindings.end()) return {};
        const auto& symbol = names_.scoped.globals.symbols.symbol(found->second.symbol);
        if (!symbol.type.known()) return {};
        return {symbol.type, symbol.kind != SymbolKind::Function &&
                             symbol.type.kind() != TypeKind::Void};
      }
      case NodeKind::UnaryExpr: return unary(static_cast<UnaryExpr&>(expr));
      case NodeKind::BinaryExpr: return binary(static_cast<BinaryExpr&>(expr));
      case NodeKind::AssignmentExpr: return assignment(static_cast<AssignmentExpr&>(expr));
      case NodeKind::IndexExpr: return index(static_cast<IndexExpr&>(expr));
      case NodeKind::CallExpr: return call(static_cast<CallExpr&>(expr));
      default: return {};
    }
  }

  ExpressionInfo unary(UnaryExpr& expr) {
    const auto operand = infer(expr.operand.get()).type;
    if (!operand.known()) return {};
    const auto required = expr.op == TokenKind::Bang ? TypeKind::Boolean : TypeKind::Integer;
    if (operand.kind() != required) {
      error(expr.opToken, "operator '" + expr.opToken.lexeme + "' requires " +
            SemanticType::primitive(required).toString() + " operand, got " + operand.toString());
      return {};
    }
    return primitive(required);
  }

  ExpressionInfo binary(BinaryExpr& expr) {
    const auto left = infer(expr.lhs.get()).type;
    const auto right = infer(expr.rhs.get()).type;
    if (!left.known() || !right.known()) return {};
    TypeKind required = TypeKind::Integer;
    TypeKind output = TypeKind::Integer;
    bool equality = false;
    switch (expr.op) {
      case TokenKind::Plus: case TokenKind::Minus: case TokenKind::Star:
      case TokenKind::Slash: case TokenKind::Percent: break;
      case TokenKind::AmpAmp: case TokenKind::PipePipe:
        required = output = TypeKind::Boolean; break;
      case TokenKind::Less: case TokenKind::LessEqual:
      case TokenKind::Greater: case TokenKind::GreaterEqual:
        output = TypeKind::Boolean; break;
      case TokenKind::EqualEqual: case TokenKind::BangEqual:
        equality = true; output = TypeKind::Boolean; break;
      default: return {};
    }
    const bool valid = equality ? (left == right && comparable(left.kind()))
                                : (left.kind() == required && right.kind() == required);
    if (!valid) {
      const std::string expectation = equality ? "matching integer, boolean, char or string operands"
          : SemanticType::primitive(required).toString() + " operands";
      error(expr.opToken, "operator '" + expr.opToken.lexeme + "' requires " + expectation +
            ", got " + left.toString() + " and " + right.toString());
      return {};
    }
    return primitive(output);
  }

  ExpressionInfo assignment(AssignmentExpr& expr) {
    const auto target = infer(expr.target.get());
    const auto value = infer(expr.value.get());
    if (!target.type.known() || !value.type.known()) return {};
    if (!target.assignable) {
      error(expr.op, "assignment requires a writable variable or array element");
      return {};
    }
    if (expr.op.kind != TokenKind::Assign &&
        (target.type.kind() != TypeKind::Integer || value.type.kind() != TypeKind::Integer)) {
      error(expr.op, "compound assignment requires integer operands, got " +
            target.type.toString() + " and " + value.type.toString());
      return {};
    }
    if (target.type != value.type) {
      error(expr.op, "assignment type mismatch: expected " + target.type.toString() +
            ", got " + value.type.toString());
      return {};
    }
    return {target.type, false};
  }

  ExpressionInfo index(IndexExpr& expr) {
    const auto base = infer(expr.base.get());
    const auto subscript = infer(expr.index.get()).type;
    if (!base.type.known() || !subscript.known()) return {};
    if (base.type.kind() != TypeKind::Array) {
      error(expr.openBracket, "subscript requires array, got " + base.type.toString());
      return {};
    }
    if (subscript.kind() != TypeKind::Integer) {
      error(expr.openBracket, "array index requires integer, got " + subscript.toString());
      return {};
    }
    const auto element = base.type.parts().at(0);
    return {element, base.assignable && element.kind() != TypeKind::Void};
  }

  ExpressionInfo call(CallExpr& expr) {
    const auto callee = infer(expr.callee.get()).type;
    std::vector<SemanticType> arguments;
    bool known = true;
    for (auto& arg : expr.arguments) {
      auto type = infer(arg.get()).type;
      known = known && type.known();
      arguments.push_back(std::move(type));
    }
    if (!callee.known() || !known) return {};
    if (callee.kind() != TypeKind::Function) {
      error(expr.openParen, "call requires function, got " + callee.toString());
      return {};
    }
    const auto& parts = callee.parts();
    const auto expected = parts.size() - 1;
    if (arguments.size() != expected) {
      error(expr.openParen, "function argument count mismatch: expected " +
            std::to_string(expected) + ", got " + std::to_string(arguments.size()));
      return {};
    }
    bool valid = true;
    for (std::size_t i = 0; i < arguments.size(); ++i) {
      if (arguments[i] != parts[i+1]) {
        valid = false;
        argumentError(*expr.arguments[i], "argument " + std::to_string(i+1) +
                      " type mismatch: expected " + parts[i+1].toString() +
                      ", got " + arguments[i].toString());
      }
    }
    return valid ? ExpressionInfo{parts[0], false} : ExpressionInfo{};
  }
};

} // namespace

ExpressionTypes checkExpressionTypes(Program& program, const NameResolution& names,
                                     DiagnosticBag& diagnostics) {
  Checker checker(names, diagnostics);
  return checker.run(program);
}

} // namespace bminor
