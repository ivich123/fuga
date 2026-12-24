/// @file key.hpp
/// @brief What a key means for the notes: its sharps and flats, and moving
///        notes along its scale.

#pragma once

#include <optional>

#include "fuga/syntax/ast.hpp"

namespace fuga {

/// @brief Key signature as MIDI expects it: number of sharps (positive) or
///        flats (negative).
///
/// Examples: C major and A minor are 0, G major is 1, F major is -1,
/// Bb minor is -5.
/// @return The number of fifths, or std::nullopt if the key needs more than
///         7 sharps or flats (e.g. G# major), which MIDI cannot represent.
std::optional<int> key_signature_fifths(const ast::KeySig& key);

/// @brief How a key alters a letter: +1 for a sharp, -1 for a flat, 0 for none.
///
/// Examples: in D major, F is +1 and G is 0; in C minor, E is -1.
/// @param letter `A` to `G`.
int key_alteration(const ast::KeySig& key, char letter);

/// @brief Moves a note along the scale of a key.
///
/// The letter moves @p steps places, and the note keeps its distance to the key:
/// in D major, two steps up from D5 is F#5, and from D#5 (a half step above the
/// key) is F##5. Seven steps are always an octave.
/// @param steps How many steps, negative for down.
/// @return False if the result would leave the octaves 0 to 9 or need more than
///         two sharps or flats. The note is not changed then.
bool transpose(ast::Pitch& pitch, int steps, const ast::KeySig& key);

/// @brief Moves a note by an exact interval, whatever the key: a real transposition.
///
/// The letter moves @p steps places and the note @p semitones semitones, so it is spelled
/// as the interval says: a major second up from D5 is E5, from F#5 is G#5, and from B4 is
/// C#5.
/// @param steps     Letter steps, negative for down: 1 is a second.
/// @param semitones Its size in semitones, with the same sign: 2 for a major second.
/// @return False if the result would leave the octaves 0 to 9 or need more than two sharps
///         or flats. The note is not changed then.
bool transpose_exactly(ast::Pitch& pitch, int steps, int semitones);

}  // namespace fuga
