/// @file chords.cpp
/// @brief Implementation of the chords in time.

#include "fuga/sema/chords.hpp"

#include <algorithm>
#include <cstdint>

#include "fuga/theory/duration.hpp"

namespace fuga::sema {

namespace {

/// @brief How long the bar @p index lasts, for the chords that share it.
theory::Rational shared_length(const ast::Score& score, std::size_t index) {
    const theory::Rational full = theory::bar_length(score.time.beats, score.time.beat_unit);
    if (!score.pickup) return full;
    if (index == 0) return theory::bar_length(score.pickup->beats, score.pickup->beat_unit);
    if (index + 1 < bar_count(score)) return full;

    theory::Rational longest;
    for (const ast::Voice& voice : score.voices) {
        if (index < voice.bars.size()) longest = std::max(longest, duration_of(voice.bars[index]));
    }
    return longest == theory::Rational(0) ? full : longest;
}

}  // namespace

std::size_t bar_count(const ast::Score& score) {
    std::size_t count = score.chords ? score.chords->bars.size() : 0;
    for (const ast::Voice& voice : score.voices) count = std::max(count, voice.bars.size());
    return count;
}

theory::Rational duration_of(const ast::Bar& bar) {
    theory::Rational total;
    for (const ast::Event& ev : bar.events) {
        total += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
    }
    return total;
}

std::vector<TimedChord> chord_timeline(const ast::Score& score) {
    std::vector<TimedChord> result;
    if (!score.chords) return result;

    theory::Rational t;
    for (std::size_t i = 0; i < score.chords->bars.size(); ++i) {
        const ast::ChordBar& bar = score.chords->bars[i];
        const theory::Rational share =
            shared_length(score, i) /
            theory::Rational(static_cast<std::int64_t>(bar.events.size()));
        for (const ast::ChordEvent& ev : bar.events) {
            const theory::Rational length =
                ev.value
                    ? theory::note_value(ev.value->denominator, ev.value->dotted, ev.value->triplet)
                    : share;
            result.push_back({t, t + length, theory::parse_chord(ev.symbol)});
            t += length;
        }
    }
    return result;
}

}  // namespace fuga::sema
