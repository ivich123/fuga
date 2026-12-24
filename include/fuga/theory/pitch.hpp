/// @file pitch.hpp
/// @brief Spelled pitches and their MIDI numbers.
///
/// A pitch keeps its spelling (letter + accidental) and not just its sound:
/// C#4 and Db4 sound the same (MIDI 61) but are different notes for harmony.
/// The spelling is needed later to name intervals correctly.

#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace fuga::theory {

/// @brief The seven note letters, in scale order starting from C
enum class Letter : std::uint8_t { C, D, E, F, G, A, B };

/// @brief Converts `'A'`..`'G'` to a Letter.
/// @return The letter, or std::nullopt for any other character.
std::optional<Letter> letter_from_char(char c);

/// @brief Converts a Letter back to `'A'`..`'G'`.
char to_char(Letter letter);

/// @brief Semitones from C to the natural note: C=0, D=2, E=4, F=5, G=7, A=9, B=11.
int natural_semitone(Letter letter);

/// @brief A note with spelling and octave, such as Bb3 or F##5.
struct Pitch {
    Letter letter = Letter::C;  ///< Note letter.
    int alter = 0;              ///< Accidental in semitones: -2 (bb) to +2 (##).
    int octave = 4;             ///< Scientific octave: C4 is middle C.

    /// @brief MIDI note number: C4 = 60, A4 = 69.
    ///
    /// Computed as 12 * (octave + 1) + natural_semitone(letter) + alter.
    /// Note that B#3 is 60 (same as C4) and Cb4 is 59 (same as B3).
    [[nodiscard]] int midi() const;

    /// @brief Same letter, accidental and octave.
    friend bool operator==(const Pitch&, const Pitch&) = default;
};

/// @brief Which of the twelve notes of the octave a pitch sounds as: C is 0, C# and Db are
///        1, B is 11. B#3 is 0, like C4.
int pitch_class(const Pitch& pitch);

/// @brief Writes a pitch in Fuga syntax: `C4`, `Bb3`, `F##5`.
std::string to_string(const Pitch& pitch);

}  // namespace fuga::theory