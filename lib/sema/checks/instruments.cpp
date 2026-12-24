/// @file instruments.cpp
/// @brief Rule `unknown-instrument`: every instrument must be known.

#include <string>

#include "fuga/sema/checks.hpp"
#include "fuga/theory/instrument.hpp"

namespace fuga::sema {

namespace {

/// @param drums True if `drums` is allowed: in a voice, not for the chords.
void check_name(const ast::InstrumentRef& ref, bool drums, DiagnosticEngine& diags) {
    if (ref.name.empty() || theory::find_instrument(ref.name)) return;  // none written, or known
    if (ref.name == "drums") {
        if (!drums)
            diags.error(ref.loc, "the chords cannot be played on drums", "unknown-instrument");
        return;
    }
    std::string known;
    for (const theory::Instrument& instrument : theory::instruments()) {
        known += (known.empty() ? "" : ", ") + std::string(instrument.name);
    }
    if (drums) known += ", drums";
    diags.error(ref.loc, "unknown instrument '" + ref.name + "' (expected " + known + ")",
                "unknown-instrument");
}

}  // namespace

void check_instruments(const ast::Score& score, DiagnosticEngine& diags) {
    for (const ast::Voice& voice : score.voices) check_name(voice.instrument, true, diags);
    if (score.chords) check_name(score.chords->instrument, false, diags);
}

}  // namespace fuga::sema
