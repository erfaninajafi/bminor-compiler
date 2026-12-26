#include <cstdlib>
#include <iostream>

#include "bminor/lexer.h"
#include "bminor/parser.h"
#include "bminor/statement_types.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::unique_ptr<Program> parse(const std::string& source, DiagnosticBag& d) {
  d.setFileName("statements.bminor");
  Lexer lexer("statements.bminor", source, d);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, d);
  return parser.parseProgram();
}
NameResolution analyze(Program& program, DiagnosticBag& d) {
  auto names = resolveNames(program, buildScopes(program, scanGlobalDeclarations(program, d), d), d);
  auto types = checkExpressionTypes(program, names, d);
  checkDeclarationAndStatementTypes(program, names, types, d);
  return names;
}
int main() {
  const std::string validSource =
    "var g: integer = 2;\n"
    "function flag(p: boolean): boolean;\n"
    "function flag(p: boolean): boolean { return p; }\n"
    "function f() {\n"
    "  var x: integer = g + 1; var a: array[array[integer]]; var b: array[array[integer]] = a;\n"
    "  if (flag(true)) { print x, true, 'a', \"s\"; } else { print 0; }\n"
    "  while (x < 4) { x += 1; }\n"
    "  for (x = 0; x < 3; x += 1) {} for (;;) {}\n"
    "}\n";
  DiagnosticBag valid;
  auto ast = parse(validSource, valid);
  require(!valid.hasErrors(), "valid syntax");
  auto names = analyze(*ast, valid);
  require(!valid.hasErrors(), "valid declarations, initializers, conditions, and print");
  const auto& table = names.scoped.globals.symbols;
  require(table.symbol(*table.lookupLocal(2, "a")).type.toString() ==
          "array[array[integer]]", "valid nested array type");

  const std::string badSource =
    "var global: integer = false;\n"
    "var forbidden: void;\n"
    "var bare: array;\n"
    "var badArray: array[array[void]];\n"
    "function badParam(p: void);\n"
    "function badResult(): array[void];\n"
    "function done() {}\n"
    "function f() {\n"
    "  var x: integer = true; var a: array[integer];\n"
    "  var badLocal: void = 1;\n"
    "  if (x) {} while (\"s\") {} for (; 1; ) {}\n"
    "  print a, done(), done;\n"
    "  forbidden + 1; badLocal + 1; badArray[0][0]; bare[0]; badParam(1); badResult();\n"
    "}\n";
  DiagnosticBag bad;
  auto badAst = parse(badSource, bad);
  require(!bad.hasErrors(), "invalid semantic declarations parse");
  auto badNames = analyze(*badAst, bad);
  require(bad.errorCount() == 14, "14 independent diagnostics and no cascades");
  const auto& badTable = badNames.scoped.globals.symbols;
  for (const char* name : {"forbidden", "bare", "badArray", "badParam", "badResult"})
    require(!badTable.symbol(*badTable.lookupLocal(0, name)).type.known(),
            "invalid declaration cannot supply a known type");
  require(!badTable.symbol(*badTable.lookupLocal(2, "badLocal")).type.known(),
          "invalid local type suppressed");
  for (const auto& error : bad.all())
    require(error.phase == DiagnosticPhase::Semantic && error.length > 0,
            "semantic diagnostic spans");

  DiagnosticBag cascade;
  auto malformed = parse("function f() { var x: integer = missing + true; "
                         "if (missing2) {} while (1 && true) {} }\n", cascade);
  analyze(*malformed, cascade);
  require(cascade.errorCount() == 3, "no initializer or condition cascade");
  DiagnosticBag recovery;
  auto incomplete = parse("function f() { var x: ; }\n", recovery);
  const auto before = recovery.errorCount();
  analyze(*incomplete, recovery);
  require(before > 0 && recovery.errorCount() == before, "parser error not duplicated");

  std::cout << "statement type tests: PASS\n";
}
