/// @file test_harmony.cpp
/// @brief Unit tests for keys and roman numerals.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "fuga/theory/harmony.hpp"

using fuga::theory::Key;
using fuga::theory::Letter;
using fuga::theory::Mode;

namespace {

constexpr Key kCMajor{Letter::C, 0, Mode::Major};
constexpr Key kAMinor{Letter::A, 0, Mode::Minor};
constexpr Key kEMinor{Letter::E, 0, Mode::Minor};
constexpr Key kBbMajor{Letter::B, -1, Mode::Major};
constexpr Key kDDorian{Letter::D, 0, Mode::Dorian};
constexpr Key kGMixolydian{Letter::G, 0, Mode::Mixolydian};
constexpr Key kFLydian{Letter::F, 0, Mode::Lydian};
constexpr Key kEPhrygian{Letter::E, 0, Mode::Phrygian};

/// @brief The roman numeral of the chord @p symbol in @p key.
std::string roman(std::string_view symbol, const Key& key) {
    return fuga::theory::roman_numeral(*fuga::theory::parse_chord(symbol), key);
}

}  // namespace

TEST(Roman, TheChordsOfAMajorKey) {
    EXPECT_EQ(roman("C", kCMajor), "I");
    EXPECT_EQ(roman("Dm", kCMajor), "ii");
    EXPECT_EQ(roman("Em", kCMajor), "iii");
    EXPECT_EQ(roman("F", kCMajor), "IV");
    EXPECT_EQ(roman("G", kCMajor), "V");
    EXPECT_EQ(roman("Am", kCMajor), "vi");
    EXPECT_EQ(roman("Bdim", kCMajor), "vii°");
}

TEST(Roman, SeventhsAndOtherNotesFollowTheNumeral) {
    EXPECT_EQ(roman("G7", kCMajor), "V7");
    EXPECT_EQ(roman("Cmaj7", kCMajor), "Imaj7");
    EXPECT_EQ(roman("Dm7", kCMajor), "ii7");
    EXPECT_EQ(roman("Bm7b5", kCMajor), "viiø7");
    EXPECT_EQ(roman("Fmaj9", kCMajor), "IVmaj9");
    EXPECT_EQ(roman("Csus4", kCMajor), "Isus4");
    EXPECT_EQ(roman("Am9", kCMajor), "vi9");
}

TEST(Roman, TheSameProgressionInAnyKey) {
    // I V vi IV, in Bb major as in C major.
    EXPECT_EQ(roman("Bb", kBbMajor), "I");
    EXPECT_EQ(roman("F", kBbMajor), "V");
    EXPECT_EQ(roman("Gm", kBbMajor), "vi");
    EXPECT_EQ(roman("Eb", kBbMajor), "IV");
}

TEST(Roman, SecondaryDominants) {
    EXPECT_EQ(roman("E7", kCMajor), "V7/vi");
    EXPECT_EQ(roman("D7", kCMajor), "V7/V");
    EXPECT_EQ(roman("A7", kCMajor), "V7/ii");
    EXPECT_EQ(roman("C7", kCMajor), "V7/IV");  // C7 has a Bb: it leads to F
    EXPECT_EQ(roman("D", kCMajor), "V/V");     // without a seventh too
    EXPECT_EQ(roman("B7", kCMajor), "V7/iii");
}

TEST(Roman, ChordsFromOutsideTheKey) {
    EXPECT_EQ(roman("Bb", kCMajor), "bVII");
    EXPECT_EQ(roman("Ab", kCMajor), "bVI");
    EXPECT_EQ(roman("Eb", kCMajor), "bIII");
    EXPECT_EQ(roman("Fm", kCMajor), "iv");  // borrowed from C minor
    EXPECT_EQ(roman("Caug", kCMajor), "I+");
}

TEST(Roman, TheChordsOfAMinorKey) {
    EXPECT_EQ(roman("Am", kAMinor), "i");
    EXPECT_EQ(roman("Bdim", kAMinor), "ii°");
    EXPECT_EQ(roman("C", kAMinor), "III");
    EXPECT_EQ(roman("Dm", kAMinor), "iv");
    EXPECT_EQ(roman("Em", kAMinor), "v");
    EXPECT_EQ(roman("F", kAMinor), "VI");
    EXPECT_EQ(roman("G", kAMinor), "VII");
}

TEST(Roman, TheRaisedSeventhBelongsToAMinorKey) {
    EXPECT_EQ(roman("E", kAMinor), "V");
    EXPECT_EQ(roman("E7", kAMinor), "V7");
    EXPECT_EQ(roman("G#dim", kAMinor), "vii°");
    EXPECT_EQ(roman("G#dim7", kAMinor), "vii°7");
    EXPECT_EQ(roman("B7", kEMinor), "V7");
}

TEST(Roman, TheExamplesShareTheirHarmony) {
    // Rain on Glass (A minor) and Night Bus (E minor): the same i VI III VII.
    EXPECT_EQ(roman("Am", kAMinor) + " " + roman("F", kAMinor) + " " + roman("C", kAMinor) + " " +
                  roman("G", kAMinor),
              "i VI III VII");
    EXPECT_EQ(roman("Em", kEMinor) + " " + roman("C", kEMinor) + " " + roman("G", kEMinor) + " " +
                  roman("D", kEMinor),
              "i VI III VII");
}

TEST(Key, IsWrittenAsInFuga) {
    EXPECT_EQ(to_string(kAMinor), "A minor");
    EXPECT_EQ(to_string(kBbMajor), "Bb major");
}

TEST(Roman, InTheChurchModes) {
    // The chord that gives each mode its colour belongs to it, with no accidental.
    EXPECT_EQ(roman("Dm", kDDorian), "i");
    EXPECT_EQ(roman("G", kDDorian), "IV");  // the major IV of dorian
    EXPECT_EQ(roman("Am", kDDorian), "v");
    EXPECT_EQ(roman("F", kGMixolydian), "VII");  // the bVII of major, at home in mixolydian
    EXPECT_EQ(roman("Dm", kGMixolydian), "v");
    EXPECT_EQ(roman("G", kFLydian), "II");    // the major II of lydian
    EXPECT_EQ(roman("F", kEPhrygian), "II");  // the major II a semitone up, of phrygian
    EXPECT_EQ(roman("E", kDDorian), "V/v");   // outside dorian, it leads to Am, a minor v
}

TEST(Key, ModesAreWrittenAsInFuga) {
    EXPECT_EQ(to_string(kDDorian), "D dorian");
    EXPECT_EQ(to_string(kGMixolydian), "G mixolydian");
}

TEST(Roman, TheBassFollowsAsItsDegree) {
    EXPECT_EQ(roman("C/E", kCMajor), "I/3");
    EXPECT_EQ(roman("C/G", kCMajor), "I/5");
    EXPECT_EQ(roman("G/B", kCMajor), "V/7");
    EXPECT_EQ(roman("F/G", kCMajor), "IV/5");  // a bass from outside the chord
    EXPECT_EQ(roman("G7/F", kCMajor), "V7/4");
    EXPECT_EQ(roman("C/Bb", kCMajor), "I/b7");  // a bass from outside the key
    EXPECT_EQ(roman("Am/G", kAMinor), "i/7");
}
