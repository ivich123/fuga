/// @file test_sema.cpp
/// @brief Unit tests for the semantic checks.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/sema/dynamics.hpp"
#include "fuga/sema/tempo.hpp"
#include "fuga/sema/timeline.hpp"
#include "fuga/syntax/parser.hpp"
#include "helpers.hpp"

namespace {

using fuga::test::Checked;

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

TEST(BarLength, EachBarFollowsTheTimeSignatureWhereItIs) {
    const Checked fine{
        "key C major\ntime 4/4\nvoice s { C4:1 | time 3/4 D4:2. | time 6/8 E4:4. F4 | G4:2. }\n"
        "chords { C | time 3/4 C G | time 6/8 C | G }"};
    EXPECT_EQ(fine.count("bar-length"), 0);
    const Checked wrong{"key C major\ntime 4/4\nvoice s { C4:1 | time 3/4 D4:1 }"};
    ASSERT_EQ(wrong.count("bar-length"), 1);
    EXPECT_EQ(wrong.diags.all().front().message,
              "bar 2 of voice 's' has 4 beats, but time 3/4 needs 3");
}

TEST(BarLength, ThePickupIsCompletedInTheTimeOfTheLastBar) {
    // A pickup of a quarter, and the piece ends in 3/4: the last bar may have two beats.
    EXPECT_EQ(Checked{"key C major\ntime 4/4\npickup 1/4\nvoice s { G4:4 | C5:1 | time 3/4 D5:2. | "
                      "B4:2 }"}
                  .count("bar-length"),
              0);
}

TEST(BarLength, ExpectedLengthsAndStarts) {
    using fuga::theory::Rational;
    const Checked c{
        "key C major\ntime 4/4\npickup 1/4\nvoice s { G4:4 | C5:1 | time 3/4 D5:2. | B4:2 }"};
    EXPECT_EQ(fuga::sema::expected_length(c.score, 0), Rational(1, 4));  // the pickup
    EXPECT_EQ(fuga::sema::expected_length(c.score, 1), Rational(1));
    EXPECT_EQ(fuga::sema::expected_length(c.score, 2), Rational(3, 4));
    EXPECT_EQ(fuga::sema::bar_start(c.score, 2), Rational(5, 4));
    EXPECT_EQ(fuga::sema::bar_start(c.score, 3), Rational(2));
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
    Checked c{
        "key C major\ntime 4/4\n"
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
    Checked c{
        "key C major\ntime 4/4\n"
        "voice soprano { C4 E5 A5 G4 }\n"    // C4 and A5 are the limits
        "voice bass    { D2 G2 D4 C3 }\n"};  // D2 and D4 are the limits
    EXPECT_EQ(c.count("range"), 0);
}

TEST(Range, BelowTheRange) {
    Checked c{"key C major\ntime 4/4\nvoice bass { C3:2 C2:2 }"};
    ASSERT_EQ(c.count("range"), 1);
    const auto& d = c.diags.all().front();
    EXPECT_EQ(d.severity, fuga::Severity::Warning);
    EXPECT_EQ(d.message, "note C2 is below the range of voice 'bass' (D2 to D4)");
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

// --- timeline -------------------------------------------------------------------------------

namespace {

/// @brief Parses @p source (valid syntax) and builds its timeline.
struct Timed : fuga::test::Parsed {
    explicit Timed(std::string source)
        : Parsed(std::move(source), fuga::test::Syntax::Valid),
          timeline(fuga::sema::build_timeline(score)) {}
    std::vector<fuga::sema::Slice> timeline;
};

using fuga::theory::Rational;

}  // namespace

TEST(Timeline, OneSlicePerOnset) {
    Timed t{"key C major\ntime 4/4\nvoice a { C5 D5 E5 F5 }\nvoice b { C3 D3 E3 F3 }"};
    ASSERT_EQ(t.timeline.size(), 4u);
    EXPECT_EQ(t.timeline[0].onset, Rational(0));
    EXPECT_EQ(t.timeline[1].onset, Rational(1, 4));
    EXPECT_EQ(t.timeline[3].onset, Rational(3, 4));
    EXPECT_EQ(t.timeline[2].voices.size(), 2u);
    EXPECT_EQ(t.timeline[2].voices[0]->pitch.midi(), 76);  // E5
    EXPECT_EQ(t.timeline[2].voices[1]->pitch.midi(), 52);  // E3
}

TEST(Timeline, HeldNotesAppearInEverySliceTheyCover) {
    Timed t{"key C major\ntime 4/4\nvoice a { C5:2 D5 }\nvoice b { C3:4 D3 E3 F3 }"};
    ASSERT_EQ(t.timeline.size(), 4u);
    EXPECT_EQ(t.timeline[0].voices[0]->pitch.midi(), 72);  // C5 starts
    EXPECT_EQ(t.timeline[1].voices[0]->pitch.midi(), 72);  // C5 still sounding
    EXPECT_EQ(t.timeline[2].voices[0]->pitch.midi(), 74);  // D5
}

TEST(Timeline, RestsAreEmpty) {
    Timed t{"key C major\ntime 4/4\nvoice a { C5 r:2 D5:4 }"};
    ASSERT_EQ(t.timeline.size(), 3u);
    EXPECT_TRUE(t.timeline[0].voices[0].has_value());
    EXPECT_FALSE(t.timeline[1].voices[0].has_value());
    EXPECT_EQ(t.timeline[2].onset, Rational(3, 4));
}

TEST(Timeline, DottedRhythms) {
    Timed t{"key C major\ntime 4/4\nvoice a { C4:4. D4:8 E4:2 }"};
    ASSERT_EQ(t.timeline.size(), 3u);
    EXPECT_EQ(t.timeline[1].onset, Rational(3, 8));
    EXPECT_EQ(t.timeline[2].onset, Rational(1, 2));
}

TEST(Timeline, VoiceThatEndsEarlyIsEmpty) {
    Timed t{"key C major\ntime 4/4\nvoice a { C5:1 | D5:1 }\nvoice b { C3:1 }"};
    ASSERT_EQ(t.timeline.size(), 2u);
    EXPECT_FALSE(t.timeline[1].voices[1].has_value());
}

// --- parallel fifths and octaves -----------------------------------------------------------

TEST(Parallels, FifthsAreReported) {
    Checked c{
        "key C major\ntime 4/4\n"
        "voice soprano { E5:4 D5 C5 B4 | C5:1 }\n"
        "voice bass    { A2:4 G2 F2 G2 | C3:1 }"};
    ASSERT_EQ(c.count("parallel-fifths"), 2);
    EXPECT_EQ(c.diags.all().front().message,
              "parallel fifths between 'soprano' and 'bass' (E5-A2 -> D5-G2)");
}

TEST(Parallels, OctavesAreReported) {
    Checked c{"key C major\ntime 4/4\nvoice soprano { C5:2 D5 }\nvoice bass { C3:2 D3 }"};
    EXPECT_EQ(c.count("parallel-octaves"), 1);
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

TEST(Parallels, UnisonsCountAsOctaves) {
    Checked c{"key C major\ntime 4/4\nvoice a { C4:2 D4 }\nvoice b { C4:2 D4 }"};
    EXPECT_EQ(c.count("parallel-octaves"), 1);
}

TEST(Parallels, GoodVoiceLeadingPasses) {
    Checked c{
        "key C major\ntime 4/4\n"
        "voice soprano { E5:4 D5 C5 D5 | C5:1 }\n"
        "voice bass    { C3:4 B2 A2 G2 | C3:1 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
    EXPECT_EQ(c.count("parallel-octaves"), 0);
}

TEST(Parallels, RepeatedNotesAreNotMotion) {
    Checked c{"key C major\ntime 4/4\nvoice soprano { C5:2 C5 }\nvoice bass { F3:2 F3 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

TEST(Parallels, HeldNoteIsNotMotion) {
    // The soprano holds C5 while the bass repeats F3: a fifth, but nobody moves.
    Checked c{"key C major\ntime 4/4\nvoice soprano { C5:1 }\nvoice bass { F3:2 F3 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

TEST(Parallels, ContraryMotionIsNotParallel) {
    // A fifth to a twelfth, and an octave to a unison: the voices go in opposite directions.
    Checked fifths{"key C major\ntime 4/4\nvoice a { G4:2 A4 }\nvoice b { C4:2 D3 }"};
    EXPECT_EQ(fifths.count("parallel-fifths"), 0);
    Checked octaves{"key C major\ntime 4/4\nvoice a { C5:2 G4 }\nvoice b { C4:2 G4 }"};
    EXPECT_EQ(octaves.count("parallel-octaves"), 0);
}

TEST(Parallels, SameDirectionByDifferentLeapsIsParallel) {
    // Both voices rise, but the fifth becomes a twelfth.
    Checked c{"key C major\ntime 4/4\nvoice a { G4:2 A5 }\nvoice b { C4:2 D4 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 1);
}

TEST(Parallels, RestBreaksTheLine) {
    Checked c{"key C major\ntime 3/4\nvoice soprano { C5 r D5 }\nvoice bass { F3 F3 G3 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

TEST(Parallels, FifthToDiminishedFifthIsNotParallel) {
    // G4-C4 is a perfect fifth, F4-B3 a diminished one.
    Checked c{"key C major\ntime 4/4\nvoice a { G4:2 F4 }\nvoice b { C4:2 B3 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

TEST(Parallels, AccidentalsKeepPerfectFifths) {
    Checked c{"key C major\ntime 4/4\nvoice a { G4:2 G#4 }\nvoice b { C4:2 C#4 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 1);
}

TEST(Parallels, ChecksEveryPairOfVoices) {
    // soprano-alto and soprano-bass move in fifths, alto-bass in octaves.
    Checked c{
        "key C major\ntime 4/4\n"
        "voice soprano { C5:2 D5 }\n"
        "voice alto    { F4:2 G4 }\n"
        "voice bass    { F3:2 G3 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 2);
    EXPECT_EQ(c.count("parallel-octaves"), 1);
}
// --- tie -----------------------------------------------------------------------------------

TEST(Tie, SamePitchPasses) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:2 D4:2~ | D4:2 E4:2 }"};
    EXPECT_EQ(c.count("tie"), 0);
}

TEST(Tie, DifferentNoteIsAnError) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:2~ D4:2 }"};
    ASSERT_EQ(c.count("tie"), 1);
    const auto& d = c.diags.all().front();
    EXPECT_EQ(d.severity, fuga::Severity::Error);
    EXPECT_EQ(d.message, "note C4 is tied to a different note, D4");
    EXPECT_EQ(d.loc.column, 11u);  // points at the tied note
}

TEST(Tie, EnharmonicNoteIsAnError) {
    // C#4 and Db4 sound the same, but a tie joins the same written note.
    Checked c{"key C major\ntime 4/4\nvoice s { C#4:2~ Db4:2 }"};
    EXPECT_EQ(c.count("tie"), 1);
}

TEST(Tie, AccidentalMakesADifferentNote) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:2~ C#4:2 }"};
    ASSERT_EQ(c.count("tie"), 1);
    EXPECT_EQ(c.diags.all().front().message, "note C4 is tied to a different note, C#4");
}

TEST(Tie, OctaveMakesADifferentNote) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:2~ C5:2 }"};
    EXPECT_EQ(c.count("tie"), 1);
}

TEST(Tie, TiedToARestIsAnError) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:2~ r:2 }"};
    ASSERT_EQ(c.count("tie"), 1);
    EXPECT_EQ(c.diags.all().front().message, "note C4 is tied to a rest");
}

TEST(Tie, TieAtTheEndOfAVoiceIsAnError) {
    Checked c{"key C major\ntime 4/4\nvoice s { C4:1~ }"};
    ASSERT_EQ(c.count("tie"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "note C4 is tied, but it is the last note of voice 's'");
}

TEST(Tie, RangeIsReportedOnceForATiedNote) {
    Checked c{"key C major\ntime 4/4\nvoice bass { C2:1~ | C2:1 }"};
    EXPECT_EQ(c.count("range"), 1);
}

TEST(Tie, TiedNoteIsNotMotion) {
    // The soprano ties C5 over the bar line while the bass repeats F3: no parallels.
    Checked c{"key C major\ntime 4/4\nvoice soprano { C5:1~ | C5:1 }\nvoice bass { F3:1 | F3:1 }"};
    EXPECT_EQ(c.count("parallel-fifths"), 0);
}

// --- pickup --------------------------------------------------------------------------------

TEST(Pickup, FirstBarLastsThePickup) {
    Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice a { C4 | D4:2. }\nvoice b { r | C4:2. }"};
    EXPECT_TRUE(c.diags.all().empty());
}

TEST(Pickup, MustBeShorterThanABar) {
    // Equal, longer, and equal but written with another unit.
    for (const std::string pickup : {"3/4", "4/4", "6/8"}) {
        Checked c{"key C major\ntime 3/4\npickup " + pickup + "\nvoice s { C4 | D4:2. }"};
        // Only the header is reported: the first bar is not checked against it.
        ASSERT_EQ(c.diags.all().size(), 1u) << pickup;
        const auto& d = c.diags.all().front();
        EXPECT_EQ(d.rule, "pickup");
        EXPECT_EQ(d.severity, fuga::Severity::Error);
        EXPECT_EQ(d.loc.line, 3u);
        EXPECT_EQ(d.message, "pickup " + pickup + " must be shorter than a bar of 3/4");
    }
}

TEST(Pickup, InvalidPickupStillChecksTheOtherBars) {
    Checked c{"key C major\ntime 3/4\npickup 3/4\nvoice s { C4 | D4:2 }"};
    EXPECT_EQ(c.count("pickup"), 1);
    EXPECT_EQ(c.count("bar-length"), 1);
}

TEST(Pickup, WrongFirstBarNamesThePickup) {
    Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice s { C4:2. | D4:2. }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().rule, "bar-length");
    EXPECT_EQ(c.diags.all().front().message,
              "bar 1 of voice 's' has 3 beats, but pickup 1/4 needs 1");
}

TEST(Pickup, MessageCountsBeatsOfTheTimeSignature) {
    Checked c{"key C major\ntime 3/4\npickup 3/8\nvoice s { C4 | D4:2. }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 1 of voice 's' has 1 beats, but pickup 3/8 needs 3/2");
}

TEST(Pickup, OtherBarsFollowTheTimeSignature) {
    Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice s { C4 | D4:4 | E4:2. }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 2 of voice 's' has 1 beats, but time 3/4 needs 3");
}

TEST(Pickup, LastBarMayBeFullOrCompleteThePickup) {
    for (const std::string last : {"E4:2.", "E4:2"}) {
        Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice s { C4 | D4:2. | " + last + " }"};
        EXPECT_TRUE(c.diags.all().empty()) << last;
    }
}

TEST(Pickup, LastBarOfAnyOtherLengthIsAnError) {
    Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice s { C4 | D4:2. | E4:4 }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(
        c.diags.all().front().message,
        "bar 3 of voice 's' has 1 beats, but time 3/4 needs 3 (or 2, to complete the pickup)");
}

TEST(Pickup, OnlyTheLastBarOfThePieceMayBeShort) {
    // Voice b ends one bar before voice a, so its short bar is in the middle of the piece.
    Checked c{
        "key C major\ntime 3/4\npickup 1/4\n"
        "voice a { E4 | F4:2. | G4:2 }\nvoice b { C4 | D4:2 }"};
    ASSERT_EQ(c.count("bar-length"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 2 of voice 'b' has 2 beats, but time 3/4 needs 3");
    EXPECT_EQ(c.count("voice-length"), 1);  // and it is shorter than the piece
}

TEST(Pickup, AloneItIsNotTheLastBar) {
    Checked c{"key C major\ntime 3/4\npickup 1/4\nvoice s { C4:2 }"};
    EXPECT_EQ(c.count("bar-length"), 1);
}

TEST(BarLength, ShortLastBarNeedsAPickup) {
    Checked c{"key C major\ntime 3/4\nvoice s { C4:2. | D4:2 }"};
    EXPECT_EQ(c.count("bar-length"), 1);
}

// --- voice-crossing ------------------------------------------------------------------------

TEST(VoiceCrossing, LowerVoiceAboveIsReported) {
    Checked c{
        "key C major\ntime 2/4\n"
        "voice soprano { C5:4 G4 }\n"
        "voice alto    { G4:4 B4 }"};
    ASSERT_EQ(c.count("voice-crossing"), 1);
    const auto& d = c.diags.all().front();
    EXPECT_EQ(d.severity, fuga::Severity::Warning);
    EXPECT_EQ(d.message, "'alto' crosses above 'soprano' (B4 over G4)");
    EXPECT_EQ(d.loc.line, 4u);
    EXPECT_EQ(d.loc.column, 22u);  // the B4
}

TEST(VoiceCrossing, PointsAtTheVoiceThatMoves) {
    // The alto holds B4 and the soprano drops below it: the soprano is to blame.
    Checked c{
        "key C major\ntime 2/4\n"
        "voice soprano { D5:4 G4 }\n"
        "voice alto    { B4:2 }"};
    ASSERT_EQ(c.count("voice-crossing"), 1);
    EXPECT_EQ(c.diags.all().front().loc.line, 3u);
}

TEST(VoiceCrossing, CanStartOnTheFirstNote) {
    Checked c{"key C major\ntime 2/4\nvoice soprano { C4:2 }\nvoice alto { G4:2 }"};
    EXPECT_EQ(c.count("voice-crossing"), 1);
}

TEST(VoiceCrossing, EachCrossingIsReportedOnce) {
    // Crossed on beats 1-2, back to normal on beat 3, crossed again on beat 4.
    Checked c{
        "key C major\ntime 4/4\n"
        "voice soprano { E4:4 F4 C5 E4 }\n"
        "voice alto    { G4:4 A4 A4 G4 }"};
    EXPECT_EQ(c.count("voice-crossing"), 2);
}

TEST(VoiceCrossing, UnisonsAreFine) {
    // B#3 sounds like C4.
    Checked c{
        "key C major\ntime 2/4\n"
        "voice alto  { G3:4 B#3 }\n"
        "voice tenor { G3:4 C4 }"};
    EXPECT_EQ(c.count("voice-crossing"), 0);
}

TEST(VoiceCrossing, RestsAreNotCrossed) {
    Checked c{"key C major\ntime 2/4\nvoice soprano { r:2 }\nvoice alto { G4:2 }"};
    EXPECT_EQ(c.count("voice-crossing"), 0);
}

TEST(VoiceCrossing, NonAdjacentVoicesAreChecked) {
    Checked c{"key C major\ntime 2/4\nvoice alto { A3:2 }\nvoice bass { C4:2 }"};
    EXPECT_EQ(c.count("voice-crossing"), 1);
}

TEST(VoiceCrossing, DeclarationOrderDoesNotMatter) {
    Checked good{"key C major\ntime 2/4\nvoice bass { C3:2 }\nvoice soprano { E4:2 }"};
    EXPECT_EQ(good.count("voice-crossing"), 0);
    Checked bad{"key C major\ntime 2/4\nvoice alto { G4:2 }\nvoice soprano { C4:2 }"};
    EXPECT_EQ(bad.count("voice-crossing"), 1);
}

TEST(VoiceCrossing, UnknownVoicesAreNotChecked) {
    Checked c{"key C major\ntime 2/4\nvoice soprano { C4:2 }\nvoice flute { G5:2 }"};
    EXPECT_EQ(c.count("voice-crossing"), 0);
}

// --- phrases -------------------------------------------------------------------------------

TEST(Phrases, MistakeIsReportedOnceAndNamesThePhrase) {
    Checked c{
        "key C major\ntime 4/4\n"
        "phrase ground { C3:1 | D3:2 }\n"
        "voice bass { ground | ground | ground }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 2 of phrase 'ground' has 2 beats, but time 4/4 needs 4");
    EXPECT_EQ(c.diags.all().front().loc.line, 3u);
    EXPECT_TRUE(c.diags.has_errors());
}

TEST(Phrases, InnerPhraseIsNamed) {
    Checked c{
        "key C major\ntime 4/4\n"
        "phrase a { C4:2 }\nphrase b { D4:1 | a }\nvoice s { b | E4:1 }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 1 of phrase 'a' has 2 beats, but time 4/4 needs 4");
}

TEST(Phrases, BarsOfTheVoiceCountTheExpandedOnes) {
    Checked c{"key C major\ntime 4/4\nphrase a { C4:1 | C4:1 }\nvoice s { a | D4:2 }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 3 of voice 's' has 2 beats, but time 4/4 needs 4");
}

TEST(Phrases, DifferentProblemsOnTheSameNoteAreKept) {
    // The soprano makes fifths with the alto and with the bass, at the same two
    // places: inside the phrase and at the join. Calling it again adds nothing.
    const std::string phrases =
        "key C major\ntime 4/4\n"
        "phrase s { C5:2 D5 }\nphrase a { F4:2 G4 }\nphrase b { F3:2 G3 }\n";
    const Checked twice(phrases +
                        "voice soprano { s | s }\nvoice alto { a | a }\nvoice bass { b | b }");
    EXPECT_EQ(twice.count("parallel-fifths"), 4);
    EXPECT_EQ(twice.count("parallel-octaves"), 2);
    const Checked more(
        phrases +
        "voice soprano { s | s | s }\nvoice alto { a | a | a }\nvoice bass { b | b | b }");
    EXPECT_EQ(more.diags.all().size(), twice.diags.all().size());
}

TEST(Phrases, TheJoinBetweenCallsIsChecked) {
    // Inside the phrases there are no parallels (a fifth, a sixth, a fifth). Going
    // from the last fifth back to the first one makes them.
    const std::string head =
        "key C major\ntime 3/4\n"
        "phrase top { G4 C5 A4 }\nphrase low { C4 E4 D4 }\n";
    const Checked once(head + "voice soprano { top }\nvoice tenor { low }");
    EXPECT_EQ(once.count("parallel-fifths"), 0);
    const Checked twice(head + "voice soprano { top | top }\nvoice tenor { low | low }");
    EXPECT_EQ(twice.count("parallel-fifths"), 1);
}

TEST(Phrases, PhraseCanBeThePickup) {
    Checked c{
        "key C major\ntime 3/4\npickup 1/4\n"
        "phrase start { C4:4 | D4:2. }\nvoice s { start | E4:2 }"};
    EXPECT_TRUE(c.diags.all().empty());
}

// --- bars ----------------------------------------------------------------------

TEST(Bars, CountIsThatOfTheLongestPart) {
    const fuga::test::Parsed p(
        "key C major\ntime 4/4\nvoice a { C4:1 | D4:1 }\nvoice b { C3:1 }\nchords { C | F | G }",
        fuga::test::Syntax::Valid);
    EXPECT_EQ(fuga::sema::bar_count(p.score), 3u);  // the chords are the longest
}

TEST(Bars, DurationAddsDottedAndTripletNotes) {
    // 3/8 + 1/8 + three triplet halves (1/3 each): 3/2, longer than the bar, which
    // the parser does not mind: bar-length is a check.
    const fuga::test::Parsed p("key C major\ntime 4/4\nvoice a { C4:4. D4:8 E4:2t F4 G4 }",
                               fuga::test::Syntax::Valid);
    EXPECT_EQ(fuga::sema::duration_of(p.score.voices.at(0).bars.at(0)),
              fuga::theory::Rational(3, 2));
}

// --- voice-length --------------------------------------------------------------

namespace {

/// @brief The voice-length warnings of @p body (after a C major, 4/4 header), as messages.
std::vector<std::string> length_warnings(const std::string& body) {
    const Checked c("key C major\ntime 4/4\n" + body);
    std::vector<std::string> out;
    for (const auto& d : c.diags.all()) {
        if (d.rule == "voice-length") out.push_back(d.message);
    }
    return out;
}

}  // namespace

TEST(VoiceLength, PartsOfTheSameLengthPass) {
    EXPECT_TRUE(length_warnings("voice a { C4:1 | D4:1 }\nvoice b { E4:1 | F4:1 }\n"
                                "chords { C | G }")
                    .empty());
}

TEST(VoiceLength, OneVoiceAloneNeverWarns) {
    EXPECT_TRUE(length_warnings("voice a { C4:1 | D4:1 }").empty());
}

TEST(VoiceLength, ShorterVoiceNamesTheLongest) {
    EXPECT_EQ(length_warnings("voice a { C4:1 | D4:1 | E4:1 }\nvoice b { C3:1 | D3:1 }"),
              std::vector<std::string>{"voice 'b' has 2 bars, but voice 'a' has 3"});
}

TEST(VoiceLength, ShorterChords) {
    EXPECT_EQ(length_warnings("voice a { C4:1 | D4:1 }\nchords { C }"),
              std::vector<std::string>{"the chords have 1 bar, but voice 'a' has 2"});
}

TEST(VoiceLength, VoiceShorterThanTheChords) {
    EXPECT_EQ(length_warnings("voice a { C4:1 }\nchords { C | F | G }"),
              std::vector<std::string>{"voice 'a' has 1 bar, but the chords have 3"});
}

TEST(VoiceLength, FirstOfTheLongestIsNamed) {
    EXPECT_EQ(length_warnings("voice a { C4:1 | D4:1 }\nvoice b { E4:1 | F4:1 }\n"
                              "voice c { G4:1 }"),
              std::vector<std::string>{"voice 'c' has 1 bar, but voice 'a' has 2"});
}

TEST(VoiceLength, CallsAreExpandedBeforeCounting) {
    EXPECT_TRUE(length_warnings("phrase two { C4:1 | D4:1 }\nvoice a { two }\n"
                                "voice b { E4:1 | F4:1 }")
                    .empty());
}

TEST(VoiceLength, PointsAtTheShorterPart) {
    const Checked c("key C major\ntime 4/4\nvoice a { C4:1 | D4:1 }\n\nvoice b { E4:1 }");
    ASSERT_EQ(c.count("voice-length"), 1);
    EXPECT_EQ(c.diags.all().front().loc.line, 5u);
    EXPECT_EQ(c.diags.all().front().loc.column, 1u);
}

TEST(BarLength, RepeatedBarIsReportedOnce) {
    const Checked c("key C major\ntime 4/4\nvoice v { C4 * 4 }", fuga::test::Syntax::Valid);
    ASSERT_EQ(c.count("bar-length"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "bar 1 of voice 'v' has 1 beats, but time 4/4 needs 4");
}

TEST(BarLength, RepeatedBarCanFitAsThePickupOnly) {
    // The first copy is a good pickup; the second, a whole bar, is too short.
    const Checked c("key C major\ntime 4/4\npickup 1/4\nvoice v { C4 * 2 }");
    ASSERT_EQ(c.count("bar-length"), 1);
    EXPECT_EQ(
        c.diags.all().front().message,
        "bar 2 of voice 'v' has 1 beats, but time 4/4 needs 4 (or 3, to complete the pickup)");
}

// --- notes moved by a call -----------------------------------------------------

TEST(MovedNotes, RangeShowsHowTheNoteIsWritten) {
    const Checked c("key C major\ntime 4/4\nphrase x { G4:1 }\nvoice soprano { x(down 8) }");
    ASSERT_EQ(c.count("range"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "note G3 (written G4) is below the range of voice 'soprano' (C4 to A5)");
}

TEST(MovedNotes, ParallelsShowHowTheNotesAreWritten) {
    const Checked c(
        "key C major\ntime 4/4\nphrase p { G4:2 A4 }\n"
        "voice soprano { p(up 8) }\nvoice alto { C5:2 D5 }");
    ASSERT_EQ(c.count("parallel-fifths"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "parallel fifths between 'soprano' and 'alto' "
              "(G5 (written G4)-C5 -> A5 (written A4)-D5)");
}

TEST(MovedNotes, CrossingShowsHowTheNoteIsWritten) {
    const Checked c(
        "key C major\ntime 4/4\nphrase p { C4:1 }\n"
        "voice soprano { B4:1 }\nvoice alto { p(up 8) }");
    ASSERT_EQ(c.count("voice-crossing"), 1);
    EXPECT_EQ(c.diags.all().front().message,
              "'alto' crosses above 'soprano' (C5 (written C4) over B4)");
}

TEST(MovedNotes, BackWhereItWasIsNotMoved) {
    // Up an octave, then down one: the note sounds as written, so nothing is added.
    const fuga::theory::Pitch c4{fuga::theory::Letter::C, 0, 4};
    EXPECT_EQ(fuga::sema::note_text(c4, c4), "C4");
    EXPECT_EQ(fuga::sema::note_text(c4, std::nullopt), "C4");
}

// --- dynamics --------------------------------------------------------------------

TEST(Loudness, StepsAndRamps) {
    using fuga::ast::Dynamic;
    using fuga::theory::Rational;
    // mf until 1, p from 1, a crescendo from 2 that reaches f at 3.
    const fuga::sema::Loudness loudness({{Rational(1), Dynamic::P, {}},
                                         {Rational(2), Dynamic::Cresc, {}},
                                         {Rational(3), Dynamic::F, {}}});
    EXPECT_EQ(loudness.scaled(80, Rational(0)), 80);     // mf before the first mark
    EXPECT_EQ(loudness.scaled(80, Rational(1)), 50);     // p
    EXPECT_EQ(loudness.scaled(80, Rational(5, 2)), 73);  // halfway from 50 to 96
    EXPECT_EQ(loudness.scaled(80, Rational(3)), 96);     // f
    EXPECT_EQ(loudness.scaled(120, Rational(1)), 75);    // an accent at p
    EXPECT_EQ(loudness.scaled(127, Rational(3)), 127);   // never louder than 127
}

TEST(Dynamics, ACrescendoNeedsALouderLevel) {
    const std::pair<const char*, const char*> cases[] = {
        {"voice v { @cresc C4:2 D4 }", "@cresc needs a level to reach after it, such as @f"},
        {"voice v { @f @dim C4:2 D4 @f | C4:1 }",
         "@dim goes from @f to @f: a diminuendo ends softer"},
        {"voice v { @cresc C4:2 D4 @p | C4:1 }",
         "@cresc goes from @mf to @p: a crescendo ends louder"},
        {"chords { @dim C | F }", "@dim needs a level to reach after it, such as @p"},
    };
    for (const auto& [body, message] : cases) {
        const Checked c(std::string("key C major\ntime 4/4\n") + body);
        ASSERT_EQ(c.count("dynamics"), 1) << body;
        EXPECT_EQ(c.diags.all().front().message, message) << body;
    }
    EXPECT_EQ(
        Checked("key C major\ntime 4/4\nvoice v { @p @cresc C4:2 D4 @f | C4:1 }").count("dynamics"),
        0);
    // A crescendo along a repeated call: it starts once, not at every copy.
    EXPECT_EQ(
        Checked("key C major\ntime 4/4\nphrase t { C4:1 }\nvoice v { @p @cresc t * 2 | @f C4:1 }")
            .count("dynamics"),
        0);
}

// --- tempo -----------------------------------------------------------------------

namespace {

/// @brief 120 from 1, a rit from 2 that reaches 60 at 3.
std::vector<fuga::sema::TempoMark> rit_to_60() {
    using fuga::theory::Rational;
    return {{Rational(1), 120u, std::nullopt, {}},
            {Rational(2), std::nullopt, fuga::ast::TempoChange::Rit, {}},
            {Rational(3), 60u, std::nullopt, {}}};
}

}  // namespace

TEST(TempoMap, StepsAndRamps) {
    using fuga::theory::Rational;
    const fuga::sema::TempoMap tempo(90, rit_to_60());
    EXPECT_EQ(tempo.at(Rational(0)), Rational(90));  // the header's, before the first mark
    EXPECT_EQ(tempo.at(Rational(1)), Rational(120));
    EXPECT_EQ(tempo.at(Rational(2)), Rational(120));    // the rit starts from here
    EXPECT_EQ(tempo.at(Rational(5, 2)), Rational(90));  // halfway from 120 to 60
    EXPECT_EQ(tempo.at(Rational(3)), Rational(60));
    EXPECT_EQ(tempo.at(Rational(9)), Rational(60));
}

TEST(TempoMap, ChangesStepAlongARamp) {
    using fuga::theory::Rational;
    using Change = std::pair<Rational, Rational>;
    const fuga::sema::TempoMap tempo(90, rit_to_60());
    EXPECT_EQ(tempo.changes(Rational(1, 4)),
              (std::vector<Change>{{Rational(0), Rational(90)},
                                   {Rational(1), Rational(120)},
                                   {Rational(9, 4), Rational(105)},  // 2 is still 120
                                   {Rational(5, 2), Rational(90)},
                                   {Rational(11, 4), Rational(75)},
                                   {Rational(3), Rational(60)}}));
    EXPECT_EQ(fuga::sema::TempoMap(90, {}).changes(Rational(1, 4)),
              (std::vector<Change>{{Rational(0), Rational(90)}}));
}

TEST(TempoMarks, TheSameTempoInEveryPartCountsOnce) {
    const Checked c(
        "key C major\ntime 4/4\ntempo 90\n"
        "voice a { C4:1 | tempo 120 C4:1 }\n"
        "voice b { C3:1 | tempo 120 C3:1 }\n"
        "chords { C | tempo 120 C }");
    EXPECT_EQ(c.count("tempo"), 0);
    const auto marks = fuga::sema::tempo_marks(c.score);
    ASSERT_EQ(marks.size(), 1u);
    EXPECT_EQ(marks[0].time, fuga::theory::Rational(1));
    EXPECT_EQ(marks[0].bpm, 120u);
}

TEST(Tempo, OneTempoAtATimeAndChangesThatArrive) {
    const std::pair<const char*, const char*> cases[] = {
        {"voice a { C4:1 | tempo 120 C4:1 }\nvoice b { C4:1 | tempo 100 C4:1 }",
         "tempo 100 at the same moment as tempo 120 (line 3): the piece has one tempo at a time"},
        {"voice a { tempo rit C4:1 | tempo 60 C4:1 }\nvoice b { tempo accel C4:1 | C4:1 }",
         "tempo accel at the same moment as tempo rit (line 3): the piece has one tempo at a "
         "time"},
        {"voice v { tempo rit C4:2 D4 }",
         "tempo rit needs a tempo to reach after it, slower than 90"},
        {"voice v { tempo accel C4:1 | tempo rit C4:1 | tempo 60 C4:1 }",
         "tempo accel needs a tempo to reach after it, faster than 90"},
        {"voice v { tempo rit C4:1 | tempo 120 C4:1 }",
         "tempo rit goes from 90 to 120: a ritardando ends slower"},
        {"voice v { tempo accel C4:1 | tempo 90 C4:1 }",
         "tempo accel goes from 90 to 90: an accelerando ends faster"},
        {"chords { tempo rit C | C }", "tempo rit needs a tempo to reach after it, slower than 90"},
    };
    for (const auto& [body, message] : cases) {
        const Checked c(std::string("key C major\ntime 4/4\n") + body);
        ASSERT_EQ(c.count("tempo"), 1) << body;
        EXPECT_EQ(c.diags.all().front().message, message) << body;
    }
}

TEST(Tempo, ARitCanEndInAnotherPart) {
    // The tempo is the piece's: the rit of the melody arrives at the 60 of the chords.
    EXPECT_EQ(Checked("key C major\ntime 4/4\ntempo 120\n"
                      "voice v { tempo rit C4:1 | C4:1 }\nchords { C | tempo 60 C }")
                  .count("tempo"),
              0);
    EXPECT_EQ(Checked("key C major\ntime 4/4\nvoice v { tempo 120 tempo rit C4:1 | tempo 60 C4:1 }")
                  .count("tempo"),
              0);
}
