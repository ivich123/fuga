/// @file interval.cpp
/// @brief Implementation of intervals.

#include "fuga/theory/interval.hpp"

namespace fuga::theory {

int diatonic_index(const Pitch& pitch) {
    // letter enumerators are declared iun scale order: C = 0 .. B = 6.
    return pitch.octave * 7 + static_cast<int>(pitch.letter);
}

Interval interval_between(const Pitch& a, const Pitch& b) {
    const bool a_is_lower =
        a.midi() < b.midi() || (a.midi() == b.midi() && diatonic_index(a) <= diatonic_index(b));
    const Pitch& low = a_is_lower ? a : b;
    const Pitch& high = a_is_lower ? b : a;
    return Interval{diatonic_index(high) - diatonic_index(low), high.midi() - low.midi()};
}

}  // namespace fuga::theory