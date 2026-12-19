/// @file convert.cpp
/// @brief implementation of the AST-to.theory conversions

#include "fuga/sema/convert.hpp"

#include <cassert>

namespace fuga::sema {

theory::Pitch to_theory(const ast::Pitch& pitch) {
    const auto letter = theory::letter_from_char(pitch.pc.letter);
    assert(letter && "the parser only produces letters A-G");
    return theory::Pitch{*letter, pitch.pc.alter, pitch.octave};
}
}  // namespace fuga::sema