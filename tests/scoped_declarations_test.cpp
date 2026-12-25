#include <cstdlib>
#include <iostream>

#include "bminor/lexer.h"
#include "bminor/parser.h"
#include "bminor/scoped_declarations.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::unique_ptr<Program> parse(const std::string& source, DiagnosticBag& diagnostics) {
  diagnostics.setFileName("scopes.bminor");
  Lexer lexer("scopes.bminor", source, diagnostics);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, diagnostics);
  return parser.parseProgram();
}
int main() {
  const std::string source =
    "var g: integer;\n"
    "function f(proto: integer): integer;\n"
    "function f(p: integer): integer {\n"
    "  var x: integer = p;\n"
    "  { print(x); var x: integer = g; print(x); }\n"
    "  { var y: integer = p; print(y); }\n"
    "  var later: integer = 1;\n"
    "  return x;\n"
    "}\n"
    "var laterGlobal: integer;\n"
    "function h(): integer { return 1; }\n";
  DiagnosticBag d;
  auto ast = parse(source, d);
  require(!d.hasErrors(), "source parses");
  auto globals = scanGlobalDeclarations(*ast, d);
  auto scoped = buildScopes(*ast, std::move(globals), d);
  auto& table = scoped.globals.symbols;
  require(!d.hasErrors() && d.all().size() == 1 &&
          d.all()[0].severity == Severity::Warning, "one shadow warning");
  require(table.scopeCount() == 5, "global, f body, two sibling blocks, h body");
  require(table.scope(1).parent == 0 && table.scope(2).parent == 1 &&
          table.scope(3).parent == 1 && table.scope(4).parent == 0, "scope parents");
  auto outer = table.lookupLocal(1, "x"), inner = table.lookupLocal(2, "x");
  require(outer && inner && outer != inner, "shadowed variable has distinct identity");
  auto p = table.lookupLocal(1, "p");
  require(p && table.symbol(*p).kind == SymbolKind::Parameter &&
          table.symbol(*p).initialized, "parameters initialized");
  require(!table.lookup(1, "proto"), "prototype name not visible");
  require(table.lookup(3, "y").has_value(), "local in sibling");
  require(!table.lookup(2, "y") && !table.lookup(4, "p") &&
          !table.lookup(0, "x"), "sibling and function isolation");
  auto first = source.find("print(x)") + 6;
  auto second = source.find("print(x)", first) + 6;
  require(lookupVisible(table, 2, "x", first) == outer, "earlier outer visible");
  require(lookupVisible(table, 2, "x", second) == inner, "inner visible after declaration");
  require(!lookupVisible(table, 1, "later", first), "future local excluded");
  require(!lookupVisible(table, 1, "laterGlobal", first), "future global excluded");
  require(scoped.scopeAt(first) == 2 && scoped.scopeAt(source.find("return x")) == 1 &&
          scoped.scopeAt(source.find("var laterGlobal")) == 0, "cursor ranges");
  const auto& fn = static_cast<const FunctionDecl&>(*ast->declarations[2]);
  require(scoped.localBindings.at(fn.params[0].get()) == *p, "parameter binding");
  const auto& body = static_cast<const Block&>(*fn.body);
  require(scoped.nodeScopes.at(&body) == 1, "body scope matches parameter scope");
  require(scoped.localBindings.at(body.items[0].get()) == *outer, "local binding");
  const auto& nested = static_cast<const Block&>(*body.items[1]);
  const auto& print = static_cast<const PrintStmt&>(*nested.items[0]);
  require(scoped.nodeScopes.at(print.arguments[0].get()) == 2, "expression scope");

  DiagnosticBag bad;
  auto invalid = parse("function f(p: integer, p: integer): integer { "
                       "var p: integer; var x: integer; var x: integer; return 0; }\n"
                       "function proto(a: integer, a: integer);\n"
                       "function later(): integer { var future: integer; return 0; }\n"
                       "var future: integer;\n", bad);
  require(!bad.hasErrors(), "duplicate declarations parse");
  auto badScopes = buildScopes(*invalid, scanGlobalDeclarations(*invalid, bad), bad);
  require(bad.errorCount() == 4 && bad.all().size() == 4, "duplicate parameter/local errors, no future shadow");
  require(badScopes.localBindings.size() == 3, "only valid locals bound");

  const std::string incomplete = "function f() { { var x: integer; ";
  DiagnosticBag partial;
  auto incompleteAst = parse(incomplete, partial);
  auto partialScopes = buildScopes(*incompleteAst, scanGlobalDeclarations(*incompleteAst, partial), partial);
  require(partial.hasErrors(), "missing brace reported");
  require(partialScopes.scopeAt(incomplete.size()) == 2, "EOF inside incomplete nested scope");
  std::cout << "scoped declaration tests: PASS\n";
}
