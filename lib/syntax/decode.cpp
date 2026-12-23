/// @file decode.cpp
/// @brief Implementation of the token value decoders.

#include "fuga/syntax/decode.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <system_error>

namespace fuga {

bool is_valid_denominator(unsigned n) {
    return n == 1 || n == 2 || n == 4 || n == 8 || n == 16 || n == 32;
}

std::optional<unsigned> decode_unsigned(std::string_view text) {
    if (text.size() > 1 && text.front() == '0') return std::nullopt;
    unsigned value = 0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) return std::nullopt;
    return value;
}

std::optional<ast::PitchClass> decode_pitch_class(std::string_view text) {
    if (text.empty() || text[0] < 'A' || text[0] > 'G') return std::nullopt;

    ast::PitchClass pc;
    pc.letter = text[0];

    std::size_t i = 1;
    while (i < text.size() && (text[i] == '#' || text[i] == 'b')) {
        pc.alter = static_cast<std::int8_t>(pc.alter + (text[i] == '#' ? 1 : -1));
        ++i;
    }
    if (i != text.size() || pc.alter < -2 || pc.alter > 2) return std::nullopt;
    return pc;
}

std::optional<ast::Pitch> decode_note(std::string_view text) {
    if (text.size() < 2) return std::nullopt;

    const char octave = text.back();
    if (octave < '0' || octave > '9') return std::nullopt;

    const auto pc = decode_pitch_class(text.substr(0, text.size() - 1));
    if (!pc) return std::nullopt;

    return ast::Pitch{*pc, static_cast<std::int8_t>(octave - '0')};
}

std::optional<ast::NoteValue> decode_duration(std::string_view text) {
    if (text.empty() || text.front() != ':') return std::nullopt;
    text.remove_prefix(1);

    bool triplet = false;
    if (!text.empty() && text.back() == 't') {
        triplet = true;
        text.remove_suffix(1);
    }

    bool dotted = false;
    if (!text.empty() && text.back() == '.') {
        dotted = true;
        text.remove_suffix(1);
    }

    if (dotted && triplet) return std::nullopt;

    const auto n = decode_unsigned(text);
    if (!n || !is_valid_denominator(*n)) return std::nullopt;
    return ast::NoteValue{static_cast<std::uint8_t>(*n), dotted, triplet};
}

}  // namespace fuga
