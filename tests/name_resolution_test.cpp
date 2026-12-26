#include <cstdlib>
#include <iostream>

#include "bminor/lexer.h"
#include "bminor/parser.h"
#include "bminor/name_resolution.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::unique_ptr<Program> parse(const std::string& source, DiagnosticBag& diagnostics) {
  diagnostics.setFileName("names.bminor");
  Lexer lexer("names.bminor", source, diagnostics);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, diagnostics);
  return parser.parseProgram();
}
NameResolution analyze(const Program& program, DiagnosticBag& diagnostics) {
  return resolveNames(program, buildScopes(program, scanGlobalDeclarations(program, diagnostics),
                   diagnostics), diagnostics);
}
const ResolvedUse* at(const NameResolution& result, std::size_t offset) {
  for (const auto& entry : result.bindings)
    if (entry.first->name.loc.offset == offset) return &entry.second;
  return nullptr;
}
int main() {
  const std::string source =
    "var g: integer;\n"
    "var initial: integer = g;\n"
    "function helper(n: integer): integer;\n"
    "function f(p: integer): integer {\n"
    "  var x: integer; var onlyWrite: integer; var a: array[integer];\n"
    "  x = p; x += g; onlyWrite = x;\n"
    "  { print(x); var x: integer = p; print(x); }\n"
    "  a[p] = x;\n"
    "  return helper(x) + f(p);\n"
    "}\n"
    "function helper(k: integer): integer { return k; }\n";
  DiagnosticBag d;
  auto ast = parse(source, d);
  require(!d.hasErrors(), "valid syntax");
  auto resolved = analyze(*ast, d);
  require(!d.hasErrors() && d.all().size() == 1, "only shadow warning");
  const auto& table = resolved.scoped.globals.symbols;
  auto x = table.lookupLocal(1, "x"), inner = table.lookupLocal(2, "x");
  auto p = table.lookupLocal(1, "p"), g = table.lookupLocal(0, "g");
  auto helper = table.lookupLocal(0, "helper"), f = table.lookupLocal(0, "f");
  require(x && inner && p && g && helper && f, "symbols exist");
  auto assignment = at(resolved, source.find("x = p"));
  auto compound = at(resolved, source.find("x += g"));
  require(assignment && assignment->symbol == *x && assignment->access == AccessKind::Write,
          "simple assignment write");
  require(compound && compound->symbol == *x && compound->access == AccessKind::ReadWrite,
          "compound assignment read-write");
  auto before = source.find("print(x)") + 6;
  auto after = source.find("print(x)", before) + 6;
  require(at(resolved, before) && at(resolved, before)->symbol == *x, "prior outer use");
  require(at(resolved, after) && at(resolved, after)->symbol == *inner, "shadowed use");
  require(at(resolved, source.find("helper(x)")) &&
          at(resolved, source.find("helper(x)"))->symbol == *helper, "prototype binding");
  require(at(resolved, source.find("f(p);")) &&
          at(resolved, source.find("f(p);"))->symbol == *f, "recursive call");
  require(table.symbol(*g).references.size() == 2, "global initializer and body reads");
  auto array = table.lookupLocal(1, "a");
  require(array && table.symbol(*array).references.size() == 1 &&
          table.symbol(*array).references[0].access == AccessKind::Read, "array element uses reference");
  auto onlyWrite = table.lookupLocal(1, "onlyWrite");
  require(onlyWrite && !table.symbol(*onlyWrite).used &&
          table.symbol(*onlyWrite).references.size() == 1, "write alone is not use");
  require(!table.symbol(*x).initialized, "no premature flow information");
  std::size_t refs = 0;
  for (SymbolId id = 0; id < table.symbolCount(); ++id)
    refs += table.symbol(id).references.size();
  require(refs == resolved.bindings.size(), "one reference per binding");

  const std::string badSource =
    "function main(): integer {\n"
    "  print(later); var later: integer;\n"
    "  print(futureGlobal);\n"
    "  print(missing);\n"
    "  { var sibling: integer; } { print(sibling); }\n"
    "  return futureFn();\n"
    "}\n"
    "var futureGlobal: integer;\n"
    "function futureFn(): integer { return 0; }\n";
  DiagnosticBag bad;
  auto badAst = parse(badSource, bad);
  require(!bad.hasErrors(), "invalid names parse");
  auto badResolved = analyze(*badAst, bad);
  require(bad.errorCount() == 5 && badResolved.bindings.empty(), "five unresolved uses");
  for (const auto& diagnostic : bad.all()) {
    require(diagnostic.phase == DiagnosticPhase::Semantic && diagnostic.length > 0,
            "semantic name span");
    const auto spelling = badSource.substr(diagnostic.loc.offset, diagnostic.length);
    require(diagnostic.message.find("'" + spelling + "'") != std::string::npos, "exact name span");
  }
  require(bad.all()[0].message.find("before declaration") != std::string::npos &&
          bad.all()[2].message.find("undefined identifier") != std::string::npos,
          "distinguish future and absent declaration");

  DiagnosticBag duplicates;
  auto dupAst = parse("function f() { var x: integer; var x: integer = nonexistent; }\n"
                      "function f() { print(missing); }\n", duplicates);
  auto dupResult = analyze(*dupAst, duplicates);
  require(duplicates.errorCount() == 2 && dupResult.bindings.empty(), "no rejected subtree cascade");

  DiagnosticBag recovery;
  auto recoveryAst = parse("function f() { print(); var x: integer = ; }\n", recovery);
  auto recoveryResult = analyze(*recoveryAst, recovery);
  require(recovery.hasErrors(), "parser recovery diagnostics");
  for (const auto& diagnostic : recovery.all())
    require(diagnostic.phase != DiagnosticPhase::Semantic, "no synthetic name error");
  require(recoveryResult.bindings.empty(), "synthetic names not bound");
  std::cout << "name resolution tests: PASS\n";
}
