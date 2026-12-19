/// @file checks.cpp
/// @brief Runs all semantic checks.

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

void run_all_checks(const ast::Score& score, DiagnosticEngine& diags) {
    check_bar_length(score, diags);
    check_range(score, diags);
    // Next: check_parallels...
}

}  // namespace fuga::sema