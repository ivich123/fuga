/// @file checks.cpp
/// @brief Runs all semantic checks.

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

void run_all_checks(const ast::Score& score, DiagnosticEngine& diags) {
    check_instruments(score, diags);
    check_chords(score, diags);
    check_chord_tones(score, diags);
    check_pickup(score, diags);
    check_bar_length(score, diags);
    check_voice_length(score, diags);
    check_ties(score, diags);
    check_range(score, diags);
    check_parallels(score, diags);
    check_voice_crossing(score, diags);
}

}  // namespace fuga::sema