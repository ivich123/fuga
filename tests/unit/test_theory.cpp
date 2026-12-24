/// @file test_theory.cpp
/// @brief Unit tests for the music theory library.

#include <gtest/gtest.h>

#include "fuga/theory/duration.hpp"
#include "fuga/theory/interval.hpp"
#include "fuga/theory/pitch.hpp"
#include "fuga/theory/rational.hpp"

using fuga::theory::Letter;
using fuga::theory::Pitch;
using fuga::theory::Rational;

// --- Rational -------------------------------------------------------------------

TEST(Rational, ReducesToLowestTerms) {
    const Rational r{2, 8};
    EXPECT_EQ(r.num(), 1);
    EXPECT_EQ(r.den(), 4);
}

TEST(Rational, DenominatorIsAlwaysPositive) {
    const Rational r{1, -4};
    EXPECT_EQ(r.num(), -1);
    EXPECT_EQ(r.den(), 4);
}

TEST(Rational, ZeroIsZeroOverOne) {
    const Rational r{0, 7};
    EXPECT_EQ(r.num(), 0);
    EXPECT_EQ(r.den(), 1);
    EXPECT_EQ(r, Rational());
}

TEST(Rational, Arithmetic) {
    EXPECT_EQ(Rational(1, 4) + Rational(1, 8), Rational(3, 8));
    EXPECT_EQ(Rational(1, 2) - Rational(3, 4), Rational(-1, 4));
    EXPECT_EQ(Rational(2, 3) * Rational(3, 4), Rational(1, 2));
    EXPECT_EQ(Rational(1, 2) / Rational(1, 4), Rational(2));
}

TEST(Rational, TripletsAddUpExactly) {
    // Three triplet eighths (1/12 each) are exactly one quarter.
    // With double this would be 0.083333... * 3, not exactly 0.25.
    Rational total;
    for (int i = 0; i < 3; ++i) total += Rational(1, 12);
    EXPECT_EQ(total, Rational(1, 4));
}

TEST(Rational, Ordering) {
    EXPECT_LT(Rational(1, 3), Rational(1, 2));
    EXPECT_GT(Rational(3, 4), Rational(2, 3));
    EXPECT_LT(Rational(-1, 2), Rational(0));
    EXPECT_EQ(Rational(2, 4), Rational(1, 2));
}

TEST(Rational, ToString) {
    EXPECT_EQ(to_string(Rational(3, 8)), "3/8");
    EXPECT_EQ(to_string(Rational(4, 2)), "2");
    EXPECT_EQ(to_string(Rational(-1, 4)), "-1/4");
}

// --- Durations ------------------------------------------------------------------------

TEST(Duration, NoteValues) {
    using fuga::theory::note_value;
    EXPECT_EQ(note_value(1, false, false), Rational(1));
    EXPECT_EQ(note_value(4, false, false), Rational(1, 4));
    EXPECT_EQ(note_value(4, true, false), Rational(3, 8));  // dotted quarter
    EXPECT_EQ(note_value(2, true, false), Rational(3, 4));  // dotted half
    EXPECT_EQ(note_value(32, false, false), Rational(1, 32));
    EXPECT_EQ(note_value(8, false, true), Rational(1, 12));
}

TEST(Duration, BarLengths) {
    using fuga::theory::bar_length;
    EXPECT_EQ(bar_length(4, 4), Rational(1));
    EXPECT_EQ(bar_length(3, 4), Rational(3, 4));
    EXPECT_EQ(bar_length(6, 8), Rational(3, 4));  // same length as 3/4
    EXPECT_EQ(bar_length(2, 2), Rational(1));
}

// --- Pitch -------------------------------------------------------------------------------

TEST(Pitch, LetterConversions) {
    EXPECT_EQ(fuga::theory::letter_from_char('A'), Letter::A);
    EXPECT_EQ(fuga::theory::letter_from_char('H'), std::nullopt);
    EXPECT_EQ(fuga::theory::to_char(Letter::F), 'F');
}

TEST(Pitch, MidiReferencePoints) {
    EXPECT_EQ((Pitch{Letter::C, 0, 4}.midi()), 60);  // middle C
    EXPECT_EQ((Pitch{Letter::A, 0, 4}.midi()), 69);  // A 440
    EXPECT_EQ((Pitch{Letter::C, 0, -1}.midi()), 0);  // lowest MIDI note
    EXPECT_EQ((Pitch{Letter::E, 0, 2}.midi()), 40);  // low E of a bass
}

TEST(Pitch, Accidentals) {
    EXPECT_EQ((Pitch{Letter::B, -1, 3}.midi()), 58);  // Bb3
    EXPECT_EQ((Pitch{Letter::F, 1, 4}.midi()), 66);   // F#4
    EXPECT_EQ((Pitch{Letter::D, -2, 4}.midi()), 60);  // Dbb4 sounds like C4
}

TEST(Pitch, AccidentalsCrossTheOctaveLine) {
    // B#3 sounds like C4 and Cb4 like B3, although the octave number differs.
    EXPECT_EQ((Pitch{Letter::B, 1, 3}.midi()), 60);
    EXPECT_EQ((Pitch{Letter::C, -1, 4}.midi()), 59);
}

TEST(Pitch, EnharmonicsSoundTheSameButAreDifferent) {
    const Pitch c_sharp{Letter::C, 1, 4};
    const Pitch d_flat{Letter::D, -1, 4};
    EXPECT_EQ(c_sharp.midi(), d_flat.midi());
    EXPECT_NE(c_sharp, d_flat);
}

TEST(Pitch, ToString) {
    EXPECT_EQ(to_string(Pitch{Letter::C, 0, 4}), "C4");
    EXPECT_EQ(to_string(Pitch{Letter::B, -1, 3}), "Bb3");
    EXPECT_EQ(to_string(Pitch{Letter::F, 2, 5}), "F##5");
}

// --- Intervals -------------------------------------------------------------------------------

namespace {
using fuga::theory::interval_between;
constexpr Pitch P(Letter l, int alter, int octave) { return Pitch{l, alter, octave}; }
}  // namespace

TEST(Interval, DiatonicIndex) {
    EXPECT_EQ(fuga::theory::diatonic_index(P(Letter::C, 0, 0)), 0);
    EXPECT_EQ(fuga::theory::diatonic_index(P(Letter::C, 0, 4)), 28);
    EXPECT_EQ(fuga::theory::diatonic_index(P(Letter::B, 0, 3)), 27);
    EXPECT_EQ(fuga::theory::diatonic_index(P(Letter::B, 1, 3)), 27);  // accidentals don't move it
}

TEST(Interval, PerfectFifth) {
    const auto i = interval_between(P(Letter::C, 0, 4), P(Letter::G, 0, 4));
    EXPECT_EQ(i.steps, 4);
    EXPECT_EQ(i.semitones, 7);
    EXPECT_TRUE(i.is_perfect_fifth());
    EXPECT_FALSE(i.is_perfect_octave());
}

TEST(Interval, OrderDoesNotMatter) {
    EXPECT_EQ(interval_between(P(Letter::G, 0, 4), P(Letter::C, 0, 4)),
              interval_between(P(Letter::C, 0, 4), P(Letter::G, 0, 4)));
}

TEST(Interval, CompoundFifth) {
    // C3 to G4 is a twelfth: an octave plus a fifth.
    const auto i = interval_between(P(Letter::C, 0, 3), P(Letter::G, 0, 4));
    EXPECT_EQ(i.steps, 11);
    EXPECT_EQ(i.semitones, 19);
    EXPECT_TRUE(i.is_perfect_fifth());
}

TEST(Interval, SpellingMatters) {
    // C4-Abb4 is 7 semitones like a fifth, but it is a diminished sixth.
    EXPECT_FALSE(interval_between(P(Letter::C, 0, 4), P(Letter::A, -2, 4)).is_perfect_fifth());
    // B3-F4 spans a fifth of letters, but it is diminished (6 semitones).
    EXPECT_FALSE(interval_between(P(Letter::B, 0, 3), P(Letter::F, 0, 4)).is_perfect_fifth());
}

TEST(Interval, OctavesAndUnisons) {
    EXPECT_TRUE(interval_between(P(Letter::C, 0, 4), P(Letter::C, 0, 4)).is_perfect_octave());
    EXPECT_TRUE(interval_between(P(Letter::C, 0, 4), P(Letter::C, 0, 5)).is_perfect_octave());
    EXPECT_TRUE(interval_between(P(Letter::C, 0, 3), P(Letter::C, 0, 5)).is_perfect_octave());
    // B#3 and C4 sound the same, but they are a diminished second, not a unison.
    EXPECT_FALSE(interval_between(P(Letter::B, 1, 3), P(Letter::C, 0, 4)).is_perfect_octave());
}
TEST(Pitch, PitchClassIsHowItSounds) {
    using fuga::theory::Letter;
    using fuga::theory::Pitch;
    EXPECT_EQ(fuga::theory::pitch_class(Pitch{Letter::C, 0, 4}), 0);
    EXPECT_EQ(fuga::theory::pitch_class(Pitch{Letter::B, 1, 3}), 0);    // B#3 sounds as C4
    EXPECT_EQ(fuga::theory::pitch_class(Pitch{Letter::C, -1, 4}), 11);  // Cb4 sounds as B3
    EXPECT_EQ(fuga::theory::pitch_class(Pitch{Letter::C, 1, 2}),
              fuga::theory::pitch_class(Pitch{Letter::D, -1, 7}));  // C# and Db, any octave
}
