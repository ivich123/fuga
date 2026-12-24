/// @file checks.cpp
/// @brief Runs all semantic checks.

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

void run_all_checks(const ast::Score& score, DiagnosticEngine& diags) {
    // Errors: the same in every style.
    check_instruments(score, diags);
    check_drums(score, diags);
    check_chords(score, diags);
    check_pickup(score, diags);
    check_bar_length(score, diags);
    check_ties(score, diags);
    check_dynamics(score, diags);
    check_tempo(score, diags);

    // Warnings: the style decides which apply.
    const ast::Style style = ast::style_of(score);
    check_voice_length(score, diags);
    check_range(score, diags);
    if (style != ast::Style::Free) check_chord_tones(score, diags);  // lenient in jazz
    if (style == ast::Style::Classical) {
        check_parallels(score, diags);
        check_voice_crossing(score, diags);
    }
}

}  // namespace fuga::sema