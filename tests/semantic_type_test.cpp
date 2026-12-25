#include <cstdlib>
#include <iostream>
#include <memory>

#include "bminor/ast.h"
#include "bminor/semantic_type.h"

using namespace bminor;

void require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

int main() {
  const auto integer = SemanticType::primitive(TypeKind::Integer);
  const auto boolean = SemanticType::primitive(TypeKind::Boolean);
  const auto character = SemanticType::primitive(TypeKind::Char);
  const auto string = SemanticType::primitive(TypeKind::String);
  const auto voidType = SemanticType::primitive(TypeKind::Void);
  require(integer.known() && boolean.known() && character.known() &&
          string.known() && voidType.known(), "primitive types");
  require(integer != boolean, "no structural equality between integer and boolean");
  require(character != integer && character != string, "strict primitive identity");
  const auto array = SemanticType::array(integer);
  require(array == SemanticType::array(integer), "array structural equality");
  require(array != SemanticType::array(boolean), "different element types");
  require(SemanticType::array(array).toString() == "array[array[integer]]", "nested array");
  const auto function = SemanticType::function(voidType, {integer, boolean});
  require(function.toString() == "function(integer, boolean): void", "function signature");
  require(function != SemanticType::function(voidType, {boolean, integer}), "parameter order");
  require(function != SemanticType::function(integer, {integer, boolean}), "result type");
  require(function != SemanticType::function(voidType, {integer}), "parameter count");
  require(!SemanticType{}.known(), "error type");
  require(!SemanticType::array({}).known(), "unresolved array element");
  TypeSpec node(SourceLocation{});
  node.keyword.kind = TokenKind::KwArray;
  node.element = std::make_unique<TypeSpec>(SourceLocation{});
  node.element->keyword.kind = TokenKind::KwInteger;
  require(typeFromSpec(&node) == array, "AST array conversion");
  node.element.reset();
  require(!typeFromSpec(&node).known(), "incomplete array AST");
  require(!typeFromSpec(nullptr).known(), "missing AST");
  std::cout << "semantic type tests: PASS\n";
}
