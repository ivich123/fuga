/// @file duration.hpp
/// @brief Note values and bar lengths as fractions of a whole note.

#pragma once

#include <cstdint>

#include "fuga/theory/rational.hpp"

namespace fuga::theory {

/// @brief Duration of a written note value, in whole notes.
///
/// Examples: quarter (4) is 1/4, dotted quarter is 3/8, triplet eighth is 1/12.
/// @param denominator 1 (whole), 2 (half), 4 (quarter), 8, 16 or 32.
/// @param dotted      True for a dotted value (1.5 times longer).
/// @param triplet     True for a triplet value (2/3 as long).
/// @pre @p denominator is not zero.
constexpr Rational note_value(std::uint32_t denominator, bool dotted, bool triplet) {
    Rational base{1, denominator};
    if (dotted) {
        base = base * Rational{3, 2};
    }
    if (triplet) {
        base = base * Rational{2, 3};
    }
    return base;
}

/// @brief Length of one bar for a time signature, in whole notes.
///
/// Examples: 4/4 is 1, 3/4 is 3/4, 6/8 is 3/4.
/// @param beats     Numerator of the time signature.
/// @param beat_unit Denominator of the time signature.
/// @pre @p beat_unit is not zero.
constexpr Rational bar_length(std::uint32_t beats, std::uint32_t beat_unit) {
    return Rational{beats, beat_unit};
}

}  // namespace fuga::theory