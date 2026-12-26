#pragma once

#include <unordered_map>

#include "bminor/name_resolution.h"

namespace bminor {

struct ExpressionInfo {
  SemanticType type;
  bool assignable = false;
};

struct ExpressionTypes {
  std::unordered_map<const Expr*, ExpressionInfo> values;
  // Returns an error type for missing/unresolved expressions.
  ExpressionInfo get(const Expr* expr) const;
};

// Annotates expressions in accepted declarations; the program must outlive
// the result. Statement-context checks (initializers, returns, conditions)
// are separate from expression typing.
ExpressionTypes checkExpressionTypes(Program& program, const NameResolution& names,
                                     DiagnosticBag& diagnostics);

} // namespace bminor
