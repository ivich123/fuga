/// @file tempo.cpp
/// @brief Implementation of the tempo of a piece along time.

#include "fuga/sema/tempo.hpp"

#include <algorithm>
#include <cstddef>

#include "fuga/sema/chords.hpp"
#include "fuga/theory/duration.hpp"

namespace fuga::sema {

namespace {

/// @brief Adds the tempos written before a note, a rest or a chord at @p time.
template <typename E>
void add_marks(const E& ev, theory::Rational time, std::vector<TempoMark>& marks) {
    if (ev.tempo) marks.push_back({time, ev.tempo->bpm, std::nullopt, ev.tempo->loc});
    if (ev.tempo_change) {
        marks.push_back({time, std::nullopt, ev.tempo_change->change, ev.tempo_change->loc});
    }
}

/// @brief True if @p a and @p b say the same at the same moment.
bool same(const TempoMark& a, const TempoMark& b) {
    return a.time == b.time && a.bpm == b.bpm && a.change == b.change;
}

}  // namespace

std::uint32_t initial_tempo(const ast::Score& score) {
    return score.tempo ? score.tempo->bpm : kDefaultTempoBpm;
}

std::vector<TempoMark> tempo_marks(const ast::Score& score) {
    std::vector<TempoMark> all;
    for (const ast::Voice& voice : score.voices) {
        theory::Rational time;
        for (const ast::Bar& bar : voice.bars) {
            for (const ast::Event& ev : bar.events) {
                add_marks(ev, time, all);
                time += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
            }
        }
    }
    if (score.chords) {
        for (const TimedChord& chord : chord_timeline(score)) add_marks(chord, chord.start, all);
    }

    // In time order, and at the same moment a new tempo before a change, as written in a
    // part: `tempo 120 tempo rit` starts at 120 and slows down from there.
    std::stable_sort(all.begin(), all.end(), [](const TempoMark& a, const TempoMark& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.bpm.has_value() && !b.bpm.has_value();
    });

    std::vector<TempoMark> marks;
    for (const TempoMark& mark : all) {
        const bool repeated = std::any_of(marks.rbegin(), marks.rend(), [&](const TempoMark& m) {
            return m.time == mark.time && same(m, mark);
        });
        if (!repeated) marks.push_back(mark);
    }
    return marks;
}

std::optional<std::uint32_t> target_of(const std::vector<TempoMark>& marks, std::size_t i) {
    std::size_t next = i + 1;
    while (next < marks.size() && marks[next].time == marks[i].time) ++next;
    if (next == marks.size()) return std::nullopt;
    return marks[next].bpm;
}

TempoMap::TempoMap(std::uint32_t initial, const std::vector<TempoMark>& marks) : initial_(initial) {
    std::uint32_t current = initial;
    for (std::size_t i = 0; i < marks.size(); ++i) {
        const TempoMark& mark = marks[i];
        if (mark.bpm) {
            // Two tempos at the same moment: the first one counts.
            if (!points_.empty() && points_.back().time == mark.time && !points_.back().ramp) {
                continue;
            }
            current = *mark.bpm;
            points_.push_back({mark.time, current, false});
            continue;
        }
        // A rit or an accel leads to the next tempo, if one follows it later; if not,
        // check_tempo reports it and nothing changes.
        const bool reached = target_of(marks, i).has_value();
        const bool first_here =
            points_.empty() || points_.back().time != mark.time || !points_.back().ramp;
        if (reached && first_here) points_.push_back({mark.time, current, true});
    }
}

theory::Rational TempoMap::at(theory::Rational time) const {
    // The last point at or before the time.
    const auto after =
        std::upper_bound(points_.begin(), points_.end(), time,
                         [](theory::Rational t, const Point& p) { return t < p.time; });
    if (after == points_.begin()) return theory::Rational(initial_);
    const Point& point = *(after - 1);
    if (!point.ramp || after == points_.end()) return theory::Rational(point.bpm);
    const theory::Rational part = (time - point.time) / (after->time - point.time);
    return theory::Rational(point.bpm) +
           theory::Rational(static_cast<std::int64_t>(after->bpm) - point.bpm) * part;
}

std::vector<std::pair<theory::Rational, theory::Rational>> TempoMap::changes(
    theory::Rational step) const {
    std::vector<std::pair<theory::Rational, theory::Rational>> out;
    const auto add = [&out](theory::Rational time, theory::Rational bpm) {
        if (!out.empty() && out.back().first == time) out.pop_back();  // the later one counts
        if (!out.empty() && out.back().second == bpm) return;          // nothing changes
        out.emplace_back(time, bpm);
    };
    add(theory::Rational(0), theory::Rational(initial_));
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const Point& point = points_[i];
        if (!point.ramp || i + 1 == points_.size()) {
            add(point.time, theory::Rational(point.bpm));
            continue;
        }
        for (theory::Rational t = point.time; t < points_[i + 1].time; t += step) add(t, at(t));
    }
    return out;
}

}  // namespace fuga::sema
