#include "bminor/semantic_type.h"

#include <utility>
#include "bminor/ast.h"

namespace bminor {

SemanticType::SemanticType(TypeKind kind, std::vector<SemanticType> parts)
    : kind_(kind), parts_(std::move(parts)) {}

SemanticType SemanticType::primitive(TypeKind kind) {
  switch (kind) {
    case TypeKind::Integer:
    case TypeKind::Boolean:
    case TypeKind::Char:
    case TypeKind::String:
    case TypeKind::Void:
      return SemanticType(kind, {});
    default:
      return {};
  }
}

SemanticType SemanticType::array(SemanticType element) {
  return SemanticType(TypeKind::Array, {std::move(element)});
}

SemanticType SemanticType::function(SemanticType result,
                                    std::vector<SemanticType> parameters) {
  std::vector<SemanticType> parts;
  parts.reserve(parameters.size() + 1);
  parts.push_back(std::move(result));
  for (auto& parameter : parameters) parts.push_back(std::move(parameter));
  return SemanticType(TypeKind::Function, std::move(parts));
}

bool SemanticType::known() const {
  if (kind_ == TypeKind::Error) return false;
  for (const auto& part : parts_) {
    if (!part.known()) return false;
  }
  return true;
}

bool SemanticType::operator==(const SemanticType& other) const {
  return kind_ == other.kind_ && parts_ == other.parts_;
}

std::string SemanticType::toString() const {
  switch (kind_) {
    case TypeKind::Integer: return "integer";
    case TypeKind::Boolean: return "boolean";
    case TypeKind::Char: return "char";
    case TypeKind::String: return "string";
    case TypeKind::Void: return "void";
    case TypeKind::Array:
      return "array[" + parts_.at(0).toString() + "]";
    case TypeKind::Function: {
      std::string text = "function(";
      for (std::size_t i = 1; i < parts_.size(); ++i) {
        if (i > 1) text += ", ";
        text += parts_[i].toString();
      }
      return text + "): " + parts_.at(0).toString();
    }
    default: return "<error>";
  }
}

SemanticType typeFromSpec(const TypeSpec* spec) {
  if (!spec || spec->keyword.lexeme == "<missing>") return {};
  switch (spec->keyword.kind) {
    case TokenKind::KwInteger: return SemanticType::primitive(TypeKind::Integer);
    case TokenKind::KwBoolean: return SemanticType::primitive(TypeKind::Boolean);
    case TokenKind::KwChar: return SemanticType::primitive(TypeKind::Char);
    case TokenKind::KwString: return SemanticType::primitive(TypeKind::String);
    case TokenKind::KwVoid: return SemanticType::primitive(TypeKind::Void);
    case TokenKind::KwArray: return SemanticType::array(typeFromSpec(spec->element.get()));
    default: return {};
  }
}

namespace {
bool validValueType(const SemanticType& type) {
  switch (type.kind()) {
    case TypeKind::Integer: case TypeKind::Boolean:
    case TypeKind::Char: case TypeKind::String: return true;
    case TypeKind::Array: return validValueType(type.parts().at(0));
    default: return false;
  }
}
} // namespace

SemanticType valueTypeFromSpec(const TypeSpec* spec) {
  const auto type = typeFromSpec(spec);
  return validValueType(type) ? type : SemanticType{};
}

SemanticType resultTypeFromSpec(const TypeSpec* spec) {
  const auto type = typeFromSpec(spec);
  return type.kind() == TypeKind::Void || validValueType(type) ? type : SemanticType{};
}

}  // namespace bminor
