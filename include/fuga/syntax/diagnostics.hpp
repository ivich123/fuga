///@file diagnostics.hpp
///@brief Errors and warnings reported by the compiler
///
/// Every phase (lexer, parser, checks) reports problems through a
/// DiagnosticsEngine instead of printing ot throwing. The driver decides how
/// to show them. They are printed in clang style :
///
/// file.fuga:10:22: error: invalid duration ':3' [syntax]

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/syntax/token.hpp"


namespace fuga{

///@brief How serious a diagnostic is.
enum class Severity : std::uint8_t {
    Error,  /// <The input is invalid. no output is produced
    Warning, /// <the input is valid but breaks a style rule
};

///@brief One error or warning, attached to a source location.
struct Diagnostic {
    Severity severity = Severity::Error;    ///< Error or warning
    SourceLoc loc;                          ///< Where the problem is
    std::string message;                    ///< Human readable description
    std::string rule;                       ///< Rule id
};

///@brief Collects the diagnostics of one compilation.
class DiagnosticEngine {
    public:
        ///@brief Reports an error.
        ///@param loc where the problem is.
        ///@param message Description of the problem
        ///@param rule Rule id. Defaults to syntax for lexer and parser errors
        void error(SourceLoc loc, std::string message, std::string rule = "syntax");

        /// @brief Reports a warning.
        /// @param loc     Where the problem is.
        /// @param message Description of the problem.
        /// @param rule    Rule id, e.g. `parallel-fifths`.
        void warning(SourceLoc loc, std::string message, std::string rule);

        ///@brief True if at least one error has been reported.
        [[nodiscard]] bool has_errors() const { return error_count_ > 0; }

        ///@brief All diagnostics, in the order they were reported
        [[nodiscard]] const std::vector<Diagnostic> &all() const { return diags_; }

    private:
        std::vector<Diagnostic> diags_; ///< Reported diagnostics
        std::size_t error_count_ = 0;    ///< Number of errors
};

///@brief Prints a diagnostic in clang style
///@param out Stream to print to (usually stderr)
///@param file File name shown at the start of the line
///@param daig The diagnostic
void print_diagnostic(std::FILE *out, std::string_view file, const Diagnostic &diag);

} //namespace fuga