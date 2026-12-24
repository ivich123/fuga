/// @file tempo.hpp
/// @brief How fast the piece goes at each moment, from the tempos written in its music.
///
/// A tempo written in any voice, or in the chords, changes it for the whole piece:
///
///     voice melody { C4:4 D4 E4 F4 | tempo rit G4:2 E4 | tempo 60 C4:1 }
///
/// goes at the tempo of the header up to the second bar, slows down along it, and is at
/// 60 from the third.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "fuga/syntax/ast.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

/// @brief The tempo when the header does not say one, in quarter notes per minute.
inline constexpr std::uint32_t kDefaultTempoBpm = 90;

/// @brief The tempo the piece starts with: the one of the header, or kDefaultTempoBpm.
std::uint32_t initial_tempo(const ast::Score& score);

/// @brief A tempo written at a moment of the piece: a new one, or a change towards the next.
struct TempoMark {
    theory::Rational time;                   ///< When, in whole notes from the start.
    std::optional<std::uint32_t> bpm;        ///< `tempo 120`; nothing for a change.
    std::optional<ast::TempoChange> change;  ///< `tempo rit` or `tempo accel`.
    SourceLoc loc;                           ///< Where it was written.
};

/// @brief Every tempo written in the voices and the chords of @p score, in time order,
///        a new tempo before a change at the same moment. The same mark written in two
///        parts at the same moment, as when every voice says it, is kept once.
std::vector<TempoMark> tempo_marks(const ast::Score& score);

/// @brief The new tempo a `rit` or an `accel` at @p i leads to: the first mark after its
///        moment, if it is a new tempo. Marks at its own moment, written in other parts,
///        do not count. std::nullopt if there is none.
std::optional<std::uint32_t> target_of(const std::vector<TempoMark>& marks, std::size_t i);

/// @brief How fast the piece goes along time: a step at each tempo written, and a ramp
///        from a `rit` or an `accel` to the next tempo.
class TempoMap {
public:
    /// @param initial The tempo before the first mark.
    /// @param marks   As tempo_marks() gives them. Of two tempos at the same moment, the
    ///                first counts (check_tempo reports the other).
    TempoMap(std::uint32_t initial, const std::vector<TempoMark>& marks);

    /// @brief The tempo at @p time, in quarter notes per minute.
    [[nodiscard]] theory::Rational at(theory::Rational time) const;

    /// @brief The tempo changes to write in a MIDI file: (time, tempo) from time 0, with a
    ///        step every @p step along a ramp, each different from the one before.
    [[nodiscard]] std::vector<std::pair<theory::Rational, theory::Rational>> changes(
        theory::Rational step) const;

private:
    struct Point {
        theory::Rational time;  ///< From when.
        std::uint32_t bpm;      ///< How fast.
        bool ramp;              ///< True if it goes on to the next point gradually.
    };
    std::uint32_t initial_;
    std::vector<Point> points_;
};

}  // namespace fuga::sema
