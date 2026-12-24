/// @file dynamics.hpp
/// @brief How loud each moment of a voice or of the chords is, from its dynamics.

#pragma once

#include <cstdint>
#include <vector>

#include "fuga/sema/chords.hpp"
#include "fuga/syntax/ast.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

/// @brief The MIDI velocity of a level: 20 for `ppp` up to 127 for `fff`, 80 for `mf`.
/// @pre @p level is a level, not `cresc` or `dim`.
std::uint8_t velocity_of(ast::Dynamic level);

/// @brief A dynamic written at a moment of a voice or of the chords.
struct DynamicMark {
    theory::Rational time;  ///< When, in whole notes from the start.
    ast::Dynamic dynamic;   ///< Which one.
    SourceLoc loc;          ///< Where it was written.
};

/// @brief The dynamics of the bars of a voice, in order.
std::vector<DynamicMark> dynamics_of(const std::vector<ast::Bar>& bars);

/// @brief The dynamics of the chords, in order.
std::vector<DynamicMark> dynamics_of(const std::vector<TimedChord>& chords);

/// @brief How loud a part is along time: a step at each level written, `mf` before the
///        first one, and a ramp from a `cresc` or a `dim` to the next level.
class Loudness {
public:
    explicit Loudness(const std::vector<DynamicMark>& marks);

    /// @brief @p base, the velocity of a note at `mf`, made as loud as the part is at
    ///        @p time: half as loud at a level of half the velocity of `mf`.
    [[nodiscard]] std::uint8_t scaled(std::uint8_t base, theory::Rational time) const;

private:
    /// @brief The velocity at @p time, as for a note at `mf` with velocity 80.
    [[nodiscard]] theory::Rational at(theory::Rational time) const;

    struct Point {
        theory::Rational time;  ///< From when.
        int velocity;           ///< How loud.
        bool ramp;              ///< True if it goes on to the next point gradually.
    };
    std::vector<Point> points_;
};

}  // namespace fuga::sema
