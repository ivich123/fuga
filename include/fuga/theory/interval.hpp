/// @file interval.hpp
/// @brief Musical intervals between two pitches.
///
/// An interval has two sizes: how many letter names it spans (C to G spans 5
/// letters: a "fifth") and how many semitones it spans (C to G is 7). Both are
/// needed: C-G and C-Abb are both 7 semitones, but the first is a perfect fifth
/// and the second a diminished sixth, which harmony treats differently.

#pragma once

#include "fuga/theory/pitch.hpp"

namespace fuga::theory {

/// @brief the distance between two pitches, from the lower to the higher one
struct Interval {
    /// @brief letter steps: 0 = unison, 1 = second, ..., 4 = fifth, 7 = octave
    ///         Compound intervals keep counting: 11 is a twelfth (octave + fifth).
    int steps = 0;
    /// @brief size in semitones: 7 for a perfect fifth, 12 for an octave
    int semitones = 0;

    /// @brief True for a perfect fifth or any compound of it (twelfth, ...).
    [[nodiscard]] bool is_perfect_fifth() const {
        return steps >= 0 && steps % 7 == 4 && semitones % 12 == 7;
    }

    /// @brief true for a perfect unison, an octave or any compound octave
    [[nodiscard]] bool is_perfect_octave() const {
        return steps >= 0 && steps % 7 == 0 && semitones % 12 == 0;
    }

    friend bool operator==(const Interval&, const Interval&) = default;
};

/// @brief Position of a pitch on the staff, counting letter names: C0 is 0,
///         D0 is 1, ..., C1 is 7. Accidentals do not change it.
int diatonic_index(const Pitch& pitch);

/// @brief The interval between two pitches, in either order.
///
/// It is always measured from the lower pitch to the higher one, so
/// interval_between(G4, C4) is the same fourth as interval_between(C4, G4).
/// If both sound the same (e.g. B#3 and C4), the one with the lower letter
/// position counts as the lower pitch.
Interval interval_between(const Pitch& a, const Pitch& b);

}  // namespace fuga::theory