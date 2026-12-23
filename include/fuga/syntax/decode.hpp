/// @file decode.hpp
/// @brief Turns the text of a token into the value it stands for.
///
/// These functions only look at text: they do not need the lexer or the parser,
/// so they can be used and tested on their own.

#pragma once

#include <optional>
#include <string_view>

#include "fuga/syntax/ast.hpp"

namespace fuga {

/// @brief Decodes a pitch class token text such as `F#` or `Bb`.
/// @return The decoded value, or std::nullopt if the text is malformed.
std::optional<ast::PitchClass> decode_pitch_class(std::string_view text);

/// @brief Decodes a note token text such as `C4` or `Bb2`.
/// @return The decoded value, or std::nullopt if the text is malformed.
std::optional<ast::Pitch> decode_note(std::string_view text);

/// @brief Decodes a duration token text such as `:4`, `:8.` or `:8t`.
/// @return The decoded value, or std::nullopt if the number is not 1, 2, 4, 8, 16 or 32
///         (e.g. `:3`), or if it is both dotted and a triplet.
std::optional<ast::NoteValue> decode_duration(std::string_view text);

/// @brief Decodes a whole string of digits, such as the `4` of `time 3/4`.
/// @return The number, or std::nullopt if it is empty, not all digits, too big, or
///         written with leading zeros (`04`; `0` alone is fine).
std::optional<unsigned> decode_unsigned(std::string_view text);

/// @brief True if @p n is a valid note value denominator: 1, 2, 4, 8, 16 or 32.
bool is_valid_denominator(unsigned n);

}  // namespace fuga
