/// @file chord.cpp
/// @brief Implementation of the chords.

#include "fuga/theory/chord.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace fuga::theory {

namespace {

// Intervals, as {letter steps, semitones}.
constexpr Interval kRoot{0, 0};
constexpr Interval kMajor2{1, 2};
constexpr Interval kMinor3{2, 3};
constexpr Interval kMajor3{2, 4};
constexpr Interval kPerfect4{3, 5};
constexpr Interval kDiminished5{4, 6};
constexpr Interval kPerfect5{4, 7};
constexpr Interval kAugmented5{4, 8};
constexpr Interval kMajor6{5, 9};
constexpr Interval kDiminished7{6, 9};
constexpr Interval kMinor7{6, 10};
constexpr Interval kMajor7{6, 11};
constexpr Interval kMajor9{8, 14};

/// @brief A type of chord and the notes it has above any root.
struct ChordType {
    std::string_view name;
    std::vector<Interval> intervals;
};

/// @brief Every type of chord. To add one, add a row.
const std::vector<ChordType>& chord_types() {
    static const std::vector<ChordType> types{
        {"", {kRoot, kMajor3, kPerfect5}},
        {"m", {kRoot, kMinor3, kPerfect5}},
        {"dim", {kRoot, kMinor3, kDiminished5}},
        {"aug", {kRoot, kMajor3, kAugmented5}},
        {"sus2", {kRoot, kMajor2, kPerfect5}},
        {"sus4", {kRoot, kPerfect4, kPerfect5}},
        {"6", {kRoot, kMajor3, kPerfect5, kMajor6}},
        {"m6", {kRoot, kMinor3, kPerfect5, kMajor6}},
        {"7", {kRoot, kMajor3, kPerfect5, kMinor7}},
        {"maj7", {kRoot, kMajor3, kPerfect5, kMajor7}},
        {"m7", {kRoot, kMinor3, kPerfect5, kMinor7}},
        {"m7b5", {kRoot, kMinor3, kDiminished5, kMinor7}},
        {"dim7", {kRoot, kMinor3, kDiminished5, kDiminished7}},
        {"add9", {kRoot, kMajor3, kPerfect5, kMajor9}},
        {"9", {kRoot, kMajor3, kPerfect5, kMinor7, kMajor9}},
        {"maj9", {kRoot, kMajor3, kPerfect5, kMajor7, kMajor9}},
        {"m9", {kRoot, kMinor3, kPerfect5, kMinor7, kMajor9}},
    };
    return types;
}

/// @brief The note @p steps letters above C of the octave 0, altered to sound as @p midi.
Pitch spell(int steps, int midi) {
    Pitch p{static_cast<Letter>(steps % 7), 0, steps / 7};
    p.alter = midi - p.midi();
    return p;
}

/// @brief The note at an interval above @p root.
Pitch above(const Pitch& root, const Interval& interval) {
    const int steps = static_cast<int>(root.letter) + 7 * root.octave + interval.steps;
    const int midi = root.midi() + interval.semitones;
    const Pitch p = spell(steps, midi);
    if (std::abs(p.alter) <= 2) return p;
    return spell(p.alter < 0 ? steps - 1 : steps + 1, midi);  // three accidentals: next letter
}

/// @brief The same note in the octave where it sounds from @p lowest to the
///        eleven semitones above.
Pitch place(Pitch p, int lowest) {
    while (p.midi() < lowest) ++p.octave;
    while (p.midi() >= lowest + 12) --p.octave;
    return p;
}

}  // namespace

std::optional<Chord> parse_chord(std::string_view symbol) {
    if (symbol.empty()) return std::nullopt;
    const auto root = letter_from_char(symbol.front());
    if (!root) return std::nullopt;
    symbol.remove_prefix(1);

    // Up to two accidentals of the same kind. No type starts with '#' or 'b'.
    int alter = 0;
    if (!symbol.empty() && (symbol.front() == '#' || symbol.front() == 'b')) {
        const char accidental = symbol.front();
        while (!symbol.empty() && symbol.front() == accidental && std::abs(alter) < 2) {
            alter += accidental == '#' ? 1 : -1;
            symbol.remove_prefix(1);
        }
    }

    for (const ChordType& type : chord_types()) {
        if (type.name == symbol) {
            return Chord{*root, alter, std::string(type.name), type.intervals};
        }
    }
    return std::nullopt;
}

std::vector<Pitch> notes(const Chord& chord, int octave) {
    const Pitch root{chord.root, chord.alter, octave};
    std::vector<Pitch> result;
    for (const Interval& interval : chord.intervals) result.push_back(above(root, interval));
    return result;
}

std::vector<Pitch> voicing(const Chord& chord) {
    constexpr int kE2 = 40;
    constexpr int kG3 = 55;
    const std::vector<Pitch> all = notes(chord, 4);

    std::vector<Pitch> result{place(all.front(), kE2)};
    for (const Pitch& p : all) result.push_back(place(p, kG3));
    std::sort(result.begin() + 1, result.end(),
              [](const Pitch& a, const Pitch& b) { return a.midi() < b.midi(); });
    return result;
}

std::string to_string(const Chord& chord) {
    std::string text(1, to_char(chord.root));
    text.append(static_cast<std::size_t>(std::abs(chord.alter)), chord.alter > 0 ? '#' : 'b');
    return text + chord.type;
}

}  // namespace fuga::theory
