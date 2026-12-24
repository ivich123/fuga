/// @file chord.hpp
/// @brief Chords: from a symbol such as `Am7` to its notes, and from notes back to a chord.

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
    std::optional<Pitch>
        bass;  ///< Another note in the bass: the E of `C/E`. Its octave is not used.
};

/// @brief Reads a chord symbol, such as `C`, `Am7`, `Bbmaj7`, `F#m7b5`, or `C/E` with
///        another note in the bass (a note of the chord or not: `F/G`).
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

/// @brief The notes of a chord placed to be played: the root in the bass, or the note
///        written after the `/`, and the whole chord around middle C.
///
/// Every note has one place between G3 and F#4, whatever the chord. So notes
/// that two chords share do not move, and the others move as little as possible.
/// @return The bass, from E2 to D#3, and then the other notes from low to high.
std::vector<Pitch> voicing(const Chord& chord);

/// @brief Writes the symbol of a chord: `Am7`, `C/E`.
std::string to_string(const Chord& chord);

/// @brief A chord that some notes can be.
struct ChordMatch {
    Chord chord;                ///< Its root and type.
    std::optional<Pitch> bass;  ///< The lowest note, if it is not the root: the E of `C/E`.
    bool no_fifth = false;      ///< Its perfect fifth is not played: C E Bb is a C7 without it.
};

/// @brief The chords that some notes can be, the most likely first.
///
/// Every note must belong to the chord, in any octave and as often as it likes. Only a
/// perfect fifth may be missing, as players often leave it out. Notes are compared by
/// how they sound, so the order is decided by, in turn:
/// - no missing fifth;
/// - the notes spelled as the chord spells them: E G# C is Caug/E before Eaug, which is
///   spelled E G# B#, since how a note is written says what it is;
/// - the root in the bass: C E G A is C6 before Am7/C;
/// - the simpler type of chord.
///
/// @return An empty list if the notes are not a chord Fuga knows, or are fewer than three
///         different ones: C and G alone could be major or minor.
std::vector<ChordMatch> recognize_chords(const std::vector<Pitch>& notes);

/// @brief Writes a match as a chord symbol, with its bass if it is not the root: `C/E`.
std::string to_string(const ChordMatch& match);

}  // namespace fuga::theory
