/// @file test_chords.cpp
/// @brief Unit tests for the chords in the language: parser, checks, time and MIDI.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "fuga/backend/midi.hpp"
#include "fuga/sema/analysis.hpp"
#include "fuga/sema/checks.hpp"
#include "fuga/sema/chords.hpp"
#include "fuga/syntax/parser.hpp"
#include "helpers.hpp"

using fuga::theory::Rational;

namespace {

/// @brief Checks @p body after a C major header and @p header. It may have errors.
struct Checked : fuga::test::Checked {
    explicit Checked(const std::string& body, const std::string& header = "time 4/4\n")
        : fuga::test::Checked("key C major\n" + header + body, fuga::test::Syntax::MayFail) {}

    /// @brief The chords and the moments they start: `C@0 F@1 G7@3/2`.
    [[nodiscard]] std::string timeline() const {
        std::string out;
        for (const auto& c : fuga::sema::chord_timeline(score)) {
            out += (out.empty() ? "" : " ") + (c.chord ? to_string(*c.chord) : "r") + "@" +
                   to_string(c.start);
        }
        return out;
    }
};

}  // namespace

TEST(Chords, ABarIsSharedEqually) {
    const Checked c("chords { C | F G7 | C F G | Am }");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.timeline(), "C@0 F@1 G7@3/2 C@2 F@7/3 G@8/3 Am@3");
}

TEST(Chords, WrittenDurationsAreInheritedInsideTheBar) {
    const Checked c("chords { C:4 F G C | F | r:2 G7 }");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.timeline(), "C@0 F@1/4 G@1/2 C@3/4 F@1 r@2 G7@5/2");
}

TEST(Chords, ProgressionsAreExpanded) {
    const Checked c("progression a { C | F }\nprogression b { a | G7 }\nchords { b | C | a }");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.timeline(), "C@0 F@1 G7@2 C@3 C@4 F@5");
}

TEST(Chords, RepeatedBarsAndProgressions) {
    const Checked c("progression a { C | F }\nchords { G7 * 2 | a * 2 | F G * 2 }");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.timeline(), "G7@0 G7@1 C@2 F@3 C@4 F@5 F@6 G@13/2 F@7 G@15/2");
}

TEST(Chords, RepeatErrors) {
    EXPECT_EQ(Checked("chords { C * 0 }").only(),
              "syntax: invalid number of times '0' (expected 1 or more)");
    EXPECT_EQ(Checked("chords { C | * 2 }").only(), "syntax: nothing to repeat before '*'");
}

TEST(Chords, C7IsANoteInAVoiceAndAChordInTheChords) {
    const Checked c("voice v { C7:1 }\nchords { C7 }\nvoice w { C6:1 }\nphrase p { C7:1 }");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.score.voices.at(0).bars.at(0).events.at(0).pitch.octave, 7);
    EXPECT_EQ(c.score.chords->bars.at(0).events.at(0).symbol, "C7");
    EXPECT_EQ(c.score.voices.size(), 2u);
}

TEST(Chords, VoicesAreNotNeeded) {
    EXPECT_TRUE(Checked("chords { C }").diags.all().empty());
    EXPECT_TRUE(Checked("progression a { C }").diags.has_errors());
}

TEST(Chords, FollowThePickupAndTheShortLastBar) {
    const Checked c("voice v { C4 | E4:2. | F4:2 }\nchords { r | C | F G }",
                    "time 3/4\npickup 1/4\n");
    ASSERT_TRUE(c.diags.all().empty());
    EXPECT_EQ(c.timeline(), "r@0 C@1/4 F@1 G@5/4");  // the last bar is two quarters
    EXPECT_EQ(fuga::sema::chord_timeline(c.score).back().end, Rational(3, 2));
}

TEST(Chords, SemanticMistakes) {
    EXPECT_EQ(Checked("chords { C | Amin }").only(), "unknown-chord: unknown chord 'Amin'");
    EXPECT_EQ(Checked("progression a { H7 C }\nchords { C }").diags.all()[0].rule, "syntax");
    EXPECT_EQ(Checked("progression unused { Cx }\nchords { C }").only(),
              "unknown-chord: unknown chord 'Cx'");
    EXPECT_EQ(Checked("chords { C | F:4 G }").only(),
              "bar-length: bar 2 of the chords has 2 beats, but time 4/4 needs 4");
    EXPECT_EQ(Checked("progression a { C | F:2 }\nchords { a | a }").only(),
              "bar-length: bar 2 of progression 'a' has 2 beats, but time 4/4 needs 4");
}

TEST(Chords, SyntaxMistakesAreReportedOnce) {
    for (const char* body : {
             "chords { }",
             "chords { C | | F }",
             "chords { C",
             "chords C }",
             "progression { C }",
             "chords { C F:2 }",
             "chords { C:3 }",
             "chords { C/ | F }",
             "chords { C ~ | F }",
             "chords { verse }",
             "progression a { a }",
             "chords { C }\nchords { F }",
             "progression a { C }\nprogression a { F }\nchords { a }",
             "progression a { C }\nchords { a F }",
             "progression a { C }\nchords { a(up 8) | C }",
         }) {
        EXPECT_EQ(Checked(body).diags.all().size(), 1u) << body;
    }
}

TEST(Voicing, SharedNotesDoNotMove) {
    const auto midi = [](const char* symbol) {
        std::vector<int> out;
        for (const auto& p : fuga::theory::voicing(*fuga::theory::parse_chord(symbol))) {
            out.push_back(p.midi());
        }
        return out;
    };
    EXPECT_EQ(midi("C"), (std::vector<int>{48, 55, 60, 64}));       // C3, G3 C4 E4
    EXPECT_EQ(midi("Am"), (std::vector<int>{45, 57, 60, 64}));      // A2, A3 C4 E4
    EXPECT_EQ(midi("F"), (std::vector<int>{41, 57, 60, 65}));       // F2, A3 C4 F4
    EXPECT_EQ(midi("G7"), (std::vector<int>{43, 55, 59, 62, 65}));  // G2, G3 B3 D4 F4
}

TEST(Voicing, NotesStayInsideTheirWindows) {
    // The bass goes from E2 (40) to D#3 (51), the other notes from G3 (55) to F#4 (66).
    const auto midi = [](const char* symbol) {
        std::vector<int> out;
        for (const auto& p : fuga::theory::voicing(*fuga::theory::parse_chord(symbol))) {
            out.push_back(p.midi());
        }
        return out;
    };
    EXPECT_EQ(midi("E"), (std::vector<int>{40, 56, 59, 64}));   // E2, G#3 B3 E4
    EXPECT_EQ(midi("Eb"), (std::vector<int>{51, 55, 58, 63}));  // Eb3, G3 Bb3 Eb4
    EXPECT_EQ(midi("F#"), (std::vector<int>{42, 58, 61, 66}));  // F#2, A#3 C#4 F#4
}

TEST(Midi, ChordTrack) {
    const Checked c("chords { C r }");
    ASSERT_TRUE(c.diags.all().empty());
    const std::vector<std::uint8_t> file = fuga::backend::to_midi(c.score);
    EXPECT_EQ(file.at(11), 2);  // two tracks: the conductor and the chords
    const std::vector<std::uint8_t> expected{
        0x00, 0xFF, 0x03, 0x06, 'c', 'h', 'o', 'r', 'd', 's',  // track name
        0x00, 0xC0, 0,                                         // instrument: piano
        0x00, 0x90, 48,   55,                                  // C3 G3 C4 E4 start together
        0x00, 0x90, 55,   55,                                  //
        0x00, 0x90, 60,   55,                                  //
        0x00, 0x90, 64,   55,                                  //
        0x87, 0x40, 0x80, 48,   64,                            // and end after 960 ticks, a half
        0x00, 0x80, 55,   64,                                  //
        0x00, 0x80, 60,   64,                                  //
        0x00, 0x80, 64,   64,                                  //
        0x00, 0xFF, 0x2F, 0x00,                                // end of track
    };
    EXPECT_NE(std::search(file.begin(), file.end(), expected.begin(), expected.end()), file.end());
}

// --- non-chord-tone --------------------------------------------------------------

namespace {

/// @brief The non-chord-tone warnings of @p body, after a C major, 4/4 header.
std::vector<std::string> clashes(const std::string& body,
                                 const std::string& header = "time 4/4\n") {
    const Checked c(body, header);
    std::vector<std::string> out;
    for (const auto& d : c.diags.all()) {
        if (d.rule == "non-chord-tone") out.push_back(d.message);
    }
    return out;
}

}  // namespace

TEST(NonChordTone, FirstBeatOfABarIsChecked) {
    EXPECT_EQ(clashes("voice v { D4:1 }\nchords { C }"),
              std::vector<std::string>{"note D4 is not in the chord C (C E G)"});
}

TEST(NonChordTone, OtherBeatsAreFree) {
    // Passing notes (D4) and colours (A4, a sixth) away from the first beat.
    EXPECT_TRUE(clashes("voice v { E4:4 D4 C4 A4 }\nchords { C }").empty());
}

TEST(NonChordTone, ANewChordIsChecked) {
    EXPECT_EQ(clashes("voice v { C4:2 C4 }\nchords { C G }"),
              std::vector<std::string>{"note C4 is not in the chord G (G B D)"});
    EXPECT_TRUE(clashes("voice v { C4:2 D4 }\nchords { C G }").empty());
}

TEST(NonChordTone, TheSameChordAgainIsNotANewOne) {
    EXPECT_TRUE(clashes("voice v { C4:2 D4 }\nchords { C:2 C }").empty());
}

TEST(NonChordTone, ATiedNoteIsASuspension) {
    EXPECT_TRUE(clashes("voice v { C4:1~ | C4:2 B3 }\nchords { C | G }").empty());
}

TEST(NonChordTone, NotesAreComparedBySound) {
    EXPECT_TRUE(clashes("voice v { B#3:1 }\nchords { C }").empty());
}

TEST(NonChordTone, APickupShiftsTheBeats) {
    // Bar 2 starts after the pickup, at 1/4: its D4 is checked, the D4 on beat 3 is not.
    const Checked c("voice v { C4 | D4:4 E4 D4 }\nchords { r | C }", "time 3/4\npickup 1/4\n");
    ASSERT_EQ(c.count("non-chord-tone"), 1);
    EXPECT_EQ(c.diags.all().front().loc.column, 16u);  // the first D4
}

TEST(NonChordTone, NothingWithoutChords) { EXPECT_TRUE(clashes("voice v { D4:1 }").empty()); }

TEST(NonChordTone, TheFirstBeatFollowsTheTimeSignature) {
    // After a bar of 4/4, the bars of 3/4 start at 1 and 7/4: only the D4 of bar 3 is on
    // a first beat. Counted in 4/4, it would fall on the fourth beat of bar 2.
    EXPECT_EQ(clashes("voice v { C4:1 | time 3/4 E4:4 D4 E4 | D4:2. }\nchords { C | C | C }"),
              std::vector<std::string>{"note D4 is not in the chord C (C E G)"});
}

TEST(NonChordTone, MovedNoteShowsHowItIsWritten) {
    EXPECT_EQ(clashes("phrase p { C4:1 }\nvoice v { p(up 2) }\nchords { C }"),
              std::vector<std::string>{"note D4 (written C4) is not in the chord C (C E G)"});
}

TEST(NonChordTone, ABassOutsideTheChordIsNamed) {
    EXPECT_EQ(clashes("voice v { B4:1 | D4:1 }\nchords { F/G | C/E }"),
              (std::vector<std::string>{"note B4 is not in the chord F/G (F A C, G in the bass)",
                                        "note D4 is not in the chord C/E (C E G)"}));
}

// --- harmonic analysis -----------------------------------------------------------

TEST(Analysis, BarByBarInTheKeyOfThePiece) {
    const Checked c("chords { C | F G7 | Am:4. Am Am:4 | r:2 E7 }");
    ASSERT_TRUE(c.diags.all().empty());
    const auto bars = fuga::sema::analyze_harmony(c.score);
    ASSERT_EQ(bars.size(), 4u);
    EXPECT_EQ(bars[1].bar, 2u);
    EXPECT_EQ(bars[1].chords, (std::vector<std::string>{"F", "G7"}));
    EXPECT_EQ(bars[1].numerals, (std::vector<std::string>{"IV", "V7"}));
    EXPECT_EQ(bars[2].chords, std::vector<std::string>{"Am"});  // played again: listed once
    EXPECT_EQ(bars[3].chords, (std::vector<std::string>{"r", "E7"}));
    EXPECT_EQ(bars[3].numerals, (std::vector<std::string>{"-", "V7/vi"}));
}

TEST(Analysis, UsesTheKeyOfThePiece) {
    // The same chords: V7/vi and vi in C major, V7 and i in A minor.
    const fuga::test::Checked major("key C major\ntime 4/4\nchords { E7 | Am }");
    const fuga::test::Checked minor("key A minor\ntime 4/4\nchords { E7 | Am }");
    const auto in_c = fuga::sema::analyze_harmony(major.score);
    const auto in_a = fuga::sema::analyze_harmony(minor.score);
    ASSERT_EQ(in_c.size(), 2u);
    ASSERT_EQ(in_a.size(), 2u);
    EXPECT_EQ(in_c[0].numerals.front() + " " + in_c[1].numerals.front(), "V7/vi vi");
    EXPECT_EQ(in_a[0].numerals.front() + " " + in_a[1].numerals.front(), "V7 i");
}

TEST(Analysis, EachBarInItsKey) {
    // The same E7: V7/vi in C major, and V7 once the music is in A minor.
    const Checked c("chords { E7 | Am | key A minor E7 | Am }");
    ASSERT_TRUE(c.diags.all().empty());
    const auto bars = fuga::sema::analyze_harmony(c.score);
    ASSERT_EQ(bars.size(), 4u);
    EXPECT_EQ(bars[0].key, "C major");
    EXPECT_EQ(bars[0].numerals.front(), "V7/vi");
    EXPECT_EQ(bars[2].key, "A minor");
    EXPECT_EQ(bars[2].numerals.front(), "V7");
    EXPECT_EQ(bars[3].numerals.front(), "i");
}

TEST(Analysis, NothingWithoutChords) {
    const Checked c("voice v { C4:1 }");
    EXPECT_TRUE(fuga::sema::analyze_harmony(c.score).empty());
}

// --- styles ----------------------------------------------------------------------

TEST(Styles, JazzTakesTheTensionsOfAChord) {
    const std::string jazz = "time 4/4\nstyle jazz\n";
    EXPECT_TRUE(clashes("voice v { D5:1 | B4:1 }\nchords { C | Am }", jazz).empty());     // 9ths
    EXPECT_TRUE(clashes("voice v { F#5:1 | A5:1 }\nchords { C | C }", jazz).empty());     // #11, 13
    EXPECT_TRUE(clashes("voice v { Db5:1 | Ab5:1 }\nchords { C7 | C7 }", jazz).empty());  // b9 b13
    EXPECT_TRUE(clashes("voice v { F5:1 }\nchords { Dm }", jazz).empty());  // the 11 of a minor
}

TEST(Styles, JazzStillWarnsAboutWhatClashes) {
    // The natural 11 of a major chord clashes with its third: players avoid it.
    EXPECT_EQ(clashes("voice v { F5:1 }\nchords { C }", "time 4/4\nstyle jazz\n"),
              std::vector<std::string>{"note F5 is not in the chord C (C E G)"});
    // b9 is a tension of a dominant only.
    EXPECT_EQ(clashes("voice v { Db5:1 }\nchords { C }", "time 4/4\nstyle jazz\n").size(), 1u);
}

TEST(Styles, ClassicalIsTheDefault) {
    EXPECT_EQ(clashes("voice v { D5:1 }\nchords { C }").size(), 1u);
    EXPECT_EQ(clashes("voice v { D5:1 }\nchords { C }", "time 4/4\nstyle classical\n").size(), 1u);
}

TEST(Styles, FreeHasNoNonChordTones) {
    EXPECT_TRUE(clashes("voice v { F5:1 }\nchords { C }", "time 4/4\nstyle free\n").empty());
}

TEST(Styles, OnlyClassicalChecksParallelsAndCrossings) {
    const std::string body =
        "voice soprano { G4:2 A4 | C4:1 }\nvoice alto { C4:2 D4 | E4:1 }\n";  // fifths, crossing
    const Checked classical(body);
    EXPECT_EQ(classical.count("parallel-fifths"), 1);
    EXPECT_EQ(classical.count("voice-crossing"), 1);
    for (const char* style : {"jazz", "free"}) {
        const Checked c(body, std::string("time 4/4\nstyle ") + style + "\n");
        EXPECT_EQ(c.count("parallel-fifths"), 0) << style;
        EXPECT_EQ(c.count("voice-crossing"), 0) << style;
    }
}

TEST(Styles, RangeAndLengthAlwaysCount) {
    const Checked c("voice soprano { C3:1 }\nvoice alto { C4:1 | C4:1 }", "time 4/4\nstyle free\n");
    EXPECT_EQ(c.count("range"), 1);
    EXPECT_EQ(c.count("voice-length"), 1);
}

TEST(Styles, ErrorsAreTheSameInEveryStyle) {
    const Checked c("voice v { C4:2 }", "time 4/4\nstyle free\n");
    EXPECT_EQ(c.count("bar-length"), 1);
}

TEST(Chords, AnotherNoteInTheBass) {
    const Checked c("voice v on piano { E5:1 | G5:1 }\nchords { C/E | F/G }");
    EXPECT_TRUE(c.diags.all().empty());  // the G over F/G is its bass: not a clash
    EXPECT_EQ(c.timeline(), "C/E@0 F/G@1");
    const auto bars = fuga::sema::analyze_harmony(c.score);
    ASSERT_EQ(bars.size(), 2u);
    EXPECT_EQ(bars[0].chords.front() + " " + bars[0].numerals.front(), "C/E I/3");
    EXPECT_EQ(bars[1].numerals.front(), "IV/5");
}

TEST(Chords, BassMistakes) {
    EXPECT_EQ(Checked("chords { C/ }").only(),
              "syntax: expected a bass note after '/' (e.g. C/E), found '}'");
    EXPECT_EQ(Checked("chords { C/Em }").only(), "unknown-chord: unknown chord 'C/Em'");
    EXPECT_EQ(Checked("chords { C | /E F }").only(),
              "syntax: a '/' and a bass note come right after a chord: C/E");
}
