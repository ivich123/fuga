/// @file test_parser.cpp
/// @brief Unit tests for the value decoders and the parser.

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "fuga/syntax/parser.hpp"
#include "helpers.hpp"

using fuga::ast::EventKind;
using fuga::ast::Mode;

namespace {

/// @brief A minimal valid header, to prepend to voice-only test inputs.
constexpr std::string_view kHeader = "key C major\ntime 4/4\n";

using fuga::test::Parsed;

}  // namespace

// --- Parser: valid input --------------------------------------------------------

TEST(Parser, HeaderIsDecoded) {
    Parsed p("key Bb minor\ntime 3/4\nvoice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.key.tonic.letter, 'B');
    EXPECT_EQ(p.score.key.tonic.alter, -1);
    EXPECT_EQ(p.score.key.mode, Mode::Minor);
    EXPECT_EQ(p.score.time.beats, 3u);
    EXPECT_EQ(p.score.time.beat_unit, 4);
}

TEST(Parser, VoicesAndBars) {
    Parsed p(std::string(kHeader) +
             "voice soprano { E5 D5 C5 B4 | C5:1 }\n"
             "voice bass    { A2 G2 F2 G2 | C3:1 | }\n");  // trailing bar line allowed
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.voices.size(), 2u);
    EXPECT_EQ(p.score.voices[0].name, "soprano");
    EXPECT_EQ(p.score.voices[1].name, "bass");
    EXPECT_EQ(p.score.voices[0].bars.size(), 2u);
    EXPECT_EQ(p.score.voices[1].bars.size(), 2u);
    EXPECT_EQ(p.score.voices[0].bars[0].events.size(), 4u);
}

TEST(Parser, StickyDurationIsResolved) {
    Parsed p(std::string(kHeader) + "voice s { C4 D4:8 E4 F4:2. G4 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& events = p.score.voices.at(0).bars.at(0).events;
    ASSERT_EQ(events.size(), 5u);
    EXPECT_EQ(events[0].value.denominator, 4);  // default: quarter
    EXPECT_EQ(events[1].value.denominator, 8);
    EXPECT_EQ(events[2].value.denominator, 8);  // inherited
    EXPECT_EQ(events[3].value.denominator, 2);
    EXPECT_TRUE(events[3].value.dotted);
    EXPECT_TRUE(events[4].value.dotted);  // inherited, dot included
}

TEST(Parser, TripletIsInheritedUntilTheNextDuration) {
    Parsed p(std::string(kHeader) + "voice s { C4:8t D4 E4 F4:4 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& events = p.score.voices.at(0).bars.at(0).events;
    ASSERT_EQ(events.size(), 4u);
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_EQ(events[i].value.denominator, 8) << i;
        EXPECT_TRUE(events[i].value.triplet) << i;
    }
    EXPECT_EQ(events[3].value.denominator, 4);
    EXPECT_FALSE(events[3].value.triplet);  // ":4" ends the triplet
}

TEST(Parser, StickyDurationIsPerVoice) {
    Parsed p(std::string(kHeader) + "voice a { C4:8 } voice b { C3 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(1).bars.at(0).events.at(0).value.denominator, 4);
}

TEST(Parser, Rests) {
    Parsed p(std::string(kHeader) + "voice s { r:2 C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& events = p.score.voices.at(0).bars.at(0).events;
    EXPECT_EQ(events.at(0).kind, EventKind::Rest);
    EXPECT_EQ(events.at(1).kind, EventKind::Note);
    EXPECT_EQ(events.at(1).value.denominator, 2);  // the rest's duration sticks
}

// --- Parser: errors and recovery ---------------------------------------------------

TEST(Parser, InvalidDurationKeepsPreviousValue) {
    Parsed p(std::string(kHeader) + "voice s { C4:8 D4:3 E4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "syntax");
    const auto& events = p.score.voices.at(0).bars.at(0).events;
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[1].value.denominator, 8);
    EXPECT_EQ(events[2].value.denominator, 8);
}

TEST(Parser, KeyWithOctaveIsAnError) {
    Parsed p("key C4 major\ntime 4/4\nvoice s { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.size(), 1u);  // recovers and still parses the voice
}

TEST(Parser, InvalidBeatUnit) {
    Parsed p("key C major\ntime 4/3\nvoice s { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

TEST(Parser, EmptyBarIsAnError) {
    Parsed p(std::string(kHeader) + "voice s { C4 | | D4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "empty bar");
}

TEST(Parser, MissingCloseBraceRecoversAtNextVoice) {
    Parsed p(std::string(kHeader) + "voice a { C4\nvoice b { D4 }");
    EXPECT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.score.voices.size(), 2u);
}

TEST(Parser, ReportsSeveralErrorsInOneRun) {
    Parsed p(std::string(kHeader) + "voice s { C4 x D4:3 H E4 }");
    EXPECT_EQ(p.diags.all().size(), 3u);  // 'x', ':3' and 'H'
}

TEST(Parser, NoVoicesIsAnError) {
    Parsed p{std::string(kHeader)};  // braces: avoids the "most vexing parse"
    EXPECT_TRUE(p.diags.has_errors());
}
TEST(Parser, LeadingZerosAreAnError) {
    Parsed p("key C major\ntime 04/4\nvoice s { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
    Parsed q("key C major\ntime 4/04\nvoice s { C4 }");
    EXPECT_TRUE(q.diags.has_errors());
}

TEST(Parser, DuplicateVoiceIsAnError) {
    Parsed p(std::string(kHeader) + "voice s { C4 }\nvoice t { D4 }\nvoice s { E4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "duplicate-voice");
    EXPECT_EQ(p.diags.all()[0].loc.line, 5u);
    EXPECT_EQ(p.diags.all()[0].message, "voice 's' is already declared at line 3");
    ASSERT_EQ(p.score.voices.size(), 2u);  // the first one is kept
    EXPECT_EQ(p.score.voices[0].bars.at(0).events.at(0).pitch.pc.letter, 'C');
}

TEST(Parser, TempoIsOptional) {
    Parsed p(std::string(kHeader) + "voice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_FALSE(p.score.tempo.has_value());
}

TEST(Parser, TempoIsDecoded) {
    Parsed p("key C major\ntime 4/4\ntempo 72\nvoice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_TRUE(p.score.tempo.has_value());
    EXPECT_EQ(p.score.tempo->bpm, 72u);
    EXPECT_EQ(p.score.tempo->loc.line, 3u);
}

TEST(Parser, InvalidTempoIsAnError) {
    for (const char* tempo : {"tempo 0", "tempo 401", "tempo 080", "tempo", "tempo fast"}) {
        Parsed p(std::string("key C major\ntime 4/4\n") + tempo + "\nvoice s { C4 }");
        EXPECT_TRUE(p.diags.has_errors()) << tempo;
        EXPECT_EQ(p.score.voices.size(), 1u) << tempo;  // recovers at the voice
    }
}

TEST(Parser, TempoMustFollowTime) {
    Parsed p("key C major\ntempo 80\ntime 4/4\nvoice s { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

TEST(Parser, TempoIsAReservedWord) {
    Parsed p(std::string(kHeader) + "voice tempo { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

TEST(Parser, TiesAreDecoded) {
    Parsed p(std::string(kHeader) + "voice s { C4:2~ C4 | D4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& events = p.score.voices.at(0).bars.at(0).events;
    ASSERT_EQ(events.size(), 2u);
    EXPECT_TRUE(events[0].tied);
    EXPECT_FALSE(events[1].tied);
    EXPECT_EQ(events[1].value.denominator, 2);  // the sticky duration goes through the tie
}

TEST(Parser, TieCanCrossABarLine) {
    Parsed p(std::string(kHeader) + "voice s { C4:1~ | C4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_TRUE(p.score.voices.at(0).bars.at(0).events.at(0).tied);
}

TEST(Parser, TiedRestIsAnError) {
    Parsed p(std::string(kHeader) + "voice s { r:2~ r:2 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "a rest cannot be tied");
}

TEST(Parser, PickupIsOptional) {
    Parsed p(std::string(kHeader) + "voice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_FALSE(p.score.pickup.has_value());
}

TEST(Parser, PickupIsDecoded) {
    Parsed p("key C major\ntime 3/4\npickup 3/8\ntempo 80\nvoice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_TRUE(p.score.pickup.has_value());
    EXPECT_EQ(p.score.pickup->beats, 3u);
    EXPECT_EQ(p.score.pickup->beat_unit, 8);
    EXPECT_EQ(p.score.pickup->loc.line, 3u);
    EXPECT_TRUE(p.score.tempo.has_value());  // the tempo line may follow
}

TEST(Parser, InvalidPickupIsAnError) {
    for (const char* pickup :
         {"pickup 0/4", "pickup 65/4", "pickup 1/5", "pickup 1", "pickup /4", "pickup"}) {
        Parsed p(std::string(kHeader) + pickup + "\nvoice s { C4 }");
        EXPECT_EQ(p.diags.all().size(), 1u) << pickup;
        EXPECT_FALSE(p.score.pickup.has_value()) << pickup;
        EXPECT_EQ(p.score.voices.size(), 1u) << pickup;  // recovers without a tempo line
    }
}

TEST(Parser, PickupMustComeBeforeTempo) {
    Parsed p(std::string(kHeader) + "tempo 80\npickup 1/4\nvoice s { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

TEST(Parser, HeaderErrorsDoNotHideTheNextLines) {
    Parsed p("key C major\ntime 3/5\npickup 1/5\ntempo 500\nvoice s { C4 }");
    ASSERT_EQ(p.diags.all().size(), 3u);  // one per header line
    EXPECT_EQ(p.diags.all()[0].loc.line, 2u);
    EXPECT_EQ(p.diags.all()[1].loc.line, 3u);
    EXPECT_EQ(p.diags.all()[2].loc.line, 4u);
    EXPECT_EQ(p.score.voices.size(), 1u);
}

TEST(Parser, PickupIsAReservedWord) {
    Parsed p(std::string(kHeader) + "voice pickup { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

// --- Parser: phrases ----------------------------------------------------------------

TEST(Parser, PhrasesAreDecoded) {
    Parsed p(std::string(kHeader) +
             "phrase ground { C3:2 G2 | A2 F2 | }\n"
             "phrase ending { C3:1 }\n"
             "voice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.phrases.size(), 2u);
    EXPECT_EQ(p.score.phrases[0].name, "ground");
    EXPECT_EQ(p.score.phrases[0].bars.size(), 2u);
    EXPECT_EQ(p.score.phrases[0].loc.line, 3u);
    EXPECT_EQ(p.score.phrases[1].name, "ending");
    EXPECT_EQ(p.score.voices.size(), 1u);  // a phrase is not a voice
}

TEST(Parser, PhrasesMayGoBetweenVoices) {
    Parsed p(std::string(kHeader) + "voice a { C4 }\nphrase x { D4 }\nvoice b { E4 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.phrases.size(), 1u);
    EXPECT_EQ(p.score.voices.size(), 2u);
}

TEST(Parser, DuplicatePhraseIsAnError) {
    Parsed p(std::string(kHeader) + "phrase x { C4 }\nphrase x { D4 }\nvoice s { C4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "duplicate-phrase");
    EXPECT_EQ(p.diags.all()[0].message, "phrase 'x' is already declared at line 3");
    EXPECT_EQ(p.diags.all()[0].loc.line, 4u);
}

TEST(Parser, PhraseAndVoiceMayShareAName) {
    Parsed p(std::string(kHeader) + "phrase bass { C4 }\nvoice bass { C4 }");
    EXPECT_FALSE(p.diags.has_errors());
}

TEST(Parser, EmptyPhraseIsAnError) {
    Parsed p(std::string(kHeader) + "phrase x { }\nvoice s { C4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "phrase 'x' has no notes");
}

TEST(Parser, MissingCloseBraceRecoversAtNextPhrase) {
    Parsed p(std::string(kHeader) + "voice a { C4\nphrase x { D4\nvoice b { E4 }");
    EXPECT_EQ(p.diags.all().size(), 2u);
    EXPECT_EQ(p.score.voices.size(), 2u);
    EXPECT_EQ(p.score.phrases.size(), 1u);
}

TEST(Parser, HeaderErrorsDoNotSkipPhrases) {
    for (const char* header : {"key H major\ntime 4/4\n", "key C major\ntime 4/5\n",
                               "key C major\ntime 4/4\npickup 1/5\n",
                               "key C major\ntime 4/4\ntempo 500\n", "key H major\n"}) {
        Parsed p(std::string(header) + "phrase x { D4 }\nvoice s { C4 }");
        EXPECT_TRUE(p.diags.has_errors()) << header;
        EXPECT_EQ(p.score.phrases.size(), 1u) << header;
    }
}

TEST(Parser, PhraseIsAReservedWord) {
    Parsed p(std::string(kHeader) + "voice phrase { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

// --- Parser: phrase calls -----------------------------------------------------------

TEST(Parser, CallIsReplacedByTheBarsOfThePhrase) {
    Parsed p(std::string(kHeader) +
             "phrase x { C4:1 | D4 }\n"
             "voice s { x | E4:1 | x }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_EQ(bars.size(), 5u);
    const std::string letters = "CDECD";
    for (std::size_t i = 0; i < bars.size(); ++i) {
        EXPECT_EQ(bars[i].events.at(0).pitch.pc.letter, letters[i]) << i;
    }
    EXPECT_EQ(bars[0].loc.line, 3u);  // where the notes are written, not the call
}

TEST(Parser, PhrasesDoNotShareStickyDurations) {
    // x starts with a quarter note, although the voice was in half notes; and
    // after the call the voice is still in half notes, although x ended in eighths.
    Parsed p(std::string(kHeader) + "phrase x { C4 D4:8 }\nvoice s { E4:2 | x | F4 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_EQ(bars.size(), 3u);
    EXPECT_EQ(bars[1].events.at(0).value.denominator, 4);
    EXPECT_EQ(bars[2].events.at(0).value.denominator, 2);
}

TEST(Parser, PhrasesMayCallEarlierPhrases) {
    Parsed p(std::string(kHeader) + "phrase a { C4 }\nphrase b { a | D4 | a }\nvoice s { b | b }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(0).bars.size(), 6u);
}

TEST(Parser, UnknownPhraseIsReportedOnce) {
    for (const char* source : {"voice s { x }", "voice s { C4 | x | D4 }", "voice s { x(up 8) }"}) {
        Parsed p(std::string(kHeader) + source);
        ASSERT_EQ(p.diags.all().size(), 1u) << source;
        EXPECT_EQ(p.diags.all()[0].rule, "unknown-phrase") << source;
    }
}

TEST(Parser, PhrasesMayBeCalledBeforeTheyAreWritten) {
    Parsed p(std::string(kHeader) + "voice s { y | x }\nphrase y { x | x }\nphrase x { C4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(0).bars.size(), 3u);
}

TEST(Parser, PhrasesCannotCallThemselves) {
    for (const auto& [source, path] : {
             std::pair{"phrase x { x }", "x -> x"},
             std::pair{"phrase a { C4 | b }\nphrase b { a }", "a -> b -> a"},
             std::pair{"phrase a { b }\nphrase b { c(up 8) }\nphrase c { D4 | b }", "b -> c -> b"},
         }) {
        Parsed p(std::string(kHeader) + source + "\nvoice s { C4 }");
        ASSERT_EQ(p.diags.all().size(), 1u) << source;
        EXPECT_EQ(p.diags.all()[0].rule, "recursive-phrase") << source;
        EXPECT_NE(p.diags.all()[0].message.find(path), std::string::npos)
            << p.diags.all()[0].message;
    }
}

TEST(Parser, ExpansionHasALimit) {
    // Each phrase calls the previous one twice: 2^20 bars.
    std::string source = std::string(kHeader) + "phrase a0 { C4:1 }\n";
    for (int i = 1; i <= 20; ++i) {
        source += "phrase a" + std::to_string(i) + " { a" + std::to_string(i - 1) + " | a" +
                  std::to_string(i - 1) + " }\n";
    }
    Parsed p(source + "voice s { a20 }");
    ASSERT_FALSE(p.diags.all().empty());
    EXPECT_EQ(p.diags.all()[0].rule, "too-many-bars");
    EXPECT_LE(p.score.voices.at(0).bars.size(), 10'000u);
}

TEST(Parser, LowercaseNoteIsASingleError) {
    for (const char* body : {"c4 D4 E4", "D4 c4 E4", "D4 E4 c4"}) {
        Parsed p(std::string(kHeader) + "voice s { " + body + " }");
        EXPECT_EQ(p.diags.all().size(), 1u) << body;
    }
    Parsed p(std::string(kHeader) + "voice s { bb3 D4 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "notes are written in uppercase: 'Bb3', not 'bb3'");
}

TEST(Parser, CallsTakeWholeBars) {
    for (const char* body : {"x C4", "C4 x", "x x"}) {
        Parsed p(std::string(kHeader) + "phrase x { C4 }\nvoice s { " + body + " }");
        ASSERT_EQ(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message.substr(0, 12), "expected '|'") << body;
    }
}

// --- Parser: transposed calls ---------------------------------------------------------

TEST(Parser, CallsCanMoveAPhraseAnOctave) {
    Parsed p(std::string(kHeader) +
             "phrase x { F#4:8t r Bb4 }\n"
             "voice s { x(up 8) | x(down 8) | x }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_EQ(bars.size(), 3u);
    const int octaves[] = {5, 3, 4};  // the last call is not moved by the others
    for (std::size_t i = 0; i < bars.size(); ++i) {
        ASSERT_EQ(bars[i].events.size(), 3u);
        EXPECT_EQ(bars[i].events[0].pitch.octave, octaves[i]) << i;
        EXPECT_EQ(bars[i].events[0].pitch.pc.letter, 'F') << i;
        EXPECT_EQ(bars[i].events[0].pitch.pc.alter, 1) << i;
        EXPECT_TRUE(bars[i].events[0].value.triplet) << i;
        EXPECT_EQ(bars[i].events[1].kind, EventKind::Rest) << i;
        EXPECT_EQ(bars[i].events[2].pitch.octave, octaves[i]) << i;
    }
}

TEST(Parser, MovedNoteKeepsHowItIsWritten) {
    const Parsed p(std::string(kHeader) + "phrase x { G4:1 }\nvoice s { x(down 8) | x }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.octave, 3);
    ASSERT_TRUE(bars.at(0).events.at(0).written.has_value());
    EXPECT_EQ(bars.at(0).events.at(0).written->octave, 4);
    EXPECT_FALSE(bars.at(1).events.at(0).written.has_value());  // a call that does not move
}

TEST(Parser, NotesMovedTwiceKeepTheFirstWritten) {
    const Parsed p(std::string(kHeader) +
                   "phrase a { C4:1 }\nphrase b { a(up 8) }\nvoice s { b(up 8) }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& ev = p.score.voices.at(0).bars.at(0).events.at(0);
    EXPECT_EQ(ev.pitch.octave, 6);
    ASSERT_TRUE(ev.written.has_value());
    EXPECT_EQ(ev.written->octave, 4);  // as written in phrase a
}

TEST(Parser, TranspositionsAddUp) {
    Parsed p(std::string(kHeader) +
             "phrase a { C4 }\nphrase b { a(up 8) }\nvoice s { b(up 8) | b(down 8) }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.octave, 6);
    EXPECT_EQ(bars.at(1).events.at(0).pitch.octave, 4);
}

TEST(Parser, UpAndDownAreNotReserved) {
    Parsed p(std::string(kHeader) + "phrase down { C4 }\nvoice up { down(down 8) | down }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(0).bars.size(), 2u);
}

TEST(Parser, BadTranspositionIsASingleError) {
    for (const char* call : {"x(down 0)", "x(down)", "x(8)", "x(left 8)", "x()", "x(up 08)",
                             "x(up 1)", "x(up 99)", "x(up 8", "x(up 8 8)", "y(up 8)"}) {
        Parsed p(std::string(kHeader) + "phrase x { C4 }\nvoice s { " + call + " | D4 }");
        EXPECT_EQ(p.diags.all().size(), 1u) << call;
        EXPECT_EQ(p.score.voices.size(), 1u) << call;
    }
}

TEST(Parser, TranspositionMustStayInTheOctaves) {
    Parsed low(std::string(kHeader) + "phrase x { C0 D0 }\nvoice s { x(down 8) }");
    ASSERT_EQ(low.diags.all().size(), 1u);
    EXPECT_EQ(low.diags.all()[0].loc.line, 4u);  // the call
    Parsed high(std::string(kHeader) + "phrase x { C9 }\nvoice s { x(up 8) }");
    EXPECT_TRUE(high.diags.has_errors());
}

TEST(Parser, TranspositionUsesTheKeyOfTheScore) {
    Parsed p("key D major\ntime 4/4\nphrase x { D4 E4 }\nvoice s { x(up 3) | x(down 2) }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.letter, 'F');
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.alter, 1);
    EXPECT_EQ(bars.at(0).events.at(1).pitch.pc.letter, 'G');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.letter, 'C');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.alter, 1);
}

TEST(Parser, TranspositionUsesTheKeyWhereItSounds) {
    // D5 three steps up is F5 in C major, and F#5 once the music is in D major.
    const Parsed p(
        std::string(kHeader) + "phrase x { D5:1 }\nvoice s { x(up 3) | key D major x(up 3) }",
        fuga::test::Syntax::Valid);
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.alter, 0);
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.letter, 'F');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.alter, 1);
    EXPECT_EQ(bars.at(1).events.at(0).written->pc.letter, 'D');  // as written
}

TEST(Parser, TranspositionsInsidePhrasesUseTheKeyWhereTheySound) {
    // One step in phrase b, and one more in the call: E5, then F#5 in D major.
    const Parsed p(std::string(kHeader) +
                       "phrase a { D5:1 }\nphrase b { a(up 2) }\n"
                       "voice s { b | key D major b(up 2) }",
                   fuga::test::Syntax::Valid);
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.letter, 'E');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.letter, 'F');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.alter, 1);
}

TEST(Parser, ATranspositionTooFarIsReportedOncePerCall) {
    const Parsed p(std::string(kHeader) + "phrase x { C9:2 D9 }\nvoice s { x(up 8) | x(up 8) }");
    ASSERT_EQ(p.diags.all().size(), 2u);  // one for each call, not for each note
    EXPECT_EQ(p.diags.all()[0].message,
              "phrase 'x' cannot be moved that far (a note would leave the octaves 0 to 9, or "
              "need three sharps or flats)");
    EXPECT_EQ(p.diags.all()[1].loc.column, 21u);
}

TEST(Parser, ExactIntervalsMoveTheSameInAnyKey) {
    // A major second up, in E major: D5 F#5 G5 become E5 G#5 A5, all in the key.
    const Parsed p(std::string(kHeader) +
                       "phrase x { D5:4 F#5 G5:2 }\n"
                       "voice s { key E major x(up major 2) | x(down minor 3) | x(up perfect 5) }",
                   fuga::test::Syntax::Valid);
    const auto text = [&](std::size_t bar) {
        std::string out;
        for (const auto& ev : p.score.voices.at(0).bars.at(bar).events) {
            out += ev.pitch.pc.letter;
            out += ev.pitch.pc.alter > 0 ? "#" : ev.pitch.pc.alter < 0 ? "b" : "";
            out += std::to_string(ev.pitch.octave) + " ";
        }
        return out;
    };
    EXPECT_EQ(text(0), "E5 G#5 A5 ");
    EXPECT_EQ(text(1), "B4 D#5 E5 ");
    EXPECT_EQ(text(2), "A5 C#6 D6 ");
    EXPECT_EQ(p.score.voices.at(0).bars.at(0).events.at(0).written->pc.letter, 'D');
}

TEST(Parser, MovesAlongTheScaleAndExactOnesKeepTheirOrder) {
    // In C major: one step up the scale (E4 to F4), then a major second (F4 to G4). The
    // other way round, E4 to F#4 and then a step of the scale to G#4.
    const Parsed p(std::string(kHeader) +
                       "phrase a { E4:1 }\nphrase b { a(up 2) }\nphrase c { a(up major 2) }\n"
                       "voice s { b(up major 2) | c(up 2) }",
                   fuga::test::Syntax::Valid);
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.letter, 'G');
    EXPECT_EQ(bars.at(0).events.at(0).pitch.pc.alter, 0);
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.letter, 'G');
    EXPECT_EQ(bars.at(1).events.at(0).pitch.pc.alter, 1);
}

TEST(Parser, ExactIntervalMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"x(up major 5)", "5 is a perfect interval, not major: (up perfect 5)"},
        {"x(down perfect 3)", "3 is a major or minor interval, not perfect: (down major 3)"},
        {"x(up minor 8)", "8 is a perfect interval, not minor: (up perfect 8)"},
        {"x(up major)", "expected an interval (e.g. 8, an octave), found ')'"},
        {"x(up major 1)", "invalid interval '1' (expected 2 to 70; 8 is an octave)"},
    };
    for (const auto& [call, message] : cases) {
        const Parsed p(std::string(kHeader) + "phrase x { C4:1 }\nvoice s { " + call + " | D4:1 }");
        ASSERT_EQ(p.diags.all().size(), 1u) << call;
        EXPECT_EQ(p.diags.all()[0].message, message) << call;
    }
    const Parsed drums(std::string(kHeader) +
                       "pattern p { kick x }\nvoice d on drums { p(up major 2) }");
    EXPECT_EQ(drums.only(), "syntax: drums cannot be moved up or down");
}

// --- key and time changes -----------------------------------------------------

TEST(Parser, KeyAndTimeChangesStartABar) {
    const Parsed p(
        std::string(kHeader) +
            "phrase tune { E5:2. D5:4 }\n"
            "voice v { C4:1 | key D major D4:1 | time 3/4 @p D4:2. | key G major tune }\n"
            "chords { C | key D major D | time 3/4 Bb | C }",
        fuga::test::Syntax::Valid);
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_TRUE(bars[1].events[0].key.has_value());
    EXPECT_EQ(bars[1].events[0].key->tonic.letter, 'D');
    EXPECT_EQ(bars[1].events[0].key->loc.column, 18u);  // at `key`
    ASSERT_TRUE(bars[2].events[0].time.has_value());
    EXPECT_EQ(bars[2].events[0].time->beats, 3u);
    EXPECT_EQ(bars[2].events[0].dynamic, fuga::ast::Dynamic::P);  // with a dynamic, too
    EXPECT_EQ(bars[3].events[0].key->tonic.letter, 'G');          // carried into the call
    const auto& chords = p.score.chords->bars;
    EXPECT_EQ(chords[1].events[0].key->tonic.letter, 'D');  // `D` is a chord, and a key here
    EXPECT_EQ(chords[1].events[0].symbol, "D");
    EXPECT_EQ(chords[2].events[0].time->beats, 3u);
}

TEST(Parser, KeyAndTimeMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"voice v { C4:2 key D major D4 }",
         "a new key goes at the start of a bar, before its first note or chord"},
        {"voice v { C4:2 time 3/4 D4 }",
         "a new time signature goes at the start of a bar, before its first note or chord"},
        {"chords { C key D major D }",
         "a new key goes at the start of a bar, before its first note or chord"},
        {"voice v { key D major key E minor C4:1 }", "two keys in a row: a bar starts with one"},
        {"voice v { time 3/4 time 2/4 C4:2. }",
         "two time signatures in a row: a bar starts with one"},
        {"voice v { C4:1 | key D major }",
         "a new key is followed by a note, a rest, a chord or a call, not by the end"},
        {"voice v { C4:1 | time 3/4 }",
         "a new time signature is followed by a note, a rest, a chord or a call, not by the end"},
        {"voice v { key d major C4:1 }",
         "expected a key note without octave (e.g. C, F#, Bb), found 'd'"},
        {"pattern p {\n  key D major\n  kick x x x x\n}\nvoice d on drums { p }",
         "a pattern has no key: write it in the voice that plays it"},
        {"pattern p {\n  time 3/4\n  kick x x x\n}\nvoice d on drums { p }",
         "a pattern has no time signature: it fills the bar where it is played, so write it in "
         "the voice that plays it"},
    };
    for (const auto& [body, message] : cases) {
        const Parsed p(std::string(kHeader) + body);
        ASSERT_GE(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message, message) << body;
    }
}

TEST(Parser, ChangesAreFoundByBarInEveryPart) {
    const Parsed p(std::string(kHeader) +
                       "voice a { C4:1 | key D major D4:1 | D4:1 | D4:2. }\n"
                       "voice b { C3:1 | key D major D3:1 | key D major D3:1 | time 3/4 D3:2. }\n"
                       "chords { C | D | D | key C major C }",
                   fuga::test::Syntax::Valid);
    // The same key written twice counts once, and so does one that does not change it.
    ASSERT_EQ(p.score.key_changes.size(), 2u);
    EXPECT_EQ(p.score.key_changes[0].bar, 1u);
    EXPECT_EQ(p.score.key_changes[0].key.tonic.letter, 'D');
    EXPECT_EQ(p.score.key_changes[1].bar, 3u);  // the chords go back to C
    ASSERT_EQ(p.score.time_changes.size(), 1u);
    EXPECT_EQ(p.score.time_changes[0].bar, 3u);
    EXPECT_EQ(fuga::ast::key_at(p.score, 0).tonic.letter, 'C');
    EXPECT_EQ(fuga::ast::key_at(p.score, 1).tonic.letter, 'D');
    EXPECT_EQ(fuga::ast::key_at(p.score, 9).tonic.letter, 'C');
    EXPECT_EQ(fuga::ast::time_at(p.score, 2).beats, 4u);
    EXPECT_EQ(fuga::ast::time_at(p.score, 3).beats, 3u);
}

TEST(Parser, PartsMustAgreeOnTheKeyAndTimeOfABar) {
    const Parsed p(std::string(kHeader) +
                   "voice a { C4:1 | key D major time 3/4 D4:2. }\n"
                   "voice b { C4:1 | key E minor time 2/4 E4:2 }");
    ASSERT_EQ(p.diags.all().size(), 2u);
    EXPECT_EQ(p.diags.all()[0].rule, "key-change");
    EXPECT_EQ(p.diags.all()[0].message,
              "key E minor at the same bar as key D major (line 3): the piece has one key at a "
              "time");
    EXPECT_EQ(p.diags.all()[1].rule, "time-change");
    EXPECT_EQ(p.diags.all()[1].message,
              "time 2/4 at the same bar as time 3/4 (line 3): the piece has one time signature "
              "at a time");
    EXPECT_EQ(fuga::ast::key_at(p.score, 1).tonic.letter, 'D');  // the first one counts
}

TEST(Parser, PatternsFillTheBarWhereTheyArePlayed) {
    const Parsed p(std::string(kHeader) +
                       "pattern beat { kick x x x x }\n"
                       "voice d on drums { beat | time 3/4 @p beat | time 6/8 beat }",
                   fuga::test::Syntax::Valid);
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_EQ(bars.size(), 3u);
    EXPECT_EQ(bars[0].events.size(), 4u);  // four quarter rests
    ASSERT_EQ(bars[1].events.size(), 3u);  // three
    EXPECT_EQ(bars[1].events[0].value.denominator, 4u);
    EXPECT_EQ(bars[1].events[0].dynamic, fuga::ast::Dynamic::P);  // what was written stays
    ASSERT_EQ(bars[2].events.size(), 6u);                         // six eighths
    EXPECT_EQ(bars[2].events[0].value.denominator, 8u);
    EXPECT_EQ(p.score.voices.at(0).hits.size(), 12u);  // the same four hits in each bar
}

// --- use ----------------------------------------------------------------------

TEST(Parser, UseLinesComeFirst) {
    Parsed p(std::string("use \"lib/a.fuga\"\nuse \"b.fuga\"\n") + std::string(kHeader) +
             "voice s { C4 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.uses.size(), 2u);             // in the order they are written
    EXPECT_EQ(p.score.uses[0].path, "lib/a.fuga");  // without the quotes
    EXPECT_EQ(p.score.uses[0].loc.line, 1u);
    EXPECT_EQ(p.score.uses[0].loc.column, 1u);  // at the keyword, not at the string
    EXPECT_EQ(p.score.uses[1].path, "b.fuga");
    EXPECT_EQ(p.score.uses[1].loc.line, 2u);
}

TEST(Parser, UseNeedsAFileName) {
    for (const char* use : {"use 42", "use \"\"", "use"}) {
        Parsed p(std::string(use) + "\n" + std::string(kHeader) + "voice s { C4 }");
        ASSERT_EQ(p.diags.all().size(), 1u) << use;  // the header after it is still read
        EXPECT_EQ(p.diags.all()[0].rule, "syntax") << use;
        EXPECT_TRUE(p.score.uses.empty()) << use;
        EXPECT_EQ(p.score.voices.size(), 1u) << use;
    }
}

TEST(Parser, UseAfterTheHeaderIsAnErrorButIsKept) {
    Parsed p(std::string(kHeader) + "voice s { C4 }\nuse \"lib/a.fuga\"");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "misplaced-use");
    EXPECT_EQ(p.diags.all()[0].loc.line, 4u);
    ASSERT_EQ(p.score.uses.size(), 1u);  // still used, so its phrases are not unknown
    EXPECT_EQ(p.score.uses[0].path, "lib/a.fuga");
}

TEST(Parser, MisplacedUseWithoutAFileNameRecovers) {
    Parsed p(std::string(kHeader) + "use 7\nvoice s { C4 }");
    ASSERT_EQ(p.diags.all().size(), 2u);  // misplaced, and no file name
    EXPECT_EQ(p.diags.all()[0].rule, "misplaced-use");
    EXPECT_EQ(p.diags.all()[1].rule, "syntax");
    EXPECT_EQ(p.score.voices.size(), 1u);
}

TEST(Parser, UseIsAReservedWord) {
    Parsed p(std::string(kHeader) + "voice use { C4 }");
    EXPECT_TRUE(p.diags.has_errors());
}

TEST(Parser, ParseFileLeavesTheCalls) {
    // The phrase may be in a file this one uses, so a call to it is not an error yet.
    const std::string text = std::string(kHeader) + "voice s { riff | C4:1 }";
    fuga::DiagnosticEngine diags;
    fuga::Parser parser(text, diags);
    const fuga::ast::Score score = parser.parse_file(fuga::FileKind::Piece);
    EXPECT_FALSE(diags.has_errors());
    ASSERT_EQ(score.voices.size(), 1u);
    ASSERT_EQ(score.voices[0].parts.size(), 2u);
    EXPECT_TRUE(std::holds_alternative<fuga::ast::Call>(score.voices[0].parts[0]));
    EXPECT_TRUE(score.voices[0].bars.empty());  // only expand() fills them
}

// --- Libraries ----------------------------------------------------------------

namespace {

/// @brief Parses @p source as a library: a file that a piece uses.
struct Library {
    explicit Library(std::string source) : text(std::move(source)) {
        fuga::Parser parser(text, diags);
        score = parser.parse_file(fuga::FileKind::Library);
    }
    std::string text;
    fuga::DiagnosticEngine diags;
    fuga::ast::Score score;
};

}  // namespace

TEST(Library, HasNoHeader) {
    Library lib("use \"other.fuga\"\nphrase riff { C3:1 }\nprogression verse { C | G7 }");
    EXPECT_FALSE(lib.diags.has_errors());
    EXPECT_EQ(lib.score.uses.size(), 1u);
    EXPECT_EQ(lib.score.phrases.size(), 1u);
    EXPECT_EQ(lib.score.progressions.size(), 1u);
}

TEST(Library, CanBeEmpty) {
    Library lib("// nothing yet\n");
    EXPECT_FALSE(lib.diags.has_errors());
}

TEST(Library, VoiceIsNotALibrary) {
    Library lib("phrase riff { C3:1 }\n\nvoice bass { riff | C3:1 }\nphrase end { G2:1 }");
    ASSERT_EQ(lib.diags.all().size(), 1u);
    const auto& d = lib.diags.all()[0];
    EXPECT_EQ(d.rule, "not-a-library");
    EXPECT_EQ(d.loc.line, 3u);  // at the voice, not at what follows it
    EXPECT_EQ(d.message, "a used file can only declare phrases and progressions, not 'voice'");
    EXPECT_TRUE(lib.score.voices.empty());    // dropped
    EXPECT_EQ(lib.score.phrases.size(), 2u);  // the rest of the file is still read
}

TEST(Library, ChordsAreNotALibrary) {
    Library lib("chords { C | G7 }");
    ASSERT_EQ(lib.diags.all().size(), 1u);
    EXPECT_EQ(lib.diags.all()[0].rule, "not-a-library");
    EXPECT_FALSE(lib.score.chords.has_value());
}

TEST(Library, HeaderIsNotALibrary) {
    for (const char* line : {"key C major", "time 4/4", "tempo 90", "pickup 1/4"}) {
        Library lib(std::string(line) + "\nphrase riff { C3:1 }");
        ASSERT_EQ(lib.diags.all().size(), 1u) << line;
        EXPECT_EQ(lib.diags.all()[0].rule, "not-a-library") << line;
        EXPECT_EQ(lib.diags.all()[0].loc.line, 1u) << line;
        EXPECT_EQ(lib.score.phrases.size(), 1u) << line;  // skipped up to the phrase
    }
}

TEST(Library, WholeHeaderIsOneError) {
    Library lib("key C major\ntime 4/4\nphrase riff { C3:1 }");
    EXPECT_EQ(lib.diags.all().size(), 1u);  // time is skipped with key
}

TEST(Library, HeaderAloneEnds) {
    // The keyword is not a declaration, so skipping always moves on: no endless loop.
    Library lib("key C major");
    EXPECT_EQ(lib.diags.all().size(), 1u);
}

TEST(Library, PieceStillNeedsItsHeader) {
    const std::string text = "phrase riff { C3:1 }";
    fuga::DiagnosticEngine diags;
    fuga::Parser parser(text, diags);
    parser.parse_file(fuga::FileKind::Piece);
    EXPECT_TRUE(diags.has_errors());
}

// --- Repeats ------------------------------------------------------------------

TEST(Parser, RepeatedCallIsCalledAgain) {
    const Parsed p(std::string(kHeader) + "phrase g { C4:1 }\nvoice v { g * 3 | g(up 3) * 2 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.voices[0].bars.size(), 5u);
    EXPECT_EQ(p.score.voices[0].bars[2].events[0].pitch.pc.letter, 'C');
    EXPECT_EQ(p.score.voices[0].bars[3].events[0].pitch.pc.letter, 'E');  // a third up
    EXPECT_EQ(p.score.voices[0].bars[4].events[0].pitch.pc.letter, 'E');
}

TEST(Parser, RepeatedBarIsCopied) {
    const Parsed p(std::string(kHeader) + "voice v { C4:4 D4 E4 F4 * 2 | r:1 * 3 | G4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices[0].bars;
    ASSERT_EQ(bars.size(), 6u);
    EXPECT_EQ(bars[1].events.size(), 4u);
    EXPECT_EQ(bars[1].loc.column, bars[0].loc.column);  // copies share their place
    EXPECT_EQ(bars[4].events[0].kind, EventKind::Rest);
}

TEST(Parser, StickyDurationGoesOnAfterARepeat) {
    const Parsed p(std::string(kHeader) + "voice v { C4:8 D4 E4 F4 G4 A4 B4 C5 * 2 | D5 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices[0].bars.at(2).events.at(0).value.denominator, 8);
}

TEST(Parser, BadRepeatKeepsThePartOnce) {
    for (const char* repeat : {"*", "* 0", "* 04", "* x"}) {
        const Parsed p(std::string(kHeader) + "voice v { C4:1 " + repeat + " }");
        ASSERT_EQ(p.diags.all().size(), 1u) << repeat;
        EXPECT_EQ(p.diags.all()[0].rule, "syntax") << repeat;
        EXPECT_EQ(p.score.voices[0].bars.size(), 1u) << repeat;
    }
}

TEST(Parser, TooManyRepeats) {
    const Parsed p(std::string(kHeader) + "voice v { C4:1 * 10001 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "too-many-bars");
    EXPECT_EQ(p.score.voices[0].bars.size(), 1u);  // not copied ten thousand times
}

TEST(Parser, NothingToRepeat) {
    const Parsed p(std::string(kHeader) + "voice v { C4:1 | * 3 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "nothing to repeat before '*'");
}

TEST(Parser, ARepeatEndsThePart) {
    const Parsed p(std::string(kHeader) + "voice v { C4:1 * 2 D4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "expected '|' after the repeated bar, found 'D4'");
    const Parsed q(std::string(kHeader) + "phrase g { C4:1 }\nvoice v { g * 2 D4:1 }");
    ASSERT_EQ(q.diags.all().size(), 1u);
    EXPECT_EQ(q.diags.all()[0].message, "expected '|' after phrase 'g', found 'D4'");
}

// --- Voices from other files ----------------------------------------------------

namespace {

/// @brief Parses @p source as a file of parts: voices that a piece takes with `from`.
struct PartsFile {
    explicit PartsFile(std::string source) : text(std::move(source)) {
        fuga::Parser parser(text, diags);
        score = parser.parse_file(fuga::FileKind::Parts);
    }
    std::string text;
    fuga::DiagnosticEngine diags;
    fuga::ast::Score score;
};

}  // namespace

TEST(Parser, VoiceFromAFile) {
    const Parsed p(std::string(kHeader) + "voice bass from \"parts/bass.fuga\"");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.voices.size(), 1u);
    ASSERT_TRUE(p.score.voices[0].from.has_value());
    EXPECT_EQ(p.score.voices[0].from->path, "parts/bass.fuga");
    EXPECT_EQ(p.score.voices[0].from->loc.column, 12u);  // at `from`
    EXPECT_TRUE(p.score.voices[0].parts.empty());        // the loader fills them in
}

TEST(Parser, FromIsNotReserved) {
    const Parsed p(std::string(kHeader) + "phrase from { C4:1 }\nvoice v { from }");
    EXPECT_FALSE(p.diags.has_errors());
}

TEST(Parser, InstrumentOfAVoiceFromAFileIsInThatFile) {
    const Parsed p(std::string(kHeader) + "voice bass on piano from \"bass.fuga\"");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message,
              "the instrument of a voice from another file is written in that file");
    ASSERT_TRUE(p.score.voices.at(0).from.has_value());  // still taken from the file
}

TEST(Parser, FromNeedsAFileName) {
    const Parsed p(std::string(kHeader) + "voice bass from 42\nvoice v { C4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "syntax");
    EXPECT_EQ(p.score.voices.size(), 1u);  // the next voice is read
}

TEST(PartsFile, HasVoicesAndPhrasesButNoHeader) {
    const PartsFile f("use \"lib.fuga\"\nphrase walk { C2:1 }\nvoice bass on bass { walk }");
    EXPECT_FALSE(f.diags.has_errors());
    EXPECT_EQ(f.score.voices.size(), 1u);
    EXPECT_EQ(f.score.phrases.size(), 1u);
}

TEST(PartsFile, OnlyThePieceHasAHeaderAndChords) {
    for (const char* line : {"key C major", "time 4/4", "chords { C }"}) {
        const PartsFile f(std::string(line) + "\nvoice x { C4:1 }");
        ASSERT_EQ(f.diags.all().size(), 1u) << line;
        EXPECT_EQ(f.diags.all()[0].rule, "not-a-part") << line;
        EXPECT_EQ(f.score.voices.size(), 1u) << line;
    }
}

TEST(PartsFile, CannotTakeVoicesFromOthers) {
    const PartsFile f("voice x from \"other.fuga\"");
    ASSERT_EQ(f.diags.all().size(), 1u);
    EXPECT_EQ(f.diags.all()[0].rule, "not-a-part");
}

// --- Modes ----------------------------------------------------------------------

TEST(Parser, KeysInEveryMode) {
    for (const char* mode :
         {"major", "minor", "dorian", "phrygian", "lydian", "mixolydian", "locrian"}) {
        const Parsed p(std::string("key D ") + mode + "\ntime 4/4\nvoice v { D4:1 }");
        EXPECT_FALSE(p.diags.has_errors()) << mode;
        EXPECT_EQ(fuga::ast::to_string(p.score.key.mode), mode);
    }
}

TEST(Parser, ModesAreNotReserved) {
    const Parsed p(std::string(kHeader) + "phrase dorian { C4:1 }\nvoice lydian { dorian }");
    EXPECT_FALSE(p.diags.has_errors());
}

TEST(Parser, UnknownModeIsAnError) {
    const Parsed p("key C blues\ntime 4/4\nvoice v { C4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message,
              "expected a mode (major, minor, dorian, phrygian, lydian, mixolydian or locrian), "
              "found 'blues'");
}

// --- Styles ---------------------------------------------------------------------

TEST(Parser, StyleIsTheLastLineOfTheHeader) {
    for (const char* style : {"classical", "jazz", "free"}) {
        const Parsed p(std::string("key C major\ntime 4/4\ntempo 120\nstyle ") + style +
                       "\nvoice v { C4:1 }");
        EXPECT_FALSE(p.diags.has_errors()) << style;
        ASSERT_TRUE(p.score.style.has_value()) << style;
        EXPECT_EQ(fuga::ast::to_string(p.score.style->style), style);
        EXPECT_EQ(p.score.style->loc.line, 4u);
    }
}

TEST(Parser, WithoutAStyleItIsClassical) {
    const Parsed p(std::string(kHeader) + "voice v { C4:1 }");
    EXPECT_FALSE(p.score.style.has_value());
    EXPECT_EQ(fuga::ast::style_of(p.score), fuga::ast::Style::Classical);
}

TEST(Parser, UnknownStyleIsAnError) {
    const Parsed p("key C major\ntime 4/4\nstyle rock\nvoice v { C4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].message, "expected a style (classical, jazz or free), found 'rock'");
    EXPECT_EQ(p.score.voices.size(), 1u);  // the voice after it is read
}

TEST(Parser, BadTempoDoesNotHideTheStyle) {
    const Parsed p("key C major\ntime 4/4\ntempo 0\nstyle jazz\nvoice v { C4:1 }");
    EXPECT_EQ(p.diags.all().size(), 1u);
    ASSERT_TRUE(p.score.style.has_value());
    EXPECT_EQ(p.score.style->style, fuga::ast::Style::Jazz);
}

TEST(Library, StyleIsNotALibrary) {
    Library lib("style jazz\nphrase riff { C3:1 }");
    ASSERT_EQ(lib.diags.all().size(), 1u);
    EXPECT_EQ(lib.diags.all()[0].rule, "not-a-library");
}

// --- Drum patterns -------------------------------------------------------------

TEST(Parser, PatternRowsAndCells) {
    const Parsed p(std::string(kHeader) +
                   "pattern rock {\n  hat x x X g | x x x x\n  kick x . . x | x . x .\n}\n"
                   "voice v { C4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    ASSERT_EQ(p.score.patterns.size(), 1u);
    const auto& pattern = p.score.patterns[0];
    EXPECT_EQ(pattern.name, "rock");
    ASSERT_EQ(pattern.rows.size(), 2u);
    EXPECT_EQ(pattern.rows[0].drum, "hat");
    ASSERT_EQ(pattern.rows[0].bars.size(), 2u);
    using fuga::ast::Hit;
    EXPECT_EQ(pattern.rows[0].bars[0],
              (std::vector<Hit>{Hit::Normal, Hit::Normal, Hit::Accent, Hit::Ghost}));
    EXPECT_EQ(pattern.rows[1].bars[1],
              (std::vector<Hit>{Hit::Normal, Hit::Rest, Hit::Normal, Hit::Rest}));
    EXPECT_EQ(pattern.rows[1].loc.line, 5u);
}

TEST(Parser, ABarCanHaveItsOwnCells) {
    // Eighths, then triplet eighths: every row agrees bar by bar.
    const Parsed p(std::string(kHeader) +
                   "pattern p { hat xxxxxxxx | xxxxxxxxxxxx\n kick x...x... | x.....x.....}\n"
                   "voice v { C4:1 }");
    EXPECT_FALSE(p.diags.has_errors());
}

TEST(Parser, ATrailingBarLineIsAllowed) {
    const Parsed p(std::string(kHeader) +
                   "pattern p { hat x x | x x |\n kick x . | x . | }\n"
                   "voice v { C4:1 }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.patterns.at(0).rows.at(0).bars.size(), 2u);
}

TEST(Parser, GridMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"pattern a { hat x x x x\n kick x x x }",
         "bar 1 of row 'kick' has 3 cells, but row 'hat' has 4"},
        {"pattern a { hat x x | x x\n kick x x }", "row 'kick' has 1 bar, but row 'hat' has 2"},
        {"pattern a { hat x | | x }", "row 'hat' has an empty bar"},
        {"pattern a { hat x x\n hat x x }", "row 'hat' is written twice in pattern 'a'"},
        {"pattern a { }", "pattern 'a' has no rows"},
        {"pattern a { x x | x x }", "expected the name of a drum (e.g. kick), found 'x'"},
    };
    for (const auto& [grid, message] : cases) {
        const Parsed p(std::string(kHeader) + grid + "\nvoice v { C4:1 }");
        ASSERT_EQ(p.diags.all().size(), 1u) << grid;  // one error, no more
        EXPECT_EQ(p.diags.all()[0].message, message) << grid;
        EXPECT_EQ(p.score.voices.size(), 1u) << grid;  // the voice after it is read
    }
}

TEST(Parser, DuplicatePattern) {
    const Parsed p(std::string(kHeader) +
                   "pattern a { hat x }\npattern a { kick x }\nvoice v { C4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);
    EXPECT_EQ(p.diags.all()[0].rule, "duplicate-pattern");
}

TEST(Parser, PatternIsAReservedWord) {
    const Parsed p(std::string(kHeader) + "voice pattern { C4:1 }");
    EXPECT_TRUE(p.diags.has_errors());
}

// --- Voices on drums ------------------------------------------------------------

TEST(Parser, AVoiceOnDrumsPlaysItsPatterns) {
    const Parsed p(std::string(kHeader) +
                   "pattern p { hat x x x x x x x x\n kick x . . . x . . . }\n"
                   "voice beat on drums { r:1 | p * 2 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& beat = p.score.voices.at(0);
    EXPECT_EQ(beat.bars.size(), 3u);   // the bar of rest and the pattern twice
    EXPECT_EQ(beat.hits.size(), 20u);  // (8 hats + 2 kicks) * 2
    const auto& first = beat.hits.front();
    EXPECT_EQ(first.bar, 1u);  // after the bar of rest
    EXPECT_EQ(first.cell, 0u);
    EXPECT_EQ(first.cells, 8u);
    EXPECT_EQ(first.drum, "hat");
    // The bars are rests that last a whole bar: four quarters in 4/4.
    EXPECT_EQ(beat.bars[1].events.size(), 4u);
    EXPECT_EQ(beat.bars[1].events[0].kind, EventKind::Rest);
}

TEST(Parser, VoicesOnDrumsAndTheirMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"voice d on drums { rok }", "unknown pattern 'rok'"},
        {"voice d on drums { C4:1 }", "a voice on drums plays patterns, not notes"},
        {"pattern p { hat x }\nvoice d on drums { p(up 2) }", "drums cannot be moved up or down"},
        {"pattern p { hat x }\nvoice v on piano { p }",
         "'p' is a drum pattern: only a voice on drums plays it, as in `voice beat on drums { p "
         "}`"},
    };
    for (const auto& [body, message] : cases) {
        const Parsed p(std::string(kHeader) + body);
        ASSERT_EQ(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message, message) << body;
    }
}

TEST(Parser, PhrasesCanGroupPatterns) {
    const Parsed p(std::string(kHeader) +
                   "pattern rock { hat x x x x }\npattern fill { snare x x x x }\n"
                   "phrase wait { r:1 }\n"
                   "phrase verse { rock * 3 | fill }\nphrase song { wait | verse * 2 }\n"
                   "voice beat on drums { song }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& beat = p.score.voices.at(0);
    EXPECT_EQ(beat.bars.size(), 9u);   // a bar of rest, then (3 + 1) * 2
    EXPECT_EQ(beat.hits.size(), 32u);  // 8 bars of 4 hits
    EXPECT_EQ(beat.hits.front().bar, 1u);
    EXPECT_EQ(beat.hits.back().drum, "snare");
    EXPECT_EQ(beat.hits.back().bar, 8u);
}

TEST(Parser, PhrasesOfDrumsAndTheirMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"pattern p { hat x }\nphrase a { p | b }\nphrase b { a }\nvoice d on drums { a }",
         "phrase 'a' calls itself: a -> b -> a"},
        {"pattern p { hat x }\nphrase a { p }\nvoice v on piano { a }",
         "'a' is a phrase of drums: only a voice on drums plays it, as in `voice beat on drums { "
         "a }`"},
        {"phrase tune { C4:1 }\nvoice d on drums { tune }",
         "a voice on drums plays patterns, not notes"},
        {"pattern p { hat x }\nphrase unused { p | nope }\nvoice v { C4:1 }",
         "unknown pattern 'nope'"},  // found even if no voice plays it
    };
    for (const auto& [body, message] : cases) {
        const Parsed p(std::string(kHeader) + body);
        ASSERT_EQ(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message, message) << body;
    }
}

TEST(Parser, ABarOfDrumsIsWhereItIsCalled) {
    // A pattern in a pickup is too long: the error is at the call, not at the pattern.
    const fuga::test::Checked c(
        "key C major\ntime 4/4\npickup 1/4\npattern p { hat x }\n"
        "voice d on drums { p | p }",
        fuga::test::Syntax::MayFail);
    ASSERT_EQ(c.count("bar-length"), 1);
    EXPECT_EQ(c.diags.all().front().loc.line, 5u);
    EXPECT_EQ(c.diags.all().front().loc.column, 20u);
}

// --- Dynamics -------------------------------------------------------------------

TEST(Parser, DynamicsGoWithWhatFollowsThem) {
    using fuga::ast::Dynamic;
    const Parsed p(std::string(kHeader) +
                   "phrase tune { C5:1 }\n"
                   "voice v { @p C4:2 D4 @f @cresc | E4:1 | @ff tune }\n"
                   "chords { @mp C | @dim F | @pp C }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_EQ(bars[0].events[0].dynamic, Dynamic::P);
    EXPECT_FALSE(bars[0].events[1].dynamic.has_value());
    EXPECT_EQ(bars[1].events[0].dynamic, Dynamic::F);  // across the bar line
    EXPECT_EQ(bars[1].events[0].change, Dynamic::Cresc);
    EXPECT_EQ(bars[2].events[0].dynamic, Dynamic::FF);  // carried into the call
    const auto& chords = p.score.chords->bars;
    EXPECT_EQ(chords[0].events[0].dynamic, Dynamic::MP);
    EXPECT_EQ(chords[1].events[0].change, Dynamic::Dim);
}

TEST(Parser, TheDynamicOfAPhraseWinsOverTheCall) {
    const Parsed p(std::string(kHeader) + "phrase tune { @p C5:1 }\nvoice v { @ff tune }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(0).bars.at(0).events.at(0).dynamic, fuga::ast::Dynamic::P);
}

TEST(Parser, DynamicMistakes) {
    const std::pair<const char*, const char*> cases[] = {
        {"voice v { @loud C4:1 }",
         "unknown dynamic '@loud' (expected @ppp, @pp, @p, @mp, @mf, @f, @ff, @fff, @cresc or "
         "@dim)"},
        {"voice v { @p @f C4:1 }",
         "two dynamics in a row: before a note, a rest, a chord or a call there can be a level "
         "and then @cresc or @dim"},
        {"voice v { @cresc @f C4:1 }",
         "two dynamics in a row: before a note, a rest, a chord or a call there can be a level "
         "and then @cresc or @dim"},
        {"voice v { C4:1 @f }",
         "a dynamic is followed by a note, a rest, a chord or a call, not by the end"},
    };
    for (const auto& [body, message] : cases) {
        const Parsed p(std::string(kHeader) + body);
        ASSERT_EQ(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message, message) << body;
    }
}

TEST(Parser, ADynamicDoesNotLeakIntoTheNextDeclaration) {
    const Parsed p(std::string(kHeader) + "voice a { C4:1 @f }\nvoice b { C4:1 }");
    ASSERT_EQ(p.diags.all().size(), 1u);  // reported once, at the end of a
    EXPECT_FALSE(p.score.voices.at(1).bars.at(0).events.at(0).dynamic.has_value());
}

// --- Tempo changes ----------------------------------------------------------------

TEST(Parser, TempoChangesGoWithWhatFollowsThem) {
    using fuga::ast::TempoChange;
    const Parsed p(std::string(kHeader) +
                   "phrase tail { E4:2 D4 | C4:1 }\n"
                   "voice v { C4:2 tempo 120 D4 | tempo rit tail | @p tempo 60 C4:1 }\n"
                   "chords { C | tempo 100 tempo accel F | C | tempo 140 G }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    EXPECT_FALSE(bars[0].events[0].tempo.has_value());
    ASSERT_TRUE(bars[0].events[1].tempo.has_value());
    EXPECT_EQ(bars[0].events[1].tempo->bpm, 120u);
    EXPECT_EQ(bars[0].events[1].tempo->loc.column, 16u);      // at `tempo`, not at the note
    ASSERT_TRUE(bars[1].events[0].tempo_change.has_value());  // carried into the call
    EXPECT_EQ(bars[1].events[0].tempo_change->change, TempoChange::Rit);
    EXPECT_FALSE(bars[2].events[0].tempo_change.has_value());  // only the first bar of it
    EXPECT_EQ(bars[3].events[0].tempo->bpm, 60u);
    EXPECT_EQ(bars[3].events[0].dynamic, fuga::ast::Dynamic::P);  // with a dynamic, too
    const auto& chords = p.score.chords->bars;
    EXPECT_EQ(chords[1].events[0].tempo->bpm, 100u);
    EXPECT_EQ(chords[1].events[0].tempo_change->change, TempoChange::Accel);
}

TEST(Parser, TheTempoOfAPhraseWinsOverTheCall) {
    const Parsed p(std::string(kHeader) +
                   "phrase tune { tempo 80 C5:1 }\nvoice v { tempo 120 tune }");
    ASSERT_FALSE(p.diags.has_errors());
    EXPECT_EQ(p.score.voices.at(0).bars.at(0).events.at(0).tempo->bpm, 80u);
}

TEST(Parser, TempoMistakes) {
    const char* const twice =
        "two tempos in a row: before a note, a rest, a chord or a call there can be a tempo and "
        "then rit or accel";
    const std::pair<const char*, const char*> cases[] = {
        {"voice v { tempo fast C4:1 }",
         "expected a tempo in beats per minute, rit or accel after 'tempo', found 'fast'"},
        {"voice v { tempo 0 C4:1 }", "invalid tempo '0' (expected 1 to 400)"},
        {"voice v { tempo 90 tempo 80 C4:1 }", twice},
        {"voice v { tempo rit tempo 80 C4:1 }", twice},
        {"voice v { tempo rit tempo accel C4:1 }", twice},
        {"chords { tempo 90 tempo 80 C }", twice},
        {"voice v { C4:1 tempo 90 }",
         "a tempo is followed by a note, a rest, a chord or a call, not by the end"},
        {"pattern p {\n  tempo 120\n  kick x x x x\n}\nvoice d on drums { p }",
         "a pattern has no tempo: write it in the voice that plays it"},
    };
    for (const auto& [body, message] : cases) {
        const Parsed p(std::string(kHeader) + body, fuga::test::Syntax::MayFail);
        ASSERT_EQ(p.diags.all().size(), 1u) << body;
        EXPECT_EQ(p.diags.all()[0].message, message) << body;
    }
}

TEST(Parser, WhatComesBeforeARepeatedCallGoesOnItsFirstCopy) {
    const Parsed p(std::string(kHeader) +
                   "phrase t { C4:1 }\nprogression v { C }\n"
                   "voice a { @cresc tempo rit t * 2 }\nchords { @p tempo 120 v * 2 }");
    ASSERT_FALSE(p.diags.has_errors());
    const auto& bars = p.score.voices.at(0).bars;
    ASSERT_EQ(bars.size(), 2u);
    EXPECT_TRUE(bars[0].events[0].change.has_value());
    EXPECT_TRUE(bars[0].events[0].tempo_change.has_value());
    EXPECT_FALSE(bars[1].events[0].change.has_value());
    EXPECT_FALSE(bars[1].events[0].tempo_change.has_value());
    const auto& chords = p.score.chords->bars;
    ASSERT_EQ(chords.size(), 2u);
    EXPECT_TRUE(chords[0].events[0].dynamic.has_value());
    EXPECT_TRUE(chords[0].events[0].tempo.has_value());
    EXPECT_FALSE(chords[1].events[0].dynamic.has_value());
    EXPECT_FALSE(chords[1].events[0].tempo.has_value());
}

TEST(Parser, ATempoDoesNotLeakIntoTheNextDeclaration) {
    const Parsed p(std::string(kHeader) + "voice a { C4:1 tempo 90 }\nvoice b { C4:1 }",
                   fuga::test::Syntax::MayFail);
    ASSERT_EQ(p.diags.all().size(), 1u);  // reported once, at the end of a
    EXPECT_FALSE(p.score.voices.at(1).bars.at(0).events.at(0).tempo.has_value());
}
