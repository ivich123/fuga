/// @file harmony.hpp
/// @brief Keys, and what a chord does in one: roman numerals.
///
/// A roman numeral names a chord by the degree of the scale it stands on, so the
/// same progression has the same numerals in any key: C G Am F in C major and
/// G D Em C in G major are both I V vi IV.

#pragma once

#include <cstdint>
#include <string>

#include "fuga/theory/chord.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::theory {

/// @brief The scale a key is built on.
enum class Mode : std::uint8_t {
    Major,       ///< C D E F G A B
    Minor,       ///< C D Eb F G Ab Bb, and its raised seventh, B, for the dominant
    Dorian,      ///< C D Eb F G A Bb
    Phrygian,    ///< C Db Eb F G Ab Bb
    Lydian,      ///< C D E F# G A B
    Mixolydian,  ///< C D E F G A Bb
    Locrian,     ///< C Db Eb F Gb Ab Bb
};

/// @brief A key: `A minor`, `D dorian`.
struct Key {
    Letter tonic = Letter::C;  ///< Letter of the tonic.
    int alter = 0;             ///< Accidental of the tonic: -1 in Bb major.
    Mode mode = Mode::Major;   ///< Its scale.
};

/// @brief What a chord does in a key, as a roman numeral.
///
/// - The degree its root stands on, upper case for a major chord and lower case for a
///   minor one: in C major, `F` is `IV` and `Dm` is `ii`. `°` is diminished, `ø` half
///   diminished and `+` augmented: `Bdim` is `vii°`, `Bm7b5` is `viiø7`.
/// - Sevenths and other notes follow, as in the chord: `G7` is `V7`, `Cmaj7` is `Imaj7`.
/// - A dominant that does not belong to the key, but leads a fifth down to a chord that
///   does, is a secondary dominant: in C major, `E7` is `V7/vi` and `D7` is `V7/V`.
/// - A root outside the scale shows its accidental: in C major, `Bb` is `bVII`. A chord
///   borrowed from the other mode keeps its own case: `Fm` in C major is `iv`.
/// - In a minor key, the raised seventh belongs to the key: in A minor, `E7` is `V7` and
///   `G#dim` is `vii°`.
/// - Another note in the bass follows as its degree in the scale: in C major, `C/E` is
///   `I/3`, `G/B` is `V/7` and `F/G` is `IV/5`.
std::string roman_numeral(const Chord& chord, const Key& key);

/// @brief Writes a key as in Fuga: `A minor`, `Bb major`, `D dorian`.
std::string to_string(const Key& key);

}  // namespace fuga::theory
