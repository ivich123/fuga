/// @file midi.hpp
/// @brief Compiles a score to a Standard MIDI File.
///
/// The output is a format 1 MIDI file: a first "conductor" track with the
/// tempo, time signature and key signature, then one track per voice, each on
/// its own MIDI channel. A MIDI file contains no sound, only notes: the
/// program that opens it (GarageBand, MuseScore, a DAW) chooses the sounds.
///
/// Format reference: the "Standard MIDI Files 1.0" specification (midi.org).

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "fuga/syntax/ast.hpp"

namespace fuga::backend {

/// @brief Tempo used when neither the score nor the options set one.
inline constexpr std::uint32_t kDefaultTempoBpm = 90;

/// @brief Settings for the MIDI output.
struct MidiOptions {
    std::uint16_t ticks_per_quarter =
        480;  ///< Time resolution. 480 fits every value down to 1/32, dotted included.
    /// Quarter notes per minute. If set, overrides the score's `tempo`; if
    /// neither is set, the tempo is kDefaultTempoBpm.
    std::optional<std::uint32_t> tempo_bpm;
    std::uint8_t program =
        52;  ///< General MIDI instrument (0-based): 52 is "Choir Aahs", 0 is piano.
    std::uint8_t velocity = 80;  ///< How hard every note is played (1-127).
};

/// @brief Encodes a number as a MIDI variable-length quantity.
///
/// MIDI stores times with 7 bits per byte; every byte except the last has its
/// top bit set. Examples: 0 is `00`, 127 is `7F`, 128 is `81 00`, 480 is `83 60`.
/// @pre @p value fits in 28 bits (at most 0x0FFFFFFF).
std::vector<std::uint8_t> encode_vlq(std::uint32_t value);

/// @brief Key signature as MIDI expects it: number of sharps (positive) or
///        flats (negative).
///
/// Examples: C major and A minor are 0, G major is 1, F major is -1,
/// Bb minor is -5.
/// @return The number of fifths, or std::nullopt if the key needs more than
///         7 sharps or flats (e.g. G# major), which MIDI cannot represent.
std::optional<int> key_signature_fifths(const ast::KeySig& key);

/// @brief Compiles a score to the bytes of a MIDI file.
///
/// Notes outside the MIDI range (above G9) are clamped to 127.
/// @pre The score was parsed without errors.
std::vector<std::uint8_t> to_midi(const ast::Score& score, const MidiOptions& options = {});

/// @brief Writes bytes to a file.
/// @return True on success.
bool write_file(const std::string& path, const std::vector<std::uint8_t>& bytes);

}  // namespace fuga::backend