/// @file chord.cpp
/// @brief Implementation of the chords.

#include "fuga/theory/chord.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <tuple>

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

/// @brief True if both are written with the same letter and accidental, in any octave.
bool same_spelling(const Pitch& a, const Pitch& b) {
    return a.letter == b.letter && a.alter == b.alter;
}

/// @brief A candidate and what decides its place in the list.
struct Candidate {
    ChordMatch match;
    std::size_t misspelled = 0;  ///< Notes not written as the chord writes them.
    std::size_t type_index = 0;  ///< Position of its type in chord_types(): simpler first.

    [[nodiscard]] auto rank() const {
        return std::tuple(match.no_fifth, misspelled, match.bass.has_value(), type_index);
    }
};

/// @brief Reads a letter and up to two accidentals of the same kind from the start of
///        @p text, and removes them: `F#` of `F#m7`.
/// @return The note, in the octave 4, or std::nullopt if @p text does not start with a letter.
std::optional<Pitch> take_note_name(std::string_view& text) {
    if (text.empty()) return std::nullopt;
    const auto letter = letter_from_char(text.front());
    if (!letter) return std::nullopt;
    text.remove_prefix(1);

    // No type of chord starts with '#' or 'b', so they are accidentals.
    int alter = 0;
    if (!text.empty() && (text.front() == '#' || text.front() == 'b')) {
        const char accidental = text.front();
        while (!text.empty() && text.front() == accidental && std::abs(alter) < 2) {
            alter += accidental == '#' ? 1 : -1;
            text.remove_prefix(1);
        }
    }
    return Pitch{*letter, alter, 4};
}

}  // namespace

std::optional<Chord> parse_chord(std::string_view symbol) {
    // Another note in the bass, after a '/': only a note name, as `C/E` or `F/G`.
    std::optional<Pitch> bass;
    if (const std::size_t slash = symbol.find('/'); slash != std::string_view::npos) {
        std::string_view after = symbol.substr(slash + 1);
        bass = take_note_name(after);
        if (!bass || !after.empty()) return std::nullopt;
        symbol = symbol.substr(0, slash);
    }

    const auto root = take_note_name(symbol);
    if (!root) return std::nullopt;
    for (const ChordType& type : chord_types()) {
        if (type.name == symbol) {
            return Chord{root->letter, root->alter, std::string(type.name), type.intervals, bass};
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

    std::vector<Pitch> result{place(chord.bass ? *chord.bass : all.front(), kE2)};
    for (const Pitch& p : all) result.push_back(place(p, kG3));
    std::sort(result.begin() + 1, result.end(),
              [](const Pitch& a, const Pitch& b) { return a.midi() < b.midi(); });
    return result;
}

std::string to_string(const Chord& chord) {
    std::string text(1, to_char(chord.root));
    text.append(static_cast<std::size_t>(std::abs(chord.alter)), chord.alter > 0 ? '#' : 'b');
    text += chord.type;
    if (chord.bass) {
        text += '/';
        text += to_char(chord.bass->letter);
        text.append(static_cast<std::size_t>(std::abs(chord.bass->alter)),
                    chord.bass->alter > 0 ? '#' : 'b');
    }
    return text;
}

std::vector<ChordMatch> recognize_chords(const std::vector<Pitch>& played) {
    // What sounds: each pitch class once.
    std::array<bool, 12> sounds{};
    std::size_t different = 0;
    for (const Pitch& p : played) {
        bool& seen = sounds[static_cast<std::size_t>(pitch_class(p))];
        if (!seen) ++different;
        seen = true;
    }
    if (different < 3) return {};

    const Pitch& lowest =
        *std::min_element(played.begin(), played.end(),
                          [](const Pitch& a, const Pitch& b) { return a.midi() < b.midi(); });

    std::vector<Candidate> candidates;
    const std::vector<ChordType>& types = chord_types();
    for (const Pitch& root : played) {
        // A root written twice (C3 and C4) gives the same chords: try it once.
        const auto first = std::find_if(played.begin(), played.end(),
                                        [&](const Pitch& p) { return same_spelling(p, root); });
        if (&*first != &root) continue;

        for (std::size_t t = 0; t < types.size(); ++t) {
            const Chord chord{root.letter, root.alter, std::string(types[t].name),
                              types[t].intervals, std::nullopt};
            const std::vector<Pitch> tones = notes(chord, 4);

            std::array<bool, 12> in_chord{};
            for (const Pitch& tone : tones)
                in_chord[static_cast<std::size_t>(pitch_class(tone))] = true;
            bool extra = false;
            for (std::size_t pc = 0; pc < 12; ++pc) extra = extra || (sounds[pc] && !in_chord[pc]);
            if (extra) continue;  // a note that is not in this chord

            // Only a perfect fifth may be missing.
            bool no_fifth = false;
            bool other_missing = false;
            for (std::size_t i = 0; i < tones.size(); ++i) {
                if (sounds[static_cast<std::size_t>(pitch_class(tones[i]))]) continue;
                (chord.intervals[i].is_perfect_fifth() ? no_fifth : other_missing) = true;
            }
            if (other_missing) continue;

            std::size_t misspelled = 0;
            for (const Pitch& p : played) {
                const bool written_so =
                    std::any_of(tones.begin(), tones.end(),
                                [&](const Pitch& tone) { return same_spelling(p, tone); });
                misspelled += written_so ? 0 : 1;
            }

            ChordMatch match{chord, std::nullopt, no_fifth};
            if (pitch_class(lowest) != pitch_class(root)) match.bass = lowest;
            candidates.push_back({std::move(match), misspelled, t});
        }
    }

    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.rank() < b.rank(); });
    std::vector<ChordMatch> result;
    for (Candidate& c : candidates) result.push_back(std::move(c.match));
    return result;
}

std::string to_string(const ChordMatch& match) {
    std::string text = to_string(match.chord);
    if (match.bass) {
        text += '/';
        text += to_char(match.bass->letter);
        text.append(static_cast<std::size_t>(std::abs(match.bass->alter)),
                    match.bass->alter > 0 ? '#' : 'b');
    }
    return text;
}

}  // namespace fuga::theory
