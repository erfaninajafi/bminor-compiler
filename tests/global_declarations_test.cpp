#include <cstdlib>
#include <iostream>
#include <sstream>

#include "bminor/global_declarations.h"
#include "bminor/lexer.h"
#include "bminor/parser.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::unique_ptr<Program> parse(const std::string& source, DiagnosticBag& diagnostics) {
  diagnostics.setFileName("sample.bminor");
  Lexer lexer("sample.bminor", source, diagnostics);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, diagnostics);
  return parser.parseProgram();
}
int main() {
  DiagnosticBag diagnostics;
  auto program = parse(
    "var g: integer = 1;\n"
    "function square(x: integer): integer;\n"
    "function main(): integer { var local: integer = g; return square(local); }\n"
    "function square(n: integer): integer { return n*n; }\n"
    "function later();\n"
    "function square(q: integer): integer;\n", diagnostics);
  require(!diagnostics.hasErrors(), "prototype syntax");
  require(program->declarations.size() == 6, "six AST declarations");
  require(static_cast<const FunctionDecl&>(*program->declarations[1]).isPrototype(), "prototype AST");
  require(!static_cast<const FunctionDecl&>(*program->declarations[3]).isPrototype(), "definition AST");
  auto result = scanGlobalDeclarations(*program, diagnostics);
  require(!diagnostics.hasErrors(), "compatible prototypes and definition");
  require(result.symbols.symbolCount() == 4, "four unique global symbols");
  require(result.symbols.scopeCount() == 1, "first pass does not create local scopes");
  require(!result.symbols.lookup(0, "local"), "local excluded from global scan");
  auto square = result.symbols.lookup(0, "square");
  require(square.has_value(), "square exists");
  require(result.functions.at(*square).prototypes.size() == 2, "multiple compatible prototypes");
  require(result.functions.at(*square).definition->loc.line == 4, "definition site");
  require(result.symbols.symbol(*square).definition.loc.line == 2, "first declaration site retained");
  require(result.symbols.symbol(*square).type.toString() == "function(integer): integer", "signature");
  require(result.bindings.at(program->declarations[1].get()) ==
          result.bindings.at(program->declarations[3].get()), "shared function binding");
  require(result.symbols.symbol(*result.symbols.lookup(0, "later")).type.toString() == "function(): void",
          "implicit void prototype");
  std::ostringstream dump;
  dumpGlobalDeclarations(result, dump);
  require(dump.str().find("[prototype only]") != std::string::npos, "prototype-only output");

  DiagnosticBag bad;
  auto invalid = parse(
    "var a: integer;\nvar a: boolean;\n"
    "function a(): integer { return 1; }\n"
    "function f(x: integer): integer;\n"
    "function f(x: boolean): integer { return 1; }\n"
    "function f(x: integer): integer { return x; }\n"
    "function f(y: integer): integer { return y; }\n"
    "var f: integer;\n"
    "function g(x: integer): integer;\n"
    "function g(x: integer): boolean;\n"
    "function g(x: integer, y: integer): integer;\n", bad);
  require(!bad.hasErrors(), "semantic errors are syntactically valid");
  auto rejected = scanGlobalDeclarations(*invalid, bad);
  require(bad.errorCount() == 7, "duplicates, kind conflicts, parameter/return/count mismatches");
  for (const auto& d : bad.all())
    require(d.phase == DiagnosticPhase::Semantic && d.length > 0, "semantic diagnostic spans");
  require(rejected.symbols.symbolCount() == 3, "no extraneous duplicate symbols");
  require(rejected.bindings.size() == 4, "rejected declaration bindings absent");

  DiagnosticBag recovered;
  auto partial = parse("function (): integer;\nvar okay: integer;\n", recovered);
  require(recovered.hasErrors(), "malformed name diagnosed by parser");
  auto scanned = scanGlobalDeclarations(*partial, recovered);
  require(!scanned.symbols.lookup(0, "<missing>"), "synthetic name excluded");
  require(scanned.symbols.lookup(0, "okay").has_value(), "later valid declaration retained");
  std::cout << "global declaration tests: PASS\n";
}
