/// @file midi.cpp
/// @brief Implementation of the MIDI backend.

#include "fuga/backend/midi.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <fstream>

#include "fuga/sema/chords.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/syntax/key.hpp"
#include "fuga/theory/chord.hpp"
#include "fuga/theory/duration.hpp"
#include "fuga/theory/instrument.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::backend {

namespace {

using Bytes = std::vector<std::uint8_t>;

// --- Byte helpers -------------------------------------------------------------------

/// @brief Appends a 16-bit number, most significant byte first (MIDI is big-endian).
void put_u16(Bytes& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v >> 8));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
}

/// @brief Appends a 32-bit number, most significant byte first.
void put_u32(Bytes& out, std::uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((v >> shift) & 0xFF));
    }
}

/// @brief Appends a variable-length quantity (used for every delta time).
void put_vlq(Bytes& out, std::uint32_t v) {
    const Bytes vlq = encode_vlq(v);
    out.insert(out.end(), vlq.begin(), vlq.end());
}

/// @brief Wraps @p data in a chunk: 4-letter id, 32-bit length, data.
Bytes chunk(const char (&id)[5], const Bytes& data) {
    Bytes out(id, id + 4);
    put_u32(out, static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

// --- Musical helpers ------------------------------------------------------------------

/// @brief Converts a duration in whole notes to MIDI ticks (a whole note is 4 quarters).
std::uint32_t to_ticks(theory::Rational whole_notes, std::uint16_t ticks_per_quarter) {
    const theory::Rational ticks = whole_notes * theory::Rational(4 * ticks_per_quarter);
    assert(ticks.is_integer() && ticks.num() >= 0 && "ticks_per_quarter too small for this value");
    return static_cast<std::uint32_t>(ticks.num());
}

/// @brief MIDI channel for the voice at @p index. Channel 9 (the 10th) is
///        reserved for drums in General MIDI, so it is skipped.
std::uint8_t channel_for(std::size_t index) {
    const std::size_t ch = index < 9 ? index : index + 1;
    return static_cast<std::uint8_t>(std::min<std::size_t>(ch, 15));
}

/// @brief log2 of a power of two (MIDI writes the time signature unit this way: 4 -> 2).
std::uint8_t log2_of(std::uint32_t power_of_two) {
    std::uint8_t n = 0;
    while (power_of_two > 1) {
        power_of_two >>= 1;
        ++n;
    }
    return n;
}

// --- Tracks ------------------------------------------------------------------------------

/// @brief Appends a time signature event (without its delta time):
///        FF 58 04 + numerator, log2(denominator), clocks per click, 32nds per quarter.
void put_time_signature(Bytes& out, std::uint32_t beats, std::uint32_t beat_unit) {
    out.insert(out.end(), {0xFF, 0x58, 0x04});
    out.push_back(static_cast<std::uint8_t>(beats));
    out.push_back(log2_of(beat_unit));
    out.insert(out.end(), {24, 8});
}

/// @brief Track 0: tempo, time signature and key signature.
///
/// MIDI has no pickup bars, so a pickup is written as a short first bar with
/// its own time signature, followed by the real one. Without it, programs
/// would draw every bar line and metronome accent in the wrong place.
/// @pre The pickup, if any, is shorter than a bar (the `pickup` check passed).
Bytes conductor_track(const ast::Score& score, const MidiOptions& options) {
    Bytes t;

    // Tempo: FF 51 03 + microseconds per quarter note (24 bits).
    const std::uint32_t bpm =
        options.tempo_bpm.value_or(score.tempo ? score.tempo->bpm : kDefaultTempoBpm);
    const std::uint32_t us_per_quarter = 60'000'000u / bpm;
    put_vlq(t, 0);
    t.insert(t.end(), {0xFF, 0x51, 0x03});
    t.push_back(static_cast<std::uint8_t>((us_per_quarter >> 16) & 0xFF));
    t.push_back(static_cast<std::uint8_t>((us_per_quarter >> 8) & 0xFF));
    t.push_back(static_cast<std::uint8_t>(us_per_quarter & 0xFF));

    // Time signature of the first bar: the pickup, if there is one.
    put_vlq(t, 0);
    if (score.pickup) {
        put_time_signature(t, score.pickup->beats, score.pickup->beat_unit);
    } else {
        put_time_signature(t, score.time.beats, score.time.beat_unit);
    }

    // Key signature: FF 59 02 + sharps/flats (signed byte), 0 = major / 1 = minor.
    if (const auto fifths = key_signature_fifths(score.key)) {
        put_vlq(t, 0);
        t.insert(t.end(), {0xFF, 0x59, 0x02});
        t.push_back(static_cast<std::uint8_t>(static_cast<std::int8_t>(*fifths)));
        t.push_back(score.key.mode == ast::Mode::Minor ? 1 : 0);
    }

    // After the pickup, the real time signature.
    if (score.pickup) {
        put_vlq(t, to_ticks(theory::bar_length(score.pickup->beats, score.pickup->beat_unit),
                            options.ticks_per_quarter));
        put_time_signature(t, score.time.beats, score.time.beat_unit);
    }

    // End of track.
    put_vlq(t, 0);
    t.insert(t.end(), {0xFF, 0x2F, 0x00});
    return t;
}

/// @brief The General MIDI program of an instrument, or @p fallback if none is written.
std::uint8_t program_for(const ast::InstrumentRef& ref, std::uint8_t fallback) {
    const theory::Instrument* instrument = theory::find_instrument(ref.name);
    return instrument ? instrument->program : fallback;
}

/// @brief Appends the start of a track: its name and its instrument.
void put_track_start(Bytes& out, const std::string& name, std::uint8_t channel,
                     std::uint8_t program) {
    // Track name: FF 03 + length + text (shown by DAWs as the track name).
    put_vlq(out, 0);
    out.insert(out.end(), {0xFF, 0x03});
    put_vlq(out, static_cast<std::uint32_t>(name.size()));
    out.insert(out.end(), name.begin(), name.end());

    // Instrument: program change on this channel.
    put_vlq(out, 0);
    out.push_back(static_cast<std::uint8_t>(0xC0 | channel));
    out.push_back(program);
}

/// @brief One track with the chords of the score.
Bytes chord_track(const ast::Score& score, std::size_t index, const MidiOptions& options) {
    Bytes t;
    const std::uint8_t ch = channel_for(index);
    put_track_start(t, "chords", ch, program_for(score.chords->instrument, options.chord_program));

    // Appends the same event for every note. Only the first one takes time.
    const auto put_all = [&](std::uint8_t status, const std::vector<theory::Pitch>& notes,
                             std::uint32_t delta, std::uint8_t velocity) {
        for (const theory::Pitch& p : notes) {
            put_vlq(t, delta);
            t.push_back(static_cast<std::uint8_t>(status | ch));
            t.push_back(static_cast<std::uint8_t>(std::clamp(p.midi(), 0, 127)));
            t.push_back(velocity);
            delta = 0;
        }
    };

    // Positions are rounded, not lengths: a bar shared by 7 chords has no exact
    // length in ticks, but the next bar still starts on time.
    const auto position = [&](theory::Rational whole_notes) {
        const theory::Rational ticks =
            whole_notes * theory::Rational(4 * options.ticks_per_quarter);
        return static_cast<std::uint32_t>(ticks.num() / ticks.den());
    };

    std::uint32_t now = 0;
    for (const sema::TimedChord& timed : sema::chord_timeline(score)) {
        if (!timed.chord) continue;  // a rest: the next chord starts later
        const std::vector<theory::Pitch> notes = theory::voicing(*timed.chord);
        put_all(0x90, notes, position(timed.start) - now, options.chord_velocity);
        put_all(0x80, notes, position(timed.end) - position(timed.start), 64);
        now = position(timed.end);
    }

    put_vlq(t, 0);
    t.insert(t.end(), {0xFF, 0x2F, 0x00});
    return t;
}

/// @brief One track with the notes of a voice.
/// @pre Ties join notes of the same pitch (the `tie` check passed).
Bytes voice_track(const ast::Voice& voice, std::size_t index, const MidiOptions& options) {
    Bytes t;
    const std::uint8_t ch = channel_for(index);

    put_track_start(t, voice.name, ch, program_for(voice.instrument, options.program));

    // Notes. Each MIDI event stores the time since the previous one, so rests
    // are just time that accumulates until the next note starts. Tied notes
    // become one long note: no new note on, and the note off waits until the
    // last note of the tie ends.
    std::uint32_t pending = 0;   // ticks since the last event (rests)
    std::uint32_t sounding = 0;  // ticks since the current note started
    bool in_tie = false;         // the previous note was tied to this one
    for (const ast::Bar& bar : voice.bars) {
        for (const ast::Event& ev : bar.events) {
            const std::uint32_t ticks = to_ticks(
                theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet),
                options.ticks_per_quarter);

            if (ev.kind == ast::EventKind::Rest) {
                pending += ticks;
                continue;
            }

            const int midi = sema::to_theory(ev.pitch).midi();
            const auto key = static_cast<std::uint8_t>(std::clamp(midi, 0, 127));

            if (!in_tie) {
                put_vlq(t, pending);  // note on
                t.push_back(static_cast<std::uint8_t>(0x90 | ch));
                t.push_back(key);
                t.push_back(options.velocity);
                pending = 0;
                sounding = 0;
            }
            sounding += ticks;

            in_tie = ev.tied;
            if (in_tie) continue;  // the note goes on into the next one

            put_vlq(t, sounding);  // note off
            t.push_back(static_cast<std::uint8_t>(0x80 | ch));
            t.push_back(key);
            t.push_back(64);
        }
    }

    // End of track (after any trailing rest).
    put_vlq(t, pending);
    t.insert(t.end(), {0xFF, 0x2F, 0x00});
    return t;
}

}  // namespace

std::vector<std::uint8_t> encode_vlq(std::uint32_t value) {
    assert(value <= 0x0FFFFFFF && "MIDI variable-length quantities have 28 bits");
    // Collect 7-bit groups from least to most significant, then reverse.
    Bytes out{static_cast<std::uint8_t>(value & 0x7F)};
    value >>= 7;
    while (value > 0) {
        out.push_back(static_cast<std::uint8_t>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<std::uint8_t> to_midi(const ast::Score& score, const MidiOptions& options) {
    // Header: format 1 (several tracks played together), track count, resolution.
    Bytes header;
    put_u16(header, 1);
    put_u16(header, static_cast<std::uint16_t>(score.voices.size() + (score.chords ? 2 : 1)));
    put_u16(header, options.ticks_per_quarter);

    Bytes out = chunk("MThd", header);

    const Bytes conductor = chunk("MTrk", conductor_track(score, options));
    out.insert(out.end(), conductor.begin(), conductor.end());

    for (std::size_t i = 0; i < score.voices.size(); ++i) {
        const Bytes track = chunk("MTrk", voice_track(score.voices[i], i, options));
        out.insert(out.end(), track.begin(), track.end());
    }
    if (score.chords) {
        const Bytes track = chunk("MTrk", chord_track(score, score.voices.size(), options));
        out.insert(out.end(), track.begin(), track.end());
    }
    return out;
}

bool write_file(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(file);
}

}  // namespace fuga::backend