/// @file test_decode.cpp
/// @brief Unit tests for the token value decoders.

#include <gtest/gtest.h>

#include <string_view>

#include "fuga/syntax/decode.hpp"

TEST(DecodePitchClass, NaturalsAndAccidentals) {
    auto c = fuga::decode_pitch_class("C");
    ASSERT_TRUE(c.has_value());
    EXPECT_EQ(c->letter, 'C');
    EXPECT_EQ(c->alter, 0);

    EXPECT_EQ(fuga::decode_pitch_class("F#")->alter, 1);
    EXPECT_EQ(fuga::decode_pitch_class("Bb")->alter, -1);
    EXPECT_EQ(fuga::decode_pitch_class("E##")->alter, 2);
    EXPECT_EQ(fuga::decode_pitch_class("Dbb")->alter, -2);
}

TEST(DecodePitchClass, RejectsMalformed) {
    EXPECT_FALSE(fuga::decode_pitch_class(""));
    EXPECT_FALSE(fuga::decode_pitch_class("H"));
    EXPECT_FALSE(fuga::decode_pitch_class("c"));
    EXPECT_FALSE(fuga::decode_pitch_class("C###"));
    EXPECT_FALSE(fuga::decode_pitch_class("Cx"));
}

TEST(DecodeNote, LetterAccidentalOctave) {
    auto n = fuga::decode_note("Bb3");
    ASSERT_TRUE(n.has_value());
    EXPECT_EQ(n->pc.letter, 'B');
    EXPECT_EQ(n->pc.alter, -1);
    EXPECT_EQ(n->octave, 3);

    EXPECT_EQ(fuga::decode_note("C4")->octave, 4);
    EXPECT_EQ(fuga::decode_note("F##0")->pc.alter, 2);
}

TEST(DecodeNote, RejectsMalformed) {
    EXPECT_FALSE(fuga::decode_note("C"));  // no octave
    EXPECT_FALSE(fuga::decode_note("4"));  // no letter
    EXPECT_FALSE(fuga::decode_note("Cx4"));
}

TEST(DecodeDuration, ValidValues) {
    for (unsigned d : {1u, 2u, 4u, 8u, 16u, 32u}) {
        const std::string text = ":" + std::to_string(d);
        auto v = fuga::decode_duration(text);
        ASSERT_TRUE(v.has_value()) << text;
        EXPECT_EQ(v->denominator, d);
        EXPECT_FALSE(v->dotted);
    }
}

TEST(DecodeDuration, Dotted) {
    auto v = fuga::decode_duration(":4.");
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(v->denominator, 4);
    EXPECT_TRUE(v->dotted);
}

TEST(DecodeDuration, Triplet) {
    auto v = fuga::decode_duration(":8t");
    ASSERT_TRUE(v.has_value());
    EXPECT_TRUE(v->triplet);
}

TEST(DecodeDuration, RejectsInvalidValues) {
    for (std::string_view text : {":3", ":0", ":64", ":", ":.", "4", ":4..", ":99999999999", ":04",
                                  ":008.", ":8.t", ":3t", ":t"}) {
        EXPECT_FALSE(fuga::decode_duration(text)) << text;
    }
}

TEST(DecodeUnsigned, Digits) {
    EXPECT_EQ(fuga::decode_unsigned("0"), 0u);
    EXPECT_EQ(fuga::decode_unsigned("7"), 7u);
    EXPECT_EQ(fuga::decode_unsigned("400"), 400u);
}

TEST(DecodeUnsigned, RejectsWhatIsNotAPlainNumber) {
    for (std::string_view text : {"", "04", "00", "4a", "-1", "+1", " 4", "4 ", "99999999999"}) {
        EXPECT_FALSE(fuga::decode_unsigned(text)) << '"' << text << '"';
    }
}

TEST(IsValidDenominator, OnlyPowersOfTwoUpTo32) {
    for (unsigned n = 0; n <= 64; ++n) {
        const bool valid = n == 1 || n == 2 || n == 4 || n == 8 || n == 16 || n == 32;
        EXPECT_EQ(fuga::is_valid_denominator(n), valid) << n;
    }
}
