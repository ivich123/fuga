/// @file chords.hpp
/// @brief The chords of a score, placed in time.

#pragma once

#include <optional>
#include <vector>

#include "fuga/syntax/ast.hpp"
#include "fuga/theory/chord.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

/// @brief A chord and when it sounds, in whole notes from the start.
struct TimedChord {
    theory::Rational start;               ///< When it starts.
    theory::Rational end;                 ///< When it ends.
    std::optional<theory::Chord> chord;   ///< The chord, or std::nullopt for a rest.
    std::optional<ast::Dynamic> dynamic;  ///< A level written just before it.
    std::optional<ast::Dynamic> change;   ///< `@cresc` or `@dim` written just before it.
    SourceLoc loc;                        ///< Where it was written.
    std::optional<ast::Tempo> tempo;      ///< A tempo written just before it.
    std::optional<ast::TempoChangeMark> tempo_change;  ///< `tempo rit` written just before it.
};

/// @brief Places the chords of a score in time.
///
/// Chords without a duration share their bar equally: `F G7` is half a bar each.
/// The first bar lasts the pickup, if there is one, and the last bar lasts what
/// the voices do, if they shorten it to complete the pickup.
/// @pre The checks found no errors.
std::vector<TimedChord> chord_timeline(const ast::Score& score);

}  // namespace fuga::sema
