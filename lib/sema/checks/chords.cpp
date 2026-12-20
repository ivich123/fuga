/// @file chords.cpp
/// @brief Rule `unknown-chord`: every chord symbol must be known.

#include "fuga/sema/checks.hpp"
#include "fuga/theory/chord.hpp"

namespace fuga::sema {

namespace {

void check_bars(const std::vector<ast::ChordBar>& bars, DiagnosticEngine& diags) {
    for (const ast::ChordBar& bar : bars) {
        for (const ast::ChordEvent& ev : bar.events) {
            if (ev.symbol.empty() || theory::parse_chord(ev.symbol)) continue;  // a rest, or known
            diags.error(ev.loc, "unknown chord '" + ev.symbol + "'", "unknown-chord");
        }
    }
}

}  // namespace

void check_chords(const ast::Score& score, DiagnosticEngine& diags) {
    // Progressions are checked too, even if nobody calls them.
    for (const ast::Progression& progression : score.progressions) {
        check_bars(progression.bars, diags);
    }
    if (score.chords) check_bars(score.chords->bars, diags);
}

}  // namespace fuga::sema
