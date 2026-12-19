/// @file ties.cpp
/// @brief Rule `tie`: a tie must join two notes of the same pitch.

#include <string>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::sema {

namespace {

/// @brief True if both pitches are written the same way (letter, accidental, octave).
bool same_spelling(const ast::Pitch& a, const ast::Pitch& b) {
    return a.pc.letter == b.pc.letter && a.pc.alter == b.pc.alter && a.octave == b.octave;
}

}  // namespace

void check_ties(const ast::Score& score, DiagnosticEngine& diags) {
    for (const ast::Voice& voice : score.voices) {
        const ast::Event* tied = nullptr;  // the previous event, if it was tied
        for (const ast::Bar& bar : voice.bars) {
            for (const ast::Event& ev : bar.events) {
                if (tied) {
                    const std::string from = to_string(to_theory(tied->pitch));
                    if (ev.kind == ast::EventKind::Rest) {
                        diags.error(tied->loc, "note " + from + " is tied to a rest", "tie");
                    } else if (!same_spelling(tied->pitch, ev.pitch)) {
                        diags.error(tied->loc,
                                    "note " + from + " is tied to a different note, " +
                                        to_string(to_theory(ev.pitch)),
                                    "tie");
                    }
                }
                tied = ev.tied ? &ev : nullptr;
            }
        }
        if (tied) {
            diags.error(tied->loc,
                        "note " + to_string(to_theory(tied->pitch)) +
                            " is tied, but it is the last note of voice '" + voice.name + "'",
                        "tie");
        }
    }
}

}  // namespace fuga::sema
