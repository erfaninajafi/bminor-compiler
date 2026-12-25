#include <cstdlib>
#include <iostream>
#include <sstream>
#include "bminor/diagnostics.h"

using namespace bminor;
void require(bool ok, const char* message) {
  if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
int main() {
  DiagnosticBag bag;
  std::ostringstream empty;
  bag.printJson(empty);
  require(empty.str() == "[]\n", "empty JSON");
  bag.setFileName("first.bminor");
  const SourceLocation loc{5, 2, 3, true};
  bag.warning(loc, "quote \" and slash \\ and newline\n", 4, DiagnosticPhase::Semantic);
  require(!bag.hasErrors(), "warning is not error");
  bag.info(loc, "unused variable", 1, DiagnosticPhase::Semantic);
  require(!bag.hasErrors(), "info is not error");
  bag.setFileName("second.bminor");
  bag.error(SourceLocation::invalid(), "unknown location", 99, DiagnosticPhase::Parser);
  require(bag.errorCount() == 1, "error count");
  require(bag.all().at(0).file == "first.bminor", "file recorded at report time");
  require(bag.all().at(0).length == 4 && bag.all().at(2).length == 0, "span lengths");
  std::ostringstream text, json;
  bag.print(text);
  bag.printJson(json);
  require(text.str().find("first.bminor:2:3: warning:") != std::string::npos, "legacy format");
  require(json.str().find("\"severity\":\"info\"") != std::string::npos, "info severity");
  require(json.str().find("\\u000a") != std::string::npos, "control character escape");
  require(json.str().find("\"valid\":false") != std::string::npos, "unknown location");
  std::cout << "diagnostic unit tests: PASS\n";
}
