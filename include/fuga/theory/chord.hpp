/// @file chord.hpp
/// @brief Chords: from a symbol such as `Am7` to its notes.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/theory/interval.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::theory {

/// @brief A chord: a root and the intervals above it.
struct Chord {
    Letter root = Letter::C;          ///< Letter of the root: A in `Am7`.
    int alter = 0;                    ///< Accidental of the root: -1 in `Bb7`.
    std::string type;                 ///< What follows the root: `m7` in `Am7`, empty in `C`.
    std::vector<Interval> intervals;  ///< From the root to each note, the root itself included.
};

/// @brief Reads a chord symbol, such as `C`, `Am7`, `Bbmaj7` or `F#m7b5`.
///
/// Types: major (nothing), `m`, `dim`, `aug`, `sus2`, `sus4`, `6`, `m6`, `7`,
/// `maj7`, `m7`, `m7b5`, `dim7`, `add9`, `9`, `maj9` and `m9`.
/// @return The chord, or std::nullopt if the root or the type is not known.
std::optional<Chord> parse_chord(std::string_view symbol);

/// @brief The notes of a chord, from the root up.
///
/// Notes are spelled as musicians do: Cm is C Eb G, not C D# G. The only
/// exception are notes that would need three accidentals, which are written with
/// another letter: the seventh of Cbdim7 is Ab, not Bbbb.
/// @param octave Octave of the root.
std::vector<Pitch> notes(const Chord& chord, int octave);

/// @brief Writes the symbol of a chord: `Am7`.
std::string to_string(const Chord& chord);

}  // namespace fuga::theory
