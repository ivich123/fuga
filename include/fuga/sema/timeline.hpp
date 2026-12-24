/// @file timeline.hpp
/// @brief The score as a sequence of vertical slices.
///
/// The AST is organised voice by voice (horizontally). Rules about how voices
/// move together need the score organised in time (vertically): at each
/// moment, which note is sounding in every voice. The timeline provides that.
///
///     time:      0     1/4    1/2    3/4
///     soprano:   E5    D5     C5     B4
///     bass:      A2    G2     F2     G2
///                ^ one slice per moment where some note starts

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/token.hpp"
#include "fuga/theory/pitch.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

/// @brief A note sounding in one voice at the time of a slice.
struct SoundingNote {
    theory::Pitch pitch;                   ///< The note.
    SourceLoc loc;                         ///< Where it was written.
    std::optional<theory::Pitch> written;  ///< As written, if a call moved it.
};

/// @brief What every voice is doing at one moment.
struct Slice {
    /// @brief When this moment happens, in whole notes from the start (0, 1/4, ...).
    theory::Rational onset;
    /// @brief One entry per voice, in the order the voices were declared.
    ///        std::nullopt means a rest, or that the voice has already ended.
    std::vector<std::optional<SoundingNote>> voices;
};

/// @brief Number of bars of a score: those of its longest voice, or its chords.
std::size_t bar_count(const ast::Score& score);

/// @brief How long bar @p index (from 0) should last: a bar of the time signature in force
///        there, or the pickup for the first bar, if there is one.
theory::Rational expected_length(const ast::Score& score, std::size_t index);

/// @brief When bar @p index (from 0) starts, if every bar before it lasts what it should.
theory::Rational bar_start(const ast::Score& score, std::size_t index);

/// @brief Total duration of the notes of a bar, in whole notes.
theory::Rational duration_of(const ast::Bar& bar);

/// @brief Builds the timeline of a score.
///
/// There is one slice for every moment where at least one voice starts a note
/// or a rest, sorted by time. A note that is still sounding (held) appears in
/// every slice until it ends.
/// @pre The score was parsed without errors.
std::vector<Slice> build_timeline(const ast::Score& score);

}  // namespace fuga::sema