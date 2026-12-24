/// @file test_midi.cpp
/// @brief Unit tests for the MIDI backend.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fuga/backend/midi.hpp"
#include "fuga/syntax/key.hpp"
#include "fuga/syntax/parser.hpp"
#include "helpers.hpp"

using Bytes = std::vector<std::uint8_t>;

namespace {

/// @brief Parses @p source (valid syntax) and compiles it to MIDI.
struct Compiled : fuga::test::Parsed {
    explicit Compiled(std::string source, const fuga::backend::MidiOptions& options = {})
        : Parsed(std::move(source), fuga::test::Syntax::Valid),
          bytes(fuga::backend::to_midi(score, options)) {}

    /// @brief Splits the file into chunks and returns the data of chunk @p n
    ///        (0 is the header, 1 the conductor track, 2 the first voice...).
    [[nodiscard]] Bytes chunk(std::size_t n) const {
        std::size_t pos = 0;
        for (std::size_t i = 0; pos + 8 <= bytes.size(); ++i) {
            const std::size_t len = (std::size_t{bytes[pos + 4]} << 24) |
                                    (std::size_t{bytes[pos + 5]} << 16) |
                                    (std::size_t{bytes[pos + 6]} << 8) | bytes[pos + 7];
            if (i == n)
                return Bytes(bytes.begin() + static_cast<long>(pos + 8),
                             bytes.begin() + static_cast<long>(pos + 8 + len));
            pos += 8 + len;
        }
        return {};
    }

    Bytes bytes;
};

/// @brief Parses a key signature line and returns its MIDI fifths.
std::optional<int> fifths(const std::string& key) {
    Compiled c{"key " + key + "\ntime 4/4\nvoice s { C4:1 }"};
    return fuga::key_signature_fifths(c.score.key);
}

}  // namespace

// --- Variable-length quantities ---------------------------------------------------------------

TEST(Vlq, KnownValues) {
    using fuga::backend::encode_vlq;
    EXPECT_EQ(encode_vlq(0), (Bytes{0x00}));
    EXPECT_EQ(encode_vlq(127), (Bytes{0x7F}));
    EXPECT_EQ(encode_vlq(128), (Bytes{0x81, 0x00}));
    EXPECT_EQ(encode_vlq(480), (Bytes{0x83, 0x60}));
    EXPECT_EQ(encode_vlq(0x0FFFFFFF), (Bytes{0xFF, 0xFF, 0xFF, 0x7F}));
}

// --- Key signatures
// -------------------------------------------------------------------------------

TEST(KeySignature, CircleOfFifths) {
    EXPECT_EQ(fifths("C major"), 0);
    EXPECT_EQ(fifths("G major"), 1);
    EXPECT_EQ(fifths("F major"), -1);
    EXPECT_EQ(fifths("F# major"), 6);
    EXPECT_EQ(fifths("Eb major"), -3);
    EXPECT_EQ(fifths("A minor"), 0);
    EXPECT_EQ(fifths("E minor"), 1);
    EXPECT_EQ(fifths("Bb minor"), -5);
}

TEST(KeySignature, TooManyAccidentals) {
    EXPECT_EQ(fifths("G# major"), std::nullopt);  // would need 8 sharps
    EXPECT_EQ(fifths("Fb major"), std::nullopt);  // would need 8 flats
}

// --- File structure
// -------------------------------------------------------------------------------

TEST(Midi, Header) {
    Compiled c{"key C major\ntime 4/4\nvoice a { C5:1 }\nvoice b { C3:1 }"};
    ASSERT_GE(c.bytes.size(), 14u);
    EXPECT_EQ(std::string(c.bytes.begin(), c.bytes.begin() + 4), "MThd");
    // Length 6, format 1, 3 tracks (conductor + 2 voices), 480 ticks per quarter.
    EXPECT_EQ(Bytes(c.bytes.begin() + 4, c.bytes.begin() + 14),
              (Bytes{0, 0, 0, 6, 0, 1, 0, 3, 0x01, 0xE0}));
}

TEST(Midi, ConductorTrack) {
    Compiled c{"key G major\ntime 3/4\nvoice s { C4:2. }"};
    const Bytes expected{
        0x00, 0xFF, 0x51, 0x03, 0x0A, 0x2C, 0x2A,     // tempo: 666666 us per quarter (90 bpm)
        0x00, 0xFF, 0x58, 0x04, 3,    2,    24,   8,  // time 3/4 (4 = 2^2)
        0x00, 0xFF, 0x59, 0x02, 1,    0,              // key: 1 sharp, major
        0x00, 0xFF, 0x2F, 0x00,                       // end of track
    };
    EXPECT_EQ(c.chunk(1), expected);
}

TEST(Midi, NotesAndRests) {
    Compiled c{"key C major\ntime 4/4\nvoice s { C4:4 r D4:2 }"};
    const Bytes expected{
        0x00, 0xFF, 0x03, 0x01, 's',  // track name
        0x00, 0xC0, 52,               // instrument: Choir Aahs, channel 0
        0x00, 0x90, 60,   80,         // C4 on
        0x83, 0x60, 0x80, 60,   64,   // C4 off after 480 ticks (a quarter)
        0x83, 0x60, 0x90, 62,   80,   // D4 on after the 480-tick rest
        0x87, 0x40, 0x80, 62,   64,   // D4 off after 960 ticks (a half)
        0x00, 0xFF, 0x2F, 0x00,       // end of track
    };
    EXPECT_EQ(c.chunk(2), expected);
}

TEST(Midi, DottedValues) {
    Compiled c{"key C major\ntime 4/4\nvoice s { C4:8. D4:16 }"};
    const Bytes track = c.chunk(2);
    // C4 off comes 360 ticks (0x82 0x68) after it starts: a dotted eighth.
    const Bytes c4_off{0x82, 0x68, 0x80, 60, 64};
    EXPECT_NE(std::search(track.begin(), track.end(), c4_off.begin(), c4_off.end()), track.end());
}

TEST(Midi, Triplets) {
    Compiled c{"key C major\ntime 2/4\nvoice s { C4:8t D4 E4 F4:4 }"};
    const Bytes expected{
        0x00, 0xFF, 0x03, 0x01, 's',  // track name
        0x00, 0xC0, 52,               // instrument
        0x00, 0x90, 60,   80,         // C4 on
        0x81, 0x20, 0x80, 60,   64,   // C4 off after 160 ticks (a third of a quarter)
        0x00, 0x90, 62,   80,         // D4
        0x81, 0x20, 0x80, 62,   64,   //
        0x00, 0x90, 64,   80,         // E4
        0x81, 0x20, 0x80, 64,   64,   //
        0x00, 0x90, 65,   80,         // F4, right on the second beat
        0x83, 0x60, 0x80, 65,   64,   // F4 off after a normal quarter
        0x00, 0xFF, 0x2F, 0x00,       // end of track
    };
    EXPECT_EQ(c.chunk(2), expected);
}

TEST(Midi, TrailingRestDelaysTheEndOfTrack) {
    Compiled c{"key C major\ntime 4/4\nvoice s { C4:2 r:2 }"};
    const Bytes track = c.chunk(2);
    const Bytes end{0x87, 0x40, 0xFF, 0x2F, 0x00};  // end after the 960-tick rest
    ASSERT_GE(track.size(), end.size());
    EXPECT_EQ(Bytes(track.end() - 5, track.end()), end);
}

TEST(Midi, EachVoiceHasItsOwnChannel) {
    Compiled c{"key C major\ntime 4/4\nvoice a { C5:1 }\nvoice b { C3:1 }"};
    const Bytes second = c.chunk(3);
    ASSERT_GE(second.size(), 8u);
    EXPECT_EQ(second[6], 0xC1);  // program change on channel 1
}
// --- Tempo
// ----------------------------------------------------------------------------------------

namespace {

/// @brief The tempo event bytes at the start of the conductor track.
Bytes tempo_event(const Compiled& c) {
    const Bytes conductor = c.chunk(1);
    return Bytes(conductor.begin(), conductor.begin() + 7);
}

}  // namespace

TEST(Midi, TempoComesFromTheScore) {
    Compiled c{"key C major\ntime 4/4\ntempo 120\nvoice s { C4:1 }"};
    // 120 bpm = 500000 us per quarter = 0x07A120.
    EXPECT_EQ(tempo_event(c), (Bytes{0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20}));
}

TEST(Midi, TempoOptionOverridesTheScore) {
    fuga::backend::MidiOptions options;
    options.tempo_bpm = 60;
    Compiled c{"key C major\ntime 4/4\ntempo 120\nvoice s { C4:1 }", options};
    // 60 bpm = 1000000 us per quarter = 0x0F4240.
    EXPECT_EQ(tempo_event(c), (Bytes{0x00, 0xFF, 0x51, 0x03, 0x0F, 0x42, 0x40}));
}

// --- Ties
// -----------------------------------------------------------------------------------------

TEST(Midi, TiedNotesBecomeOneNote) {
    Compiled c{"key C major\ntime 4/4\nvoice s { C4:2~ C4:4 D4:4 }"};
    const Bytes expected{
        0x00, 0xFF, 0x03, 0x01, 's',  // track name
        0x00, 0xC0, 52,               // instrument
        0x00, 0x90, 60,   80,         // C4 on
        0x8B, 0x20, 0x80, 60,   64,   // C4 off after 1440 ticks (half + quarter)
        0x00, 0x90, 62,   80,         // D4 on right away
        0x83, 0x60, 0x80, 62,   64,   // D4 off after a quarter
        0x00, 0xFF, 0x2F, 0x00,       // end of track
    };
    EXPECT_EQ(c.chunk(2), expected);
}

TEST(Midi, TieAcrossBarLinesAndSeveralNotes) {
    Compiled c{"key C major\ntime 2/4\nvoice s { C4:2~ | C4:2~ | C4:4 r:4 }"};
    const Bytes track = c.chunk(2);
    // One note on and one note off, 2400 ticks (0x92 0x60) apart.
    const Bytes c4_off{0x92, 0x60, 0x80, 60, 64};
    EXPECT_NE(std::search(track.begin(), track.end(), c4_off.begin(), c4_off.end()), track.end());
    EXPECT_EQ(std::count(track.begin(), track.end(), std::uint8_t{0x90}), 1);
}

// --- Pickup
// ---------------------------------------------------------------------------------------

TEST(Midi, PickupIsAShortFirstBar) {
    Compiled c{"key C major\ntime 3/4\npickup 1/8\nvoice s { C4:8 | D4:2. }"};
    const Bytes expected{
        0x00, 0xFF, 0x51, 0x03, 0x0A, 0x2C, 0x2A,         // tempo: 90 bpm
        0x00, 0xFF, 0x58, 0x04, 1,    3,    24,   8,      // first bar: 1/8 (8 = 2^3)
        0x00, 0xFF, 0x59, 0x02, 0,    0,                  // key: C major
        0x81, 0x70, 0xFF, 0x58, 0x04, 3,    2,    24, 8,  // 3/4 after 240 ticks (an eighth)
        0x00, 0xFF, 0x2F, 0x00,                           // end of track
    };
    EXPECT_EQ(c.chunk(1), expected);
}

// --- Drums -------------------------------------------------------------------------

TEST(Midi, DrumsGoToTheTenthChannelWithTheirKeys) {
    // One bar of 4/4 in quarters: kick, snare accent, kick ghost, nothing.
    const Compiled c(
        "key C major\ntime 4/4\npattern p {\n kick x . g .\n snare . X . .\n}\n"
        "voice beat on drums { p }");
    const Bytes track = c.chunk(2);
    const Bytes expected{
        0x00, 0xFF, 0x03, 0x04, 'b',  'e', 'a', 't',  // track name
        0x00, 0xC9, 0,                                // program 0 on channel 10: the kit
        0x00, 0x99, 36,   90,                         // kick, normal
        0x83, 0x60, 0x89, 36,   64,                   // its quarter ends
        0x00, 0x99, 38,   120,                        // snare, accent
        0x83, 0x60, 0x89, 38,   64,                   //
        0x00, 0x99, 36,   40,                         // kick, ghost
        0x83, 0x60, 0x89, 36,   64,                   //
        0x83, 0x60, 0xFF, 0x2F, 0x00,                 // the empty last quarter, end
    };
    EXPECT_EQ(track, expected);
}

TEST(Midi, DrumHitsTogetherStartTogether) {
    const Compiled c(
        "key C major\ntime 4/4\npattern p {\n hat x\n kick x\n}\n"
        "voice beat on drums { p }");
    const Bytes track = c.chunk(2);
    // Both note ons at time 0: 00 99 42 .. 00 99 36 ..
    const Bytes ons{0x00, 0x99, 42, 90, 0x00, 0x99, 36, 90};
    EXPECT_NE(std::search(track.begin(), track.end(), ons.begin(), ons.end()), track.end());
}

// --- Dynamics ----------------------------------------------------------------------

namespace {

/// @brief The velocity of every note on in track @p n of a MIDI file, in order.
std::vector<int> velocities(const Compiled& c, std::size_t n) {
    const Bytes track = c.chunk(n);
    std::vector<int> out;
    for (std::size_t i = 0; i + 2 < track.size(); ++i) {
        if ((track[i] & 0xF0) == 0x90 && track[i + 1] < 128 && track[i + 2] < 128) {
            out.push_back(track[i + 2]);
            i += 2;
        }
    }
    return out;
}

}  // namespace

TEST(Midi, NotesFollowTheirDynamics) {
    const Compiled c(
        "key C major\ntime 4/4\n"
        "voice v on piano { @p C4:4 D4 @cresc E4 F4 | @f G4:1 }");
    EXPECT_EQ(velocities(c, 2), (std::vector<int>{50, 50, 50, 73, 96}));
}

TEST(Midi, WithoutDynamicsNothingChanges) {
    const Compiled c("key C major\ntime 4/4\nvoice v { C4:2 D4 }");
    EXPECT_EQ(velocities(c, 2), (std::vector<int>{80, 80}));  // mf, as always
}

TEST(Midi, ChordsAndDrumsKeepTheirOwnBalance) {
    const Compiled c(
        "key C major\ntime 4/4\npattern p { kick X . g . }\n"
        "voice d on drums { @p p }\nchords { @p C }");
    EXPECT_EQ(velocities(c, 2), (std::vector<int>{75, 25}));  // accent and ghost, at p
    const auto chords = velocities(c, 3);
    ASSERT_FALSE(chords.empty());
    EXPECT_EQ(chords.front(), 34);  // the chords, softer than the voices, at p
}
