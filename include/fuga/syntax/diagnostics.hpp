///@file diagnostics.hpp
///@brief Errors and warnings reported by the compiler
///
/// Every phase (lexer, parser, checks) reports problems through a
/// DiagnosticEngine instead of printing or throwing. The driver decides how
/// to show them. They are printed in clang style:
///
/// file.fuga:10:22: error: invalid duration ':3' [syntax]

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fuga/syntax/token.hpp"

namespace fuga {

///@brief How serious a diagnostic is.
enum class Severity : std::uint8_t {
    Error,    /// <The input is invalid. no output is produced
    Warning,  /// <the input is valid but breaks a style rule
};

///@brief One error or warning, attached to a source location.
struct Diagnostic {
    Severity severity = Severity::Error;  ///< Error or warning
    SourceLoc loc;                        ///< Where the problem is
    std::string message;                  ///< Human readable description
    std::string rule;                     ///< Rule id
};

///@brief Collects the diagnostics of one compilation.
class DiagnosticEngine {
public:
    ///@brief Reports an error.
    ///@param loc where the problem is.
    ///@param message Description of the problem
    ///@param rule Rule id. Defaults to syntax for lexer and parser errors
    void error(SourceLoc loc, std::string message, std::string rule = "syntax");

    /// @brief Reports a warning, unless its rule is allowed on that line.
    /// @param loc     Where the problem is.
    /// @param message Description of the problem.
    /// @param rule    Rule id, e.g. `parallel-fifths`.
    void warning(SourceLoc loc, std::string message, std::string rule);

    /// @brief Silences the warnings of a rule on one line, from now on.
    /// @param line Line number, starting at 1.
    /// @param rule Rule id, e.g. `voice-crossing`. Errors are never silenced.
    void allow(std::uint32_t line, std::string rule);

    ///@brief True if at least one error has been reported.
    [[nodiscard]] bool has_errors() const { return error_count_ > 0; }

    ///@brief All diagnostics, in the order they were reported
    [[nodiscard]] const std::vector<Diagnostic>& all() const { return diags_; }

private:
    /// @brief Stores a diagnostic, unless an identical one is already there.
    ///
    /// The notes of a phrase are checked every time it is called, so the same
    /// mistake can be found many times. It is enough to show it once.
    /// @return True if it was stored.
    bool add(Diagnostic diag);

    std::vector<Diagnostic> diags_;                            ///< Reported diagnostics
    std::size_t error_count_ = 0;                              ///< Number of errors
    std::set<std::pair<std::uint32_t, std::string>> allowed_;  ///< Silenced (line, rule) pairs
};

///@brief Prints a diagnostic in clang style
///@param out Stream to print to (usually stderr)
///@param file File name shown at the start of the line
///@param diag The diagnostic
void print_diagnostic(std::FILE* out, std::string_view file, const Diagnostic& diag);

}  // namespace fuga