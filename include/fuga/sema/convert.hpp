/// @file conert.hpp
/// @brief bridge between the syntax tree and the music theory library.
///
/// the AST notes as written (a char letter, numbers); the theory
/// library works with musical typers. The syntax library does not depend on
/// the theory library (and viec versa), so the conversion lives here, in the
/// semantic phase, which depends on both

#pragma once

#include "fuga/syntax/ast.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::sema {

/// @brief Converts a written pitch (e.g. `Bb3` in th e AST) into a theory::Pitch.
/// @pre the pitch comes from a successful parse, so its letter is `A`-`G`.
theory::Pitch to_theory(const ast::Pitch& pitch);

}  // namespace fuga::sema