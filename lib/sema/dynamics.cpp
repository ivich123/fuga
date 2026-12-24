/// @file dynamics.cpp
/// @brief Implementation of the loudness of a part.

#include "fuga/sema/dynamics.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include "fuga/theory/duration.hpp"

namespace fuga::sema {

namespace {

constexpr int kMezzoForte = 80;

bool is_level(ast::Dynamic dynamic) {
    return dynamic != ast::Dynamic::Cresc && dynamic != ast::Dynamic::Dim;
}

}  // namespace

std::uint8_t velocity_of(ast::Dynamic level) {
    static constexpr std::array<std::uint8_t, 8> kVelocities{20, 35, 50, 65, 80, 96, 112, 127};
    return kVelocities[static_cast<std::size_t>(level)];
}

std::vector<DynamicMark> dynamics_of(const std::vector<ast::Bar>& bars) {
    std::vector<DynamicMark> marks;
    theory::Rational time;
    for (const ast::Bar& bar : bars) {
        for (const ast::Event& ev : bar.events) {
            if (ev.dynamic) marks.push_back({time, *ev.dynamic, ev.loc});
            if (ev.change) marks.push_back({time, *ev.change, ev.loc});
            time += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);
        }
    }
    return marks;
}

std::vector<DynamicMark> dynamics_of(const std::vector<TimedChord>& chords) {
    std::vector<DynamicMark> marks;
    for (const TimedChord& chord : chords) {
        if (chord.dynamic) marks.push_back({chord.start, *chord.dynamic, chord.loc});
        if (chord.change) marks.push_back({chord.start, *chord.change, chord.loc});
    }
    return marks;
}

Loudness::Loudness(const std::vector<DynamicMark>& marks) {
    int current = kMezzoForte;
    for (std::size_t i = 0; i < marks.size(); ++i) {
        if (is_level(marks[i].dynamic)) {
            current = velocity_of(marks[i].dynamic);
            points_.push_back({marks[i].time, current, false});
            continue;
        }
        // A crescendo or a diminuendo leads to the next level, if one follows it before
        // another change; if not, check_dynamics reports it and nothing changes.
        if (i + 1 < marks.size() && is_level(marks[i + 1].dynamic)) {
            points_.push_back({marks[i].time, current, true});
        }
    }
}

theory::Rational Loudness::at(theory::Rational time) const {
    // The last point at or before the time.
    const auto after =
        std::upper_bound(points_.begin(), points_.end(), time,
                         [](theory::Rational t, const Point& p) { return t < p.time; });
    if (after == points_.begin()) return theory::Rational(kMezzoForte);
    const Point& point = *(after - 1);
    if (!point.ramp || after == points_.end() || after->time == point.time) {
        return theory::Rational(point.velocity);
    }
    const theory::Rational part = (time - point.time) / (after->time - point.time);
    return theory::Rational(point.velocity) +
           theory::Rational(after->velocity - point.velocity) * part;
}

std::uint8_t Loudness::scaled(std::uint8_t base, theory::Rational time) const {
    const theory::Rational value =
        theory::Rational(base) * at(time) / theory::Rational(kMezzoForte);
    const auto rounded = (2 * value.num() + value.den()) / (2 * value.den());  // to the nearest
    return static_cast<std::uint8_t>(std::clamp<std::int64_t>(rounded, 1, 127));
}

}  // namespace fuga::sema
