#include "bminor/diagnostics.h"

#include <ostream>

namespace bminor {
namespace {

// Preserve well-formed UTF-8; escape malformed individual bytes so arbitrary
// input cannot produce an invalid JSON document.
std::size_t utf8Width(const std::string& text, std::size_t i) {
  const auto byte = [&](std::size_t n) {
    return static_cast<unsigned char>(text[n]);
  };
  const unsigned char c = byte(i);
  if (c < 0x80) return 1;
  std::size_t width = 0;
  if (c >= 0xC2 && c <= 0xDF) width = 2;
  else if (c >= 0xE0 && c <= 0xEF) width = 3;
  else if (c >= 0xF0 && c <= 0xF4) width = 4;
  if (!width || width > text.size() - i) return 0;
  for (std::size_t j = 1; j < width; ++j)
    if ((byte(i + j) & 0xC0) != 0x80) return 0;
  const auto second = byte(i + 1);
  if ((c == 0xE0 && second < 0xA0) || (c == 0xED && second >= 0xA0) ||
      (c == 0xF0 && second < 0x90) || (c == 0xF4 && second >= 0x90)) return 0;
  return width;
}

void jsonString(std::ostream& out, const std::string& text) {
  static const char digits[] = "0123456789abcdef";
  out << '"';
  for (std::size_t i = 0; i < text.size();) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (c == '"' || c == '\\') {
      out << '\\' << static_cast<char>(c);
      ++i;
    } else if (c < 0x20 || (c >= 0x80 && !utf8Width(text, i))) {
      out << "\\u00" << digits[c >> 4] << digits[c & 15];
      ++i;
    } else {
      const auto width = utf8Width(text, i);
      out.write(text.data() + i, static_cast<std::streamsize>(width));
      i += width;
    }
  }
  out << '"';
}

}  // namespace

const char* severityName(Severity severity) {
  switch (severity) {
    case Severity::Error: return "error";
    case Severity::Warning: return "warning";
    case Severity::Info: return "info";
    case Severity::Note: return "note";
  }
  return "note";
}

const char* phaseName(DiagnosticPhase phase) {
  switch (phase) {
    case DiagnosticPhase::Lexer: return "lexer";
    case DiagnosticPhase::Parser: return "parser";
    case DiagnosticPhase::Semantic: return "semantic";
    case DiagnosticPhase::Unknown: return "unknown";
  }
  return "unknown";
}

void DiagnosticBag::report(Severity severity, SourceLocation loc, std::string message,
                           std::size_t length, DiagnosticPhase phase) {
  diagnostics_.push_back(Diagnostic{severity, std::move(message), loc, file_,
                                    loc.valid ? length : 0, phase});
  if (severity == Severity::Error) ++errorCount_;
}

void DiagnosticBag::print(std::ostream& out) const {
  for (const Diagnostic& d : diagnostics_)
    out << d.loc.toString(d.file) << ": " << severityName(d.severity) << ": " << d.message << "\n";
}

void DiagnosticBag::printJson(std::ostream& out) const {
  out << '[';
  bool first = true;
  for (const Diagnostic& d : diagnostics_) {
    if (!first) out << ',';
    first = false;
    out << "{\"severity\":";
    jsonString(out, d.severity == Severity::Note ? "info" : severityName(d.severity));
    out << ",\"message\":";
    jsonString(out, d.message);
    out << ",\"file\":";
    jsonString(out, d.file);
    out << ",\"line\":" << (d.loc.valid ? d.loc.line : 0)
        << ",\"column\":" << (d.loc.valid ? d.loc.column : 0)
        << ",\"length\":" << d.length
        << ",\"offset\":" << (d.loc.valid ? d.loc.offset : 0)
        << ",\"valid\":" << (d.loc.valid ? "true" : "false")
        << ",\"phase\":";
    jsonString(out, phaseName(d.phase));
    out << '}';
  }
  out << "]\n";
}

}  // namespace bminor
