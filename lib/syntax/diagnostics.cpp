#include "fuga/syntax/diagnostics.hpp"

#include <algorithm>
#include <utility>

namespace fuga {

void DiagnosticEngine::error(SourceLoc loc, std::string message, std::string rule) {
    if (add({Severity::Error, loc, std::move(message), std::move(rule)})) ++error_count_;
}

void DiagnosticEngine::warning(SourceLoc loc, std::string message, std::string rule) {
    if (allowed_.contains({loc.line, rule})) return;
    add({Severity::Warning, loc, std::move(message), std::move(rule)});
}

bool DiagnosticEngine::add(Diagnostic diag) {
    const bool repeated = std::any_of(diags_.begin(), diags_.end(), [&](const Diagnostic& d) {
        return d.loc.line == diag.loc.line && d.loc.column == diag.loc.column &&
               d.rule == diag.rule && d.message == diag.message;
    });
    if (repeated) return false;
    diags_.push_back(std::move(diag));
    return true;
}

void DiagnosticEngine::allow(std::uint32_t line, std::string rule) {
    allowed_.emplace(line, std::move(rule));
}

void print_diagnostic(std::FILE* out, std::string_view file, const Diagnostic& diag) {
    const char* severity = diag.severity == Severity::Error ? "error" : "warning";
    std::fprintf(out, "%.*s:%u:%u: %s: %s [%s]\n", static_cast<int>(file.size()), file.data(),
                 diag.loc.line, diag.loc.column, severity, diag.message.c_str(), diag.rule.c_str());
}

}  // namespace fuga