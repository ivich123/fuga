/// @file bar_length.cpp
/// @brief Rule `bar-length`: each bar must match the time signature.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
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
        total += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
    }
    return total;
}

/// @brief How to call a bar in the messages: `bar 2 of phrase 'ground'` if it
///        was written in a phrase, or `bar 5 of voice 'bass'`.
std::string name_of(const ast::Bar& bar, std::size_t index, const ast::Voice& voice) {
    if (!bar.phrase.empty()) {
        return "bar " + std::to_string(bar.phrase_bar) + " of phrase '" + bar.phrase + "'";
    }
    return "bar " + std::to_string(index + 1) + " of voice '" + voice.name + "'";
}

}  // namespace

void check_bar_length(const ast::Score& score, DiagnosticEngine& diags) {
    const std::uint32_t unit = score.time.beat_unit;
    const theory::Rational full_bar = theory::bar_length(score.time.beats, unit);

    // The piece is as long as its longest voice.
    std::size_t bar_count = 0;
    for (const ast::Voice& voice : score.voices) {
        bar_count = std::max(bar_count, voice.bars.size());
    }

    // With a valid pickup, the last bar of the piece may be shortened so that
    // both add up to a full bar.
    std::optional<theory::Rational> short_last_bar;
    if (score.pickup) {
        const theory::Rational pickup =
            theory::bar_length(score.pickup->beats, score.pickup->beat_unit);
        if (pickup < full_bar) short_last_bar = full_bar - pickup;
    }

    for (const ast::Voice& voice : score.voices) {
        for (std::size_t i = 0; i < voice.bars.size(); ++i) {
            const ast::Bar& bar = voice.bars[i];
            const theory::Rational actual = bar_duration(bar);

            // What the bar must last, and the header line that says so.
            theory::Rational expected = full_bar;
            std::string source =
                "time " + std::to_string(score.time.beats) + "/" + std::to_string(unit);
            if (i == 0 && score.pickup) {
                const ast::Pickup& pickup = *score.pickup;
                expected = theory::bar_length(pickup.beats, pickup.beat_unit);
                if (expected >= full_bar) continue;  // invalid pickup: check_pickup reports it
                source = "pickup " + std::to_string(pickup.beats) + "/" +
                         std::to_string(pickup.beat_unit);
            }
            if (actual == expected) continue;

            const bool may_be_short = short_last_bar && i > 0 && i + 1 == bar_count;
            if (may_be_short && actual == *short_last_bar) continue;

            // Report in beats of the time signature: "5 beats", "7/2 beats".
            const theory::Rational beats = actual * theory::Rational(unit);
            const theory::Rational needed = expected * theory::Rational(unit);
            std::string alternative;
            if (may_be_short) {
                alternative = " (or " +
                              theory::to_string(*short_last_bar * theory::Rational(unit)) +
                              ", to complete the pickup)";
            }
            diags.error(bar.loc,
                        name_of(bar, i, voice) + " has " + theory::to_string(beats) +
                            " beats, but " + source + " needs " + theory::to_string(needed) +
                            alternative,
                        "bar-length");
        }
    }
}

}  // namespace fuga::sema