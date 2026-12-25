#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

#include "bminor/source.h"

namespace bminor {

enum class Severity { Note, Info, Warning, Error };
enum class DiagnosticPhase { Unknown, Lexer, Parser, Semantic };

const char* severityName(Severity severity);
const char* phaseName(DiagnosticPhase phase);

struct Diagnostic {
  Severity severity = Severity::Error;
  std::string message;
  SourceLocation loc;
  std::string file;
  std::size_t length = 1; // byte span from loc.offset; zero for insertion/EOF
  DiagnosticPhase phase = DiagnosticPhase::Unknown;
};

class DiagnosticBag {
 public:
  void report(Severity severity, SourceLocation loc, std::string message,
              std::size_t length = 1, DiagnosticPhase phase = DiagnosticPhase::Unknown);
  void error(SourceLocation loc, std::string message, std::size_t length = 1,
             DiagnosticPhase phase = DiagnosticPhase::Unknown) {
    report(Severity::Error, loc, std::move(message), length, phase);
  }
  void warning(SourceLocation loc, std::string message, std::size_t length = 1,
               DiagnosticPhase phase = DiagnosticPhase::Unknown) {
    report(Severity::Warning, loc, std::move(message), length, phase);
  }
  void info(SourceLocation loc, std::string message, std::size_t length = 1,
            DiagnosticPhase phase = DiagnosticPhase::Unknown) {
    report(Severity::Info, loc, std::move(message), length, phase);
  }

  const std::vector<Diagnostic>& all() const { return diagnostics_; }
  bool hasErrors() const { return errorCount_ > 0; }
  std::size_t errorCount() const { return errorCount_; }
  void setFileName(const std::string& name) { file_ = name; }
  const std::string& fileName() const { return file_; }

  void print(std::ostream& out) const;
  // A single JSON array, including [] when there are no diagnostics.
  void printJson(std::ostream& out) const;

 private:
  std::vector<Diagnostic> diagnostics_;
  std::size_t errorCount_ = 0;
  std::string file_ = "<input>";
};

}  // namespace bminor
