#pragma once

#include <string>
#include <vector>

namespace bminor {

struct TypeSpec;

// Syntax types are converted to value-semantic types before analysis.
// Error represents an unavailable or invalid type, not a language type.
enum class TypeKind { Error, Integer, Boolean, Char, String, Void, Array, Function };

class SemanticType {
 public:
  SemanticType() = default;
  static SemanticType primitive(TypeKind kind);
  static SemanticType array(SemanticType element);
  static SemanticType function(SemanticType result, std::vector<SemanticType> parameters);

  TypeKind kind() const { return kind_; }
  bool known() const;
  const std::vector<SemanticType>& parts() const { return parts_; }
  std::string toString() const;
  bool operator==(const SemanticType& other) const;
  bool operator!=(const SemanticType& other) const { return !(*this == other); }

 private:
  TypeKind kind_ = TypeKind::Error;
  // Array: one element type. Function: result followed by parameter types.
  std::vector<SemanticType> parts_;
  SemanticType(TypeKind kind, std::vector<SemanticType> parts);
};

SemanticType typeFromSpec(const TypeSpec* spec);
// Context-aware declaration types; invalid value types become error types.
SemanticType valueTypeFromSpec(const TypeSpec* spec);
SemanticType resultTypeFromSpec(const TypeSpec* spec);

}  // namespace bminor
