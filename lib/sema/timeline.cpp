/// @file timeline.cpp
/// @brief Implementation of the timeline.

#include "fuga/sema/timeline.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

#include "fuga/sema/convert.hpp"
#include "fuga/theory/duration.hpp"

namespace fuga::sema {

namespace {

/// @brief An event of one voice placed in time.
struct TimedEvent {
    theory::Rational start;   ///< When it starts.
    theory::Rational end;     ///< When it ends (start + duration).
    const ast::Event* event;  ///< The note or rest.
};

/// @brief Lays out the events of a voice one after another, from time 0.
std::vector<TimedEvent> layout(const ast::Voice& voice) {
    std::vector<TimedEvent> result;
    theory::Rational t;
    for (const ast::Bar& bar : voice.bars) {
        for (const ast::Event& ev : bar.events) {
            const theory::Rational end =
                t + theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
            result.push_back({t, end, &ev});
            t = end;
        }
    }
    return result;
}

}  // namespace

std::size_t bar_count(const ast::Score& score) {
    std::size_t count = score.chords ? score.chords->bars.size() : 0;
    for (const ast::Voice& voice : score.voices) count = std::max(count, voice.bars.size());
    return count;
}

theory::Rational expected_length(const ast::Score& score, std::size_t index) {
    if (index == 0 && score.pickup) {
        return theory::bar_length(score.pickup->beats, score.pickup->beat_unit);
    }
    const ast::TimeSig& time = ast::time_at(score, index);
    return theory::bar_length(time.beats, time.beat_unit);
}

theory::Rational bar_start(const ast::Score& score, std::size_t index) {
    theory::Rational start;
    for (std::size_t i = 0; i < index; ++i) start += expected_length(score, i);
    return start;
}

theory::Rational duration_of(const ast::Bar& bar) {
    theory::Rational total;
    for (const ast::Event& ev : bar.events) {
        total += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
    }
    return total;
}

std::vector<Slice> build_timeline(const ast::Score& score) {
    // 1. Place every event in time, voice by voice.
    std::vector<std::vector<TimedEvent>> voices;
    for (const ast::Voice& voice : score.voices) voices.push_back(layout(voice));

    // 2. Collect every moment where something starts (std::set sorts and dedups).
    std::set<theory::Rational> onsets;
    for (const auto& events : voices) {
        for (const TimedEvent& te : events) onsets.insert(te.start);
    }

    // 3. For each moment, find what each voice is doing. Onsets are sorted,
    //    so each voice only needs a cursor that moves forward.
    std::vector<std::size_t> cursor(voices.size(), 0);
    std::vector<Slice> timeline;
    for (const theory::Rational& t : onsets) {
        Slice slice{t, {}};
        for (std::size_t v = 0; v < voices.size(); ++v) {
            const auto& events = voices[v];
            std::size_t& i = cursor[v];
            while (i < events.size() && events[i].end <= t) ++i;

            if (i < events.size() && events[i].start <= t &&
                events[i].event->kind == ast::EventKind::Note) {
                slice.voices.push_back(SoundingNote{
                    to_theory(events[i].event->pitch), events[i].event->loc,
                    events[i].event->written ? std::optional(to_theory(*events[i].event->written))
                                             : std::nullopt});
            } else {
                slice.voices.push_back(std::nullopt);  // rest, or the voice has ended
            }
        }
        timeline.push_back(std::move(slice));
    }
    return timeline;
}

}  // namespace fuga::sema