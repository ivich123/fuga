/// @file test_sema.cpp
/// @brief Unit tests for the semantic checks.

#include <gtest/gtest.h>

#include <string>
#include <utility>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/syntax/parser.hpp"

namespace {

/// @brief Parses @p source (which must be valid syntax) and runs the checks.
struct Checked {
    explicit Checked(std::string source) : text(std::move(source)) {
        fuga::Parser parser(text, diags);
        score = parser.parse();
        EXPECT_FALSE(diags.has_errors()) << "test input has syntax errors";
        fuga::sema::run_all_checks(score, diags);
    }

    /// @brief Number of diagnostics with rule id @p rule.
    [[nodiscard]] int count(const std::string& rule) const {
        int n = 0;
        for (const auto& d : diags.all()) n += d.rule == rule ? 1 : 0;
        return n;
    }

    std::string text;  ///< Owns the source.
    fuga::DiagnosticEngine diags;
    fuga::ast::Score score;
};

}  // namespace

// --- bar-length -------------------------------------------------------------------------

TEST(BarLength, CorrectBarsPass) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4 D4 E4 F4 | G4:2 G4 | C5:1 }"};
    EXPECT_EQ(c.count("bar-length"), 0);
}

TEST(BarLength, TooLong) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4 D4 E4 F4 G4 }"};
    ASSERT_EQ(c.count("bar-length"), 1);
    const auto& d = c.diags.all().front();
    EXPECT_EQ(d.severity, fuga::Severity::Error);
    EXPECT_EQ(d.message, "bar 1 of voice 's' has 5 beats, but time 4/4 needs 4");
}

TEST(BarLength, TooShort) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4 D4 E4 }"};
    EXPECT_EQ(c.count("bar-length"), 1);
}

TEST(BarLength, ReportsFractionalBeats) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4 D4 E4 F4:8 }"};
    ASSERT_EQ(c.count("bar-length"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 1 of voice 's' has 7/2 beats, but time 4/4 needs 4");
}

TEST(BarLength, DottedNotesInThreeFour) {
    // A dotted half fills exactly one bar of 3/4.
    Checked c{"key C major\ntime 3/4\nvoice s { C4:2. | D4:4 E4:8 F4 G4:4 }"};
    EXPECT_EQ(c.count("bar-length"), 0);
}

TEST(BarLength, SixEight) {
    Checked c{"key C major\ntime 6/8\nvoice s { C4:4. D4 | E4:8 F4 G4 A4 B4 C5 }"};
    EXPECT_EQ(c.count("bar-length"), 0);
}

TEST(BarLength, RestsCount) {
    Checked c{"key C major\ntime 4/4\nvoice s { r:2 C4:4 r }"};
    EXPECT_EQ(c.count("bar-length"), 0);
}

TEST(BarLength, ChecksEveryBarOfEveryVoice) {
    Checked c{"key C major\ntime 4/4\n"
              "voice a { C4:1 | D4:2 }\n"           // bar 2 too short
              "voice b { C3:2 | D3:1 | E3:1 }\n"};  // bar 1 too short
    EXPECT_EQ(c.count("bar-length"), 2);
}

TEST(BarLength, PointsAtTheFirstNoteOfTheBar) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:1 | D4 E4 }"};
    ASSERT_EQ(c.count("bar-length"), 1);
    const auto& loc = c.diags.all().front().loc;
    EXPECT_EQ(loc.line, 3u);
    EXPECT_EQ(loc.column, 18u);  // the D4
}

// --- AST to theory conversion --------------------------------------------------------------

TEST(Convert, PitchKeepsSpelling) {
    const fuga::ast::Pitch written{{'B', -1}, 3};
    const fuga::theory::Pitch p = fuga::sema::to_theory(written);
    EXPECT_EQ(p.letter, fuga::theory::Letter::B);
    EXPECT_EQ(p.alter, -1);
    EXPECT_EQ(p.octave, 3);
    EXPECT_EQ(p.midi(), 58);
}

// --- range ---------------------------------------------------------------------------------

TEST(Range, NotesInsideTheRangePass) {
    Checked c{"key C major\ntime 4/4\n"
              "voice soprano { C4 E5 A5 G4 }\n"   // C4 and A5 are the limits
              "voice bass    { E2 G2 D4 C3 }\n"}; // E2 and D4 are the limits
    EXPECT_EQ(c.count("range"), 0);
}

TEST(Range, BelowTheRange) {
    Checked c{"key C major\ntime 4/4\nvoice bass { C3:2 C2:2 }"};
    ASSERT_EQ(c.count("range"), 1);
    const auto& d = c.diags.all().front();
    EXPECT_EQ(d.severity, fuga::Severity::Warning);
    EXPECT_EQ(d.message, "note C2 is below the range of voice 'bass' (E2 to D4)");
}

TEST(Range, AboveTheRange) {
    Checked c{"key C major\ntime 4/4\nvoice soprano { C5 D5 E5 B5 }"};
    ASSERT_EQ(c.count("range"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "note B5 is above the range of voice 'soprano' (C4 to A5)");
}

TEST(Range, ComparesBySound) {
    // B#3 is spelled in octave 3 but sounds like C4: inside the soprano range.
    // Cb4 is spelled in octave 4 but sounds like B3: below it.
    Checked c{"key C major\ntime 4/4\nvoice soprano { B#3 C4 Cb4 C4 }"};
    ASSERT_EQ(c.count("range"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "note Cb4 is below the range of voice 'soprano' (C4 to A5)");
}

TEST(Range, RestsAreIgnored) {
    Checked c{"key C major\ntime 4/4\nvoice bass { r:1 }"};
    EXPECT_EQ(c.count("range"), 0);
}

TEST(Range, UnknownVoicesAreNotChecked) {
    Checked c{"key C major\ntime 4/4\nvoice guitar { E2 C6 C1 G9 }"};
    EXPECT_EQ(c.count("range"), 0);
}

TEST(Range, PointsAtTheNote) {
    Checked c{"key C major\ntime 4/4\nvoice bass { C3:2 C2:2 }"};
    ASSERT_EQ(c.count("range"), 1);
    const auto& loc = c.diags.all().front().loc;
    EXPECT_EQ(loc.line, 3u);
    EXPECT_EQ(loc.column, 19u);  // the C2
}