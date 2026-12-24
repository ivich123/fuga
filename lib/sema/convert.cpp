/// @file convert.cpp
/// @brief Implementation of the AST-to-theory conversions.

#include "fuga/sema/convert.hpp"

#include <cassert>

namespace fuga::sema {

theory::Pitch to_theory(const ast::Pitch& pitch) {
    const auto letter = theory::letter_from_char(pitch.pc.letter);
    assert(letter && "the parser only produces letters A-G");
    return theory::Pitch{*letter, pitch.pc.alter, pitch.octave};
}
theory::Key to_theory(const ast::KeySig& key) {
    const auto letter = theory::letter_from_char(key.tonic.letter);
    assert(letter && "the parser only produces letters A-G");
    // Both enums list the modes in the same order.
    static_assert(static_cast<int>(ast::Mode::Locrian) == static_cast<int>(theory::Mode::Locrian));
    return theory::Key{*letter, key.tonic.alter, static_cast<theory::Mode>(key.mode)};
}

std::string note_text(const theory::Pitch& sounds, const std::optional<theory::Pitch>& written) {
    std::string text = to_string(sounds);
    if (written && *written != sounds) text += " (written " + to_string(*written) + ")";
    return text;
}

std::string note_text(const ast::Event& event) {
    std::optional<theory::Pitch> written;
    if (event.written) written = to_theory(*event.written);
    return note_text(to_theory(event.pitch), written);
}

}  // namespace fuga::sema
