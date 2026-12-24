/// @file test_chord.cpp
/// @brief Unit tests for the chords.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/theory/chord.hpp"

using fuga::theory::parse_chord;

namespace {

/// @brief The notes of a chord with its root in the octave 4: `C4 Eb4 G4`.
std::string spelled(std::string_view symbol) {
    const auto chord = parse_chord(symbol);
    if (!chord) return "unknown";
    std::string text;
    for (const auto& pitch : fuga::theory::notes(*chord, 4)) {
        text += (text.empty() ? "" : " ") + to_string(pitch);
    }
    return text;
}

}  // namespace

TEST(Chord, Triads) {
    EXPECT_EQ(spelled("C"), "C4 E4 G4");
    EXPECT_EQ(spelled("Cm"), "C4 Eb4 G4");
    EXPECT_EQ(spelled("Cdim"), "C4 Eb4 Gb4");
    EXPECT_EQ(spelled("Caug"), "C4 E4 G#4");
    EXPECT_EQ(spelled("Csus2"), "C4 D4 G4");
    EXPECT_EQ(spelled("Csus4"), "C4 F4 G4");
}

TEST(Chord, SixthsAndSevenths) {
    EXPECT_EQ(spelled("C6"), "C4 E4 G4 A4");
    EXPECT_EQ(spelled("Cm6"), "C4 Eb4 G4 A4");
    EXPECT_EQ(spelled("C7"), "C4 E4 G4 Bb4");
    EXPECT_EQ(spelled("Cmaj7"), "C4 E4 G4 B4");
    EXPECT_EQ(spelled("Cm7"), "C4 Eb4 G4 Bb4");
    EXPECT_EQ(spelled("Cm7b5"), "C4 Eb4 Gb4 Bb4");
    EXPECT_EQ(spelled("Cdim7"), "C4 Eb4 Gb4 Bbb4");
}

TEST(Chord, Ninths) {
    EXPECT_EQ(spelled("Cadd9"), "C4 E4 G4 D5");
    EXPECT_EQ(spelled("C9"), "C4 E4 G4 Bb4 D5");
    EXPECT_EQ(spelled("Cmaj9"), "C4 E4 G4 B4 D5");
    EXPECT_EQ(spelled("Cm9"), "C4 Eb4 G4 Bb4 D5");
}

TEST(Chord, AnyRoot) {
    EXPECT_EQ(spelled("Am7"), "A4 C5 E5 G5");
    EXPECT_EQ(spelled("F#m"), "F#4 A4 C#5");
    EXPECT_EQ(spelled("Bb7"), "Bb4 D5 F5 Ab5");
    EXPECT_EQ(spelled("B"), "B4 D#5 F#5");
    EXPECT_EQ(spelled("Bdim"), "B4 D5 F5");
    EXPECT_EQ(spelled("Bbb"), "Bbb4 Db5 Fb5");
}

TEST(Chord, NeverNeedsThreeAccidentals) {
    EXPECT_EQ(spelled("Cbdim7"), "Cb4 Ebb4 Gbb4 Ab4");  // Ab, not Bbbb
    EXPECT_EQ(spelled("B#aug"), "B#4 D##5 G#5");        // G#, not F###
}

TEST(Chord, UnknownSymbols) {
    for (const char* symbol :
         {"", "H", "c", "m7", "Cx", "CM7", "C 7", "C#b", "Cbbb", "C77", "Am7 "}) {
        EXPECT_FALSE(parse_chord(symbol).has_value()) << symbol;
    }
}

TEST(Chord, ToStringGivesTheSymbolBack) {
    for (const char* symbol : {"C", "Am7", "Bbmaj7", "F#m7b5", "Ebb", "G##dim7"}) {
        EXPECT_EQ(to_string(*parse_chord(symbol)), symbol);
    }
}

// --- Recognition: from notes to a chord ----------------------------------------

namespace {

/// @brief Reads notes written as in Fuga, separated by spaces: `C4 Eb4 G4`.
std::vector<fuga::theory::Pitch> pitches(std::string_view text) {
    std::vector<fuga::theory::Pitch> out;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find(' '), text.size());
        std::string_view word = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        fuga::theory::Pitch p;
        p.letter = *fuga::theory::letter_from_char(word.front());
        word.remove_prefix(1);
        for (; word.size() > 1; word.remove_prefix(1)) p.alter += word.front() == '#' ? 1 : -1;
        p.octave = word.front() - '0';
        out.push_back(p);
    }
    return out;
}

/// @brief Every chord the notes can be, most likely first: `C6, Am7/C`.
std::string recognized(std::string_view notes) {
    std::string out;
    for (const auto& match : fuga::theory::recognize_chords(pitches(notes))) {
        out += (out.empty() ? "" : ", ") + to_string(match);
    }
    return out;
}

/// @brief Only the most likely chord.
std::string best(std::string_view notes) {
    const auto matches = fuga::theory::recognize_chords(pitches(notes));
    return matches.empty() ? "none" : to_string(matches.front());
}

}  // namespace

TEST(Recognize, Triads) {
    EXPECT_EQ(best("C4 E4 G4"), "C");
    EXPECT_EQ(best("A3 C4 E4"), "Am");
    EXPECT_EQ(best("B3 D4 F4"), "Bdim");
    EXPECT_EQ(best("C4 E4 G#4"), "Caug");
}

TEST(Recognize, OctavesOrderAndDoublingsDoNotMatter) {
    EXPECT_EQ(recognized("C3 G3 E4 C5 G5"), "C");
    EXPECT_EQ(best("G4 C4 E4"), "C");  // C4 is the lowest, wherever it is written
}

TEST(Recognize, InversionsHaveTheirBass) {
    EXPECT_EQ(best("E3 G3 C4"), "C/E");
    EXPECT_EQ(best("G3 C4 E4"), "C/G");
    EXPECT_EQ(best("F3 G3 B3 D4"), "G7/F");
}

TEST(Recognize, SpellingFollowsTheNotes) {
    EXPECT_EQ(best("Db4 F4 Ab4"), "Db");
    EXPECT_EQ(best("C#4 E#4 G#4"), "C#");
}

TEST(Recognize, SeventhsAndNinths) {
    EXPECT_EQ(best("G3 B3 D4 F4"), "G7");
    EXPECT_EQ(best("C4 E4 G4 B4"), "Cmaj7");
    EXPECT_EQ(best("B3 D4 F4 A4"), "Bm7b5");
    EXPECT_EQ(best("C4 E4 G4 Bb4 D5"), "C9");
}

TEST(Recognize, OnlyTheFifthMayBeMissing) {
    const auto matches = fuga::theory::recognize_chords(pitches("C4 E4 Bb4"));
    ASSERT_FALSE(matches.empty());
    EXPECT_EQ(to_string(matches.front()), "C7");
    EXPECT_TRUE(matches.front().no_fifth);
    EXPECT_EQ(best("E3 C4 Bb4"), "C7/E");
    EXPECT_EQ(best("C4 E4 Bb4 D5"), "C9");
    EXPECT_FALSE(fuga::theory::recognize_chords(pitches("C4 E4 G4")).front().no_fifth);
}

TEST(Recognize, AmbiguousNotesListEveryChord) {
    // The same four notes: the one with its root in the bass comes first.
    EXPECT_EQ(recognized("C4 E4 G4 A4"), "C6, Am7/C");
    EXPECT_EQ(recognized("A3 C4 E4 G4"), "Am7, C6/A");
    EXPECT_EQ(recognized("C4 D4 G4"), "Csus2, Gsus4/C");
}

TEST(Recognize, SymmetricChordsFollowTheSpelling) {
    // An augmented chord or a diminished seventh sounds the same from any of its notes.
    EXPECT_EQ(best("C4 E4 G#4"), "Caug");
    EXPECT_EQ(best("E3 G#3 C4"), "Caug/E");  // C, not B#: E G# B# would be Eaug
    EXPECT_EQ(best("C4 Eb4 Gb4 Bbb4"), "Cdim7");
}

TEST(Recognize, NotAChord) {
    EXPECT_EQ(recognized("C4 G4"), "");          // two notes: major or minor?
    EXPECT_EQ(recognized("C4 C5 C3"), "");       // one note
    EXPECT_EQ(recognized("C4 E4 G4 F#4"), "");   // a note that fits no chord with the others
    EXPECT_EQ(recognized("C4 Db4 D4 Eb4"), "");  // a cluster
    EXPECT_EQ(recognized(""), "");
}

// --- Another note in the bass ------------------------------------------------------

TEST(Chord, AnotherNoteInTheBass) {
    const auto c = parse_chord("C/E");
    ASSERT_TRUE(c.has_value());
    EXPECT_EQ(c->type, "");
    ASSERT_TRUE(c->bass.has_value());
    EXPECT_EQ(c->bass->letter, fuga::theory::Letter::E);
    EXPECT_EQ(spelled("C/E"), "C4 E4 G4");  // the notes of the chord do not change
    for (const char* symbol : {"C/E", "F/G", "F#m7/C#", "Bb/D", "Ab/Gb"}) {
        EXPECT_EQ(to_string(*parse_chord(symbol)), symbol);
    }
}

TEST(Chord, TheBassIsANoteName) {
    for (const char* symbol : {"C/", "C/Em", "C/H", "C/E7", "/E", "C/E/G"}) {
        EXPECT_FALSE(parse_chord(symbol).has_value()) << symbol;
    }
}

TEST(Chord, TheBassIsTheLowestNoteOfTheVoicing) {
    const auto midi = [](const char* symbol) {
        std::vector<int> out;
        for (const auto& p : fuga::theory::voicing(*parse_chord(symbol))) out.push_back(p.midi());
        return out;
    };
    EXPECT_EQ(midi("C/E"), (std::vector<int>{40, 55, 60, 64}));  // E2, then G3 C4 E4
    EXPECT_EQ(midi("F/G"), (std::vector<int>{43, 57, 60, 65}));  // G2: not a note of F
}
