#include "fuga/syntax/diagnostics.hpp"

#include <utility>


namespace fuga {

void DiagnosticEngine::error(SourceLoc loc, std::string message, std::string rule){
    diags_.push_back({Severity::Error, loc, std::move(message), std::move(rule)});
    ++error_count_;
}

void DiagnosticEngine::warning(SourceLoc loc, std::string message, std::string rule){
    diags_.push_back({Severity::Warning, loc, std::move(message), std::move(rule)});
}

void print_diagnostic(std::FILE* out, std::string_view file, const Diagnostic& diag){
    const char *severity = diag.severity == Severity::Error ? "error" : "warning";
    std::fprintf(out, "%.*s:%u:%u: %s: %s [%s]\n",
                static_cast<int>(file.size()), file.data(),
                diag.loc.line, diag.loc.column, severity,
                diag.message.c_str(), diag.rule.c_str());
}

} // namespace fuga