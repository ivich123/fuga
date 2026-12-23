/// @file helpers.hpp
/// @brief What many unit tests need: a piece parsed from a string, and checked.

#pragma once

#include <gtest/gtest.h>

#include <string>
#include <utility>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/directives.hpp"
#include "fuga/syntax/parser.hpp"

namespace fuga::test {

/// @brief Whether a test input may have syntax errors.
enum class Syntax {
    Valid,    ///< It must parse cleanly: an error is a mistake in the test itself.
    MayFail,  ///< It is about the errors, so they are expected.
};

/// @brief A piece parsed from a string, kept together with its diagnostics.
struct Parsed {
    explicit Parsed(std::string source, Syntax syntax = Syntax::MayFail) : text(std::move(source)) {
        Parser parser(text, diags);
        score = parser.parse();
        if (syntax == Syntax::Valid) {
            EXPECT_FALSE(diags.has_errors()) << "test input has syntax errors:\n" << text;
        }
    }

    /// @brief How many diagnostics have the rule id @p rule.
    [[nodiscard]] int count(const std::string& rule) const {
        int n = 0;
        for (const Diagnostic& d : diags.all()) n += d.rule == rule ? 1 : 0;
        return n;
    }

    /// @brief The rule ids reported, in order: `range tie`.
    [[nodiscard]] std::string rules() const {
        std::string out;
        for (const Diagnostic& d : diags.all()) out += (out.empty() ? "" : " ") + d.rule;
        return out;
    }

    /// @brief The only diagnostic, as `rule: message`, or how many there are.
    [[nodiscard]] std::string only() const {
        if (diags.all().size() != 1) return std::to_string(diags.all().size()) + " diagnostics";
        return diags.all()[0].rule + ": " + diags.all()[0].message;
    }

    std::string text;  ///< Owns the source: the tokens point into it.
    DiagnosticEngine diags;
    ast::Score score;
};

/// @brief A piece parsed, then checked as fugac does: its `// fuga:` directives
///        are read and the checks run, only if the syntax is valid.
struct Checked : Parsed {
    explicit Checked(std::string source, Syntax syntax = Syntax::Valid)
        : Parsed(std::move(source), syntax) {
        if (diags.has_errors()) return;
        sema::read_directives(text, 0, diags);
        sema::run_all_checks(score, diags);
    }
};

}  // namespace fuga::test
