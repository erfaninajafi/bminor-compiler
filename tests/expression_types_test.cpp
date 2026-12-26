#include <cstdlib>
#include <iostream>

#include "bminor/expression_types.h"
#include "bminor/lexer.h"
#include "bminor/parser.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::unique_ptr<Program> parse(const std::string& source, DiagnosticBag& d) {
  d.setFileName("types.bminor");
  Lexer lexer("types.bminor", source, d);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, d);
  return parser.parseProgram();
}
ExpressionTypes analyze(Program& program, DiagnosticBag& d) {
  auto names = resolveNames(program, buildScopes(program, scanGlobalDeclarations(program, d), d), d);
  return checkExpressionTypes(program, names, d);
}
const Expr* expression(const Block& block, std::size_t item) {
  return static_cast<const ExprStmt&>(*block.items.at(item)).expr.get();
}
void expectType(const ExpressionTypes& types, const Expr* expr, TypeKind kind,
                bool assignable = false) {
  const auto info = types.get(expr);
  require(info.type.kind() == kind && info.assignable == assignable, "type and value category");
  require(expr->typeAnnotation && *expr->typeAnnotation == info.type.toString(), "AST type annotation");
}
int main() {
  const std::string source =
    "function id(p: integer): integer { return p; }\n"
    "function f() {\n"
    "  var x: integer; var a: array[array[integer]]; var b: boolean;\n"
    "  1; true; 'a'; \"str\"; x;\n"
    "  -x + 2 * 3 / 4 % 2; !b || true && false;\n"
    "  x < 5; x >= 2; 'a' == 'b'; \"s\" != \"t\"; true == false;\n"
    "  x = id(a[0][1]); x += 2; a[0][1] = x; a[0][1]; id(x);\n"
    "}\n";
  DiagnosticBag d;
  auto ast = parse(source, d);
  require(!d.hasErrors(), "valid syntax");
  auto types = analyze(*ast, d);
  require(!d.hasErrors(), "valid expressions");
  const auto& fn = static_cast<const FunctionDecl&>(*ast->declarations[1]);
  const auto& body = static_cast<const Block&>(*fn.body);
  expectType(types, expression(body, 3), TypeKind::Integer);
  expectType(types, expression(body, 4), TypeKind::Boolean);
  expectType(types, expression(body, 5), TypeKind::Char);
  expectType(types, expression(body, 6), TypeKind::String);
  expectType(types, expression(body, 7), TypeKind::Integer, true);
  expectType(types, expression(body, 8), TypeKind::Integer);
  for (std::size_t i = 9; i <= 14; ++i)
    expectType(types, expression(body, i), TypeKind::Boolean);
  for (std::size_t i = 15; i <= 17; ++i)
    expectType(types, expression(body, i), TypeKind::Integer);
  expectType(types, expression(body, 18), TypeKind::Integer, true);
  expectType(types, expression(body, 19), TypeKind::Integer);
  const auto& nested = static_cast<const IndexExpr&>(*expression(body, 18));
  expectType(types, nested.base.get(), TypeKind::Array, true);
  for (const auto& entry : types.values)
    require(entry.first->typeAnnotation && entry.second.type.known(), "all valid nodes annotated");

  const std::string badSource =
    "function id(p: integer): integer { return p; }\n"
    "function nothing() {}\n"
    "function f() {\n"
    "  var x: integer; var b: boolean; var a: array[integer];\n"
    "  true + 1; 1 && true; !1; -b; 'x' < 'y'; 1 == true;\n"
    "  a == a; nothing() == nothing(); id == id;\n"
    "  x = true; b += false; 1 = x; id = id;\n"
    "  a[false]; x[0]; a[1] = false;\n"
    "  x(); id(); id(true); (true + 1) * 3; missing + 1;\n"
    "}\n";
  DiagnosticBag bad;
  auto badAst = parse(badSource, bad);
  require(!bad.hasErrors(), "type-invalid source still parses");
  auto badTypes = analyze(*badAst, bad);
  require(bad.errorCount() == 21, "20 type errors and one name error, no cascades");
  const auto& badFn = static_cast<const FunctionDecl&>(*badAst->declarations[2]);
  const auto& badBody = static_cast<const Block&>(*badFn.body);
  for (std::size_t i = 3; i < badBody.items.size(); ++i)
    expectType(badTypes, expression(badBody, i), TypeKind::Error);
  for (const auto& diagnostic : bad.all())
    require(diagnostic.phase == DiagnosticPhase::Semantic && diagnostic.length > 0,
            "semantic diagnostic spans");

  DiagnosticBag skipped;
  auto rejected = parse("function f() { var x: integer; var x: integer = true + 1; }\n"
                        "function f() { true + 1; }\n", skipped);
  analyze(*rejected, skipped);
  require(skipped.errorCount() == 2, "rejected declaration subtrees skipped");
  std::cout << "expression type tests: PASS\n";
}
