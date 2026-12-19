/// @file bar_length.cpp
/// @brief Rule `bar-length`: each bar must match the time signature.

#include <cstddef>
#include <cstdint>
#include <string>

#include "fuga/sema/checks.hpp"
#include "fuga/theory/duration.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

namespace {

/// @brief Total duration of a bar, in whole notes.
theory::Rational bar_duration(const ast::Bar& bar) {
    theory::Rational total;
    for (const ast::Event& ev : bar.events) {
        total += theory::note_value(ev.value.denominator, ev.value.dotted);
    }
    return total;
}

}  // namespace

void check_bar_length(const ast::Score& score, DiagnosticEngine& diags) {
    const std::uint32_t unit = score.time.beat_unit;
    const theory::Rational expected = theory::bar_length(score.time.beats, unit);

    for (const ast::Voice& voice : score.voices) {
        for (std::size_t i = 0; i < voice.bars.size(); ++i) {
            const ast::Bar& bar = voice.bars[i];
            const theory::Rational actual = bar_duration(bar);
            if (actual == expected) continue;

            // Report in beats of the time signature: "5 beats", "7/2 beats".
            const theory::Rational beats = actual * theory::Rational(unit);
            const std::string time = std::to_string(score.time.beats) + "/" +
                                     std::to_string(unit);
            diags.error(bar.loc,
                        "bar " + std::to_string(i + 1) + " of voice '" + voice.name +
                            "' has " + theory::to_string(beats) + " beats, but time " +
                            time + " needs " + std::to_string(score.time.beats),
                        "bar-length");
        }
    }
}

}  // namespace fuga::sema