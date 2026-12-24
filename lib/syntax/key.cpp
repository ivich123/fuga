/// @file key.cpp
/// @brief Implementation of the keys and the transposition.

#include "fuga/syntax/key.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace fuga {

namespace {

/// @brief The letters by fifths, which is the order sharps appear in: F# first, then C#...
constexpr std::string_view kByFifths = "FCGDAEB";

/// @brief The letters in the order of the scale. Octaves start at C.
constexpr std::string_view kByScale = "CDEFGAB";

/// @brief Sharps (positive) or flats (negative) of any key, even those that would
///        need more than seven.
int fifths_of(const ast::KeySig& key) {
    int fifths = static_cast<int>(kByFifths.find(key.tonic.letter)) - 1;  // C major has none
    fifths += 7 * key.tonic.alter;  // each sharp/flat on the tonic moves 7 fifths
    // A mode has the notes of a major key: A minor those of C major, D dorian too.
    switch (key.mode) {
        case ast::Mode::Major:
            break;
        case ast::Mode::Minor:
            fifths -= 3;
            break;
        case ast::Mode::Dorian:
            fifths -= 2;
            break;
        case ast::Mode::Phrygian:
            fifths -= 4;
            break;
        case ast::Mode::Lydian:
            fifths += 1;
            break;
        case ast::Mode::Mixolydian:
            fifths -= 1;
            break;
        case ast::Mode::Locrian:
            fifths -= 5;
            break;
    }
    return fifths;
}

/// @brief Division rounding down, also for negative numbers: -1 / 7 is -1.
int floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

}  // namespace

std::optional<int> key_signature_fifths(const ast::KeySig& key) {
    const int fifths = fifths_of(key);
    if (fifths < -7 || fifths > 7) return std::nullopt;
    return fifths;
}

int key_alteration(const ast::KeySig& key, char letter) {
    // The n-th letter by fifths gets its first sharp when the key has n + 1.
    const int position = static_cast<int>(kByFifths.find(letter));
    return floor_div(fifths_of(key) + 6 - position, 7);
}

bool transpose(ast::Pitch& pitch, int steps, const ast::KeySig& key) {
    // Number the letters: C0 is 0, D0 is 1, ..., C1 is 7.
    const int from = static_cast<int>(kByScale.find(pitch.pc.letter)) + 7 * pitch.octave;
    const int to = from + steps;
    if (to < 0 || to >= 70) return false;

    const char letter = kByScale[static_cast<std::size_t>(to % 7)];
    const int alter =
        key_alteration(key, letter) + (pitch.pc.alter - key_alteration(key, pitch.pc.letter));
    if (alter < -2 || alter > 2) return false;

    pitch.pc.letter = letter;
    pitch.pc.alter = static_cast<std::int8_t>(alter);
    pitch.octave = static_cast<std::int8_t>(to / 7);
    return true;
}

bool transpose_exactly(ast::Pitch& pitch, int steps, int semitones) {
    // Semitones above C of each natural letter, in the order of kByScale.
    static constexpr std::array<int, 7> kNatural{0, 2, 4, 5, 7, 9, 11};
    const auto index = static_cast<int>(kByScale.find(pitch.pc.letter));
    const int from = index + 7 * pitch.octave;
    const int to = from + steps;
    if (to < 0 || to >= 70) return false;

    const int sounding =
        kNatural[static_cast<std::size_t>(index)] + 12 * pitch.octave + pitch.pc.alter + semitones;
    const int natural = kNatural[static_cast<std::size_t>(to % 7)] + 12 * (to / 7);
    const int alter = sounding - natural;
    if (alter < -2 || alter > 2) return false;

    pitch.pc.letter = kByScale[static_cast<std::size_t>(to % 7)];
    pitch.pc.alter = static_cast<std::int8_t>(alter);
    pitch.octave = static_cast<std::int8_t>(to / 7);
    return true;
}

}  // namespace fuga
