/// @file test_chord.cpp
/// @brief Unit tests for the chords.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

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
