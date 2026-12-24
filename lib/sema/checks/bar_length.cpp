/// @file bar_length.cpp
/// @brief Rule `bar-length`: each bar must match the time signature.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <tuple>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/timeline.hpp"
#include "fuga/theory/duration.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

namespace {

/// @brief How to call a bar in the messages: `bar 2 of phrase 'ground'` if it
///        was written in a phrase, or `bar 5 of voice 'bass'`.
std::string name_of(const ast::Bar& bar, std::size_t index, const ast::Voice& voice) {
    if (!bar.phrase.empty()) {
        return "bar " + std::to_string(bar.phrase_bar) + " of phrase '" + bar.phrase + "'";
    }
    return "bar " + std::to_string(index + 1) + " of voice '" + voice.name + "'";
}

/// @brief The same for a bar of chords: `bar 1 of progression 'verse'`.
std::string name_of(const ast::ChordBar& bar, std::size_t index) {
    if (!bar.progression.empty()) {
        return "bar " + std::to_string(bar.progression_bar) + " of progression '" +
               bar.progression + "'";
    }
    return "bar " + std::to_string(index + 1) + " of the chords";
}

/// @brief Total duration of a bar of chords, or std::nullopt if they share it
///        equally, and so always fill it.
std::optional<theory::Rational> duration_of_chords(const ast::ChordBar& bar) {
    theory::Rational total;
    for (const ast::ChordEvent& ev : bar.events) {
        if (!ev.value) return std::nullopt;
        total += theory::note_value(ev.value->denominator, ev.value->dotted, ev.value->triplet);
    }
    return total;
}

}  // namespace

void check_bar_length(const ast::Score& score, DiagnosticEngine& diags) {
    const std::size_t last = bar_count(score);

    // A full bar of the time signature in force at bar i.
    const auto full_bar_at = [&](std::size_t i) {
        const ast::TimeSig& time = ast::time_at(score, i);
        return theory::bar_length(time.beats, time.beat_unit);
    };

    // With a valid pickup, the last bar of the piece may be shortened so that
    // both add up to a full bar.
    std::optional<theory::Rational> short_last_bar;
    if (score.pickup && last > 1) {
        const theory::Rational pickup =
            theory::bar_length(score.pickup->beats, score.pickup->beat_unit);
        const theory::Rational full_bar = full_bar_at(last - 1);
        if (pickup < full_bar_at(1) && pickup < full_bar) short_last_bar = full_bar - pickup;
    }

    // A bar written once can be played many times (`C4 * 4`): its mistake is reported
    // once, where it is written.
    std::set<std::tuple<FileId, std::uint32_t, std::uint32_t>> reported;

    // Checks the bar number i (from 0), called `name`, that lasts `actual`.
    const auto check = [&](std::size_t i, theory::Rational actual, SourceLoc loc,
                           const std::string& name) {
        // What the bar must last, and the line that says so: the time signature in force
        // there, from the header or from the music.
        const ast::TimeSig& time = ast::time_at(score, i);
        const std::uint32_t unit = time.beat_unit;
        theory::Rational expected = full_bar_at(i);
        std::string source = "time " + std::to_string(time.beats) + "/" + std::to_string(unit);
        if (i == 0 && score.pickup) {
            const ast::Pickup& pickup = *score.pickup;
            expected = theory::bar_length(pickup.beats, pickup.beat_unit);
            if (expected >= full_bar_at(1)) return;  // invalid pickup: check_pickup reports it
            source =
                "pickup " + std::to_string(pickup.beats) + "/" + std::to_string(pickup.beat_unit);
        }
        if (actual == expected) return;

        const bool may_be_short = short_last_bar && i > 0 && i + 1 == last;
        if (may_be_short && actual == *short_last_bar) return;

        // Report in beats of the time signature: "5 beats", "7/2 beats".
        const theory::Rational beats = actual * theory::Rational(unit);
        const theory::Rational needed = expected * theory::Rational(unit);
        std::string alternative;
        if (may_be_short) {
            alternative = " (or " + theory::to_string(*short_last_bar * theory::Rational(unit)) +
                          ", to complete the pickup)";
        }
        if (!reported.insert({loc.file, loc.line, loc.column}).second) return;
        diags.error(loc,
                    name + " has " + theory::to_string(beats) + " beats, but " + source +
                        " needs " + theory::to_string(needed) + alternative,
                    "bar-length");
    };

    for (const ast::Voice& voice : score.voices) {
        for (std::size_t i = 0; i < voice.bars.size(); ++i) {
            const ast::Bar& bar = voice.bars[i];
            check(i, duration_of(bar), bar.loc, name_of(bar, i, voice));
        }
    }
    if (!score.chords) return;
    for (std::size_t i = 0; i < score.chords->bars.size(); ++i) {
        const ast::ChordBar& bar = score.chords->bars[i];
        if (const auto actual = duration_of_chords(bar)) {
            check(i, *actual, bar.loc, name_of(bar, i));
        }
    }
}

}  // namespace fuga::sema
