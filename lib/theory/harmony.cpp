/// @file harmony.cpp
/// @brief Implementation of keys and roman numerals.

#include "fuga/theory/harmony.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace fuga::theory {

namespace {

/// @brief Semitones from the tonic to each degree of the scale of @p mode.
const std::array<int, 7>& scale_of(Mode mode) {
    // In the order of the enum: each mode is the major scale started on another degree.
    static constexpr std::array<std::array<int, 7>, 7> kScales{{
        {0, 2, 4, 5, 7, 9, 11},  // major
        {0, 2, 3, 5, 7, 8, 10},  // minor
        {0, 2, 3, 5, 7, 9, 10},  // dorian
        {0, 1, 3, 5, 7, 8, 10},  // phrygian
        {0, 2, 4, 6, 7, 9, 11},  // lydian
        {0, 2, 4, 5, 7, 9, 10},  // mixolydian
        {0, 1, 3, 5, 6, 8, 10},  // locrian
    }};
    return kScales[static_cast<std::size_t>(mode)];
}

/// @brief The names of the modes, in the order of the enum.
constexpr std::array<std::string_view, 7> kModeNames{"major",  "minor",      "dorian", "phrygian",
                                                     "lydian", "mixolydian", "locrian"};

/// @brief How a type of chord is written after the numeral, and in which case.
struct Notation {
    bool upper;              ///< Upper case: a major third, or no third at all.
    std::string_view after;  ///< What follows the numeral.
};

/// @brief The notation of each type of chord (see chord.hpp).
Notation notation_of(std::string_view type) {
    struct Row {
        std::string_view type;
        Notation notation;
    };
    static constexpr std::array<Row, 17> kRows{{
        {"", {true, ""}},
        {"m", {false, ""}},
        {"dim", {false, "°"}},
        {"aug", {true, "+"}},
        {"sus2", {true, "sus2"}},
        {"sus4", {true, "sus4"}},
        {"6", {true, "6"}},
        {"m6", {false, "6"}},
        {"7", {true, "7"}},
        {"maj7", {true, "maj7"}},
        {"m7", {false, "7"}},
        {"m7b5", {false, "ø7"}},
        {"dim7", {false, "°7"}},
        {"add9", {true, "add9"}},
        {"9", {true, "9"}},
        {"maj9", {true, "maj9"}},
        {"m9", {false, "9"}},
    }};
    for (const Row& row : kRows) {
        if (row.type == type) return row.notation;
    }
    return {true, type};  // a type added later: written as it is
}

/// @brief `I` to `VII`, or `i` to `vii`.
std::string numeral(int degree, bool upper) {
    static constexpr std::array<std::string_view, 7> kUpper{"I", "II", "III", "IV",
                                                            "V", "VI", "VII"};
    std::string text(kUpper[static_cast<std::size_t>(degree)]);
    if (!upper) {
        for (char& c : text) c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

/// @brief A key worked out once: its tonic and the pitch classes of its scale.
struct Scale {
    explicit Scale(const Key& key)
        : key(key), tonic(pitch_class(Pitch{key.tonic, key.alter, 4})), steps(scale_of(key.mode)) {
        for (const int s : steps) in_key[static_cast<std::size_t>((tonic + s) % 12)] = true;
        if (key.mode == Mode::Minor) in_key[static_cast<std::size_t>((tonic + 11) % 12)] = true;
    }

    /// @brief The degree (0 for the tonic) a letter stands on in this key.
    [[nodiscard]] int degree_of(Letter letter) const {
        return (static_cast<int>(letter) - static_cast<int>(key.tonic) + 7) % 7;
    }

    /// @brief How many semitones @p pitch is above or below the scale note of its degree.
    [[nodiscard]] int alteration(const Pitch& pitch) const {
        const int degree = degree_of(pitch.letter);
        int diff = (pitch_class(pitch) - tonic + 12) % 12 - steps[static_cast<std::size_t>(degree)];
        if (diff > 6) diff -= 12;
        if (diff < -6) diff += 12;
        // In minor the raised seventh, the leading tone, belongs to the key.
        if (key.mode == Mode::Minor && degree == 6 && diff == 1) diff = 0;
        return diff;
    }

    /// @brief True if every note of @p chord belongs to the key.
    [[nodiscard]] bool contains(const Chord& chord) const {
        for (const Pitch& p : notes(chord, 4)) {
            if (!in_key[static_cast<std::size_t>(pitch_class(p))]) return false;
        }
        return true;
    }

    /// @brief True if the triad of the scale on @p degree has a major third: IV in major.
    [[nodiscard]] bool triad_is_major(int degree) const {
        return above_tonic(degree + 2) - above_tonic(degree) == 4;
    }

    /// @brief True if the triad of the scale on @p degree has a diminished fifth: vii° in major.
    [[nodiscard]] bool triad_is_diminished(int degree) const {
        return above_tonic(degree + 4) - above_tonic(degree) == 6;
    }

    /// @brief Semitones from the tonic to @p degree, which may go past the octave.
    [[nodiscard]] int above_tonic(int degree) const {
        return steps[static_cast<std::size_t>(degree % 7)] + degree / 7 * 12;
    }

    Key key;
    int tonic;
    const std::array<int, 7>& steps;
    std::array<bool, 12> in_key{};
};

}  // namespace

namespace {

/// @brief `/3`: the degree of the bass of @p chord in the scale, with its accidental, or
///        nothing if the root is in the bass.
std::string bass_degree(const Chord& chord, const Scale& scale) {
    if (!chord.bass) return "";
    const int alteration = scale.alteration(*chord.bass);
    return "/" +
           std::string(static_cast<std::size_t>(std::abs(alteration)), alteration < 0 ? 'b' : '#') +
           std::to_string(scale.degree_of(chord.bass->letter) + 1);
}

}  // namespace

std::string roman_numeral(const Chord& chord, const Key& key) {
    const Scale scale(key);
    const Pitch root{chord.root, chord.alter, 4};
    const int degree = scale.degree_of(root.letter);
    const Notation notation = notation_of(chord.type);

    // A dominant from outside the key that leads a fifth down to one of its chords.
    const bool dominant_type = chord.type.empty() || chord.type == "7" || chord.type == "9";
    if (dominant_type && !scale.contains(chord)) {
        const int target = (degree + 3) % 7;  // a fifth below is a fourth above
        const bool target_in_scale =
            (pitch_class(root) + 5) % 12 == (scale.tonic + scale.above_tonic(target)) % 12;
        // V of I is just V, and a diminished chord has no dominant of its own.
        if (target != 0 && target_in_scale && !scale.triad_is_diminished(target)) {
            return "V" + std::string(notation.after) + "/" +
                   numeral(target, scale.triad_is_major(target)) + bass_degree(chord, scale);
        }
    }

    const int alteration = scale.alteration(root);
    const std::string accidental(static_cast<std::size_t>(std::abs(alteration)),
                                 alteration < 0 ? 'b' : '#');
    return accidental + numeral(degree, notation.upper) + std::string(notation.after) +
           bass_degree(chord, scale);
}

std::string to_string(const Key& key) {
    std::string text(1, to_char(key.tonic));
    text.append(static_cast<std::size_t>(std::abs(key.alter)), key.alter > 0 ? '#' : 'b');
    return text + " " + std::string(kModeNames[static_cast<std::size_t>(key.mode)]);
}

}  // namespace fuga::theory
