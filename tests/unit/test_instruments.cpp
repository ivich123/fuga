/// @file test_instruments.cpp
/// @brief Unit tests for the instruments: table, parser, rules and MIDI.

#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "fuga/backend/midi.hpp"
#include "fuga/sema/checks.hpp"
#include "fuga/syntax/parser.hpp"
#include "fuga/theory/drums.hpp"
#include "fuga/theory/instrument.hpp"
#include "helpers.hpp"

namespace {

/// @brief Checks @p body after a C major, 4/4 header. It may have errors.
struct Checked : fuga::test::Checked {
    explicit Checked(const std::string& body)
        : fuga::test::Checked("key C major\ntime 4/4\n" + body, fuga::test::Syntax::MayFail) {}
};

/// @brief The program of every track of a MIDI file that has one.
std::vector<int> programs(const fuga::ast::Score& score) {
    std::vector<int> out;
    const std::vector<std::uint8_t> file = fuga::backend::to_midi(score);
    for (std::size_t i = 3; i + 1 < file.size(); ++i) {
        // The program change comes right after the name, with no time in between.
        if (file[i - 1] == 0 && (file[i] & 0xF0) == 0xC0 && file[i + 2] == 0) {
            out.push_back(file[i + 1]);
        }
    }
    return out;
}

}  // namespace

TEST(Instruments, TableIsConsistent) {
    std::set<std::string_view> names;
    for (const auto& instrument : fuga::theory::instruments()) {
        EXPECT_TRUE(names.insert(instrument.name).second) << instrument.name << " is repeated";
        EXPECT_LT(instrument.low.midi(), instrument.high.midi()) << instrument.name;
        EXPECT_LT(instrument.program, 128) << instrument.name;
        // The name can be written in a file.
        Checked c("voice v on " + std::string(instrument.name) + " { r:1 }");
        EXPECT_EQ(c.rules(), "") << instrument.name;
    }
    EXPECT_EQ(fuga::theory::find_instrument("kazoo"), nullptr);
}

TEST(Instruments, AreParsed) {
    const Checked c("voice a on trumpet { C4:1 }\nvoice b { C4:1 }\nchords on guitar { C }");
    ASSERT_EQ(c.rules(), "");
    EXPECT_EQ(c.score.voices.at(0).instrument.name, "trumpet");
    EXPECT_TRUE(c.score.voices.at(1).is_choral());
    EXPECT_EQ(c.score.chords->instrument.name, "guitar");
}

TEST(Instruments, OnIsNotReserved) {
    const Checked c("phrase on { C4:1 }\nvoice on on piano { on | on(up 8) }\nvoice x { on | on }");
    EXPECT_EQ(c.rules(), "");
}

TEST(Instruments, MistakesAreReportedOnce) {
    EXPECT_EQ(Checked("voice a on { C4:1 }").rules(), "syntax");
    EXPECT_EQ(Checked("voice a in piano { C4:1 }").rules(), "syntax");
    EXPECT_EQ(Checked("voice a on kazoo { C1:1 }").rules(), "unknown-instrument");
    EXPECT_EQ(Checked("chords on kazoo { C }").rules(), "unknown-instrument");
}

TEST(Instruments, RangeIsThatOfTheInstrument) {
    EXPECT_EQ(Checked("voice bass { E1:1 }").rules(), "range");
    EXPECT_EQ(Checked("voice bass on bass { E1:1 }").rules(), "");
    const Checked c("voice v on bass { D1:1 }");
    ASSERT_EQ(c.rules(), "range");
    EXPECT_EQ(c.diags.all()[0].message,
              "note D1 is below the range of the instrument 'bass' (E1 to G4)");
}

TEST(Instruments, ChoralRulesNeedTwoChoirVoices) {
    const std::string top = " { C5:2 D5 }\n";
    const std::string low = " { F4:2 G4 }\n";
    EXPECT_EQ(Checked("voice a" + top + "voice b" + low).rules(), "parallel-fifths");
    EXPECT_EQ(Checked("voice a on flute" + top + "voice b" + low).rules(), "");
    EXPECT_EQ(Checked("voice a on flute" + top + "voice b on violin" + low).rules(), "");
    const std::string crossed = " { E4:1 }\nvoice alto { G4:1 }";
    EXPECT_EQ(Checked("voice soprano" + crossed).rules(), "voice-crossing");
    EXPECT_EQ(Checked("voice soprano on violin" + crossed).rules(), "");
}

TEST(Instruments, SetTheMidiProgram) {
    const Checked c(
        "voice a on trumpet { C4:1 }\nvoice b on bass { C2:1 }\nvoice c { C4:1 }\n"
        "chords on guitar { C }");
    EXPECT_EQ(programs(c.score), (std::vector<int>{56, 33, 52, 25}));
    const Checked plain("voice c { C4:1 }\nchords { C }");
    EXPECT_EQ(programs(plain.score), (std::vector<int>{52, 0}));
}

// --- Drums -----------------------------------------------------------------------

TEST(Drums, TheKitHasItsGeneralMidiKeys) {
    EXPECT_EQ(fuga::theory::find_drum("kick")->key, 36);
    EXPECT_EQ(fuga::theory::find_drum("snare")->key, 38);
    EXPECT_EQ(fuga::theory::find_drum("hat")->key, 42);
    EXPECT_EQ(fuga::theory::find_drum("floor")->key, 43);
    EXPECT_EQ(fuga::theory::find_drum("tom3"), nullptr);
    EXPECT_EQ(fuga::theory::drums().size(), 17u);
}

TEST(Drums, UnknownDrum) {
    const Checked c("pattern p { kik x x }\nvoice v { C4:1 }");
    EXPECT_EQ(c.rules(), "unknown-drum");
    EXPECT_NE(c.diags.all().at(0).message.find("unknown drum 'kik' (expected kick, snare"),
              std::string::npos);
}

TEST(Drums, OnlyAVoiceCanBeOnDrums) {
    EXPECT_EQ(Checked("pattern p { hat x }\nvoice v on drums { p }").rules(), "");
    EXPECT_EQ(Checked("chords on drums { C }").only(),
              "unknown-instrument: the chords cannot be played on drums");
}

TEST(Drums, AVoiceOnDrumsHasItsLength) {
    const Checked c("pattern p { hat x }\nvoice d on drums { p * 2 }\nvoice v on piano { C4:1 }");
    EXPECT_EQ(c.count("voice-length"), 1);  // the piano is a bar short
    EXPECT_EQ(c.count("range"), 0);         // and drums have no range to check
}
