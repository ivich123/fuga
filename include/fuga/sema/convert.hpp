/// @file convert.hpp
/// @brief Bridge between the syntax tree and the music theory library.
///
/// The AST keeps notes as written (a char letter, numbers); the theory
/// library works with musical types. The syntax library does not depend on
/// the theory library (and vice versa), so the conversion lives here, in the
/// semantic phase, which depends on both.

#pragma once

#include <optional>
#include <string>

#include "fuga/syntax/ast.hpp"
#include "fuga/theory/harmony.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::sema {

/// @brief Converts a written pitch (e.g. `Bb3` in the AST) into a theory::Pitch.
/// @pre the pitch comes from a successful parse, so its letter is `A`-`G`.
theory::Pitch to_theory(const ast::Pitch& pitch);

/// @brief Converts the key of a piece (`key A minor`) into a theory::Key.
theory::Key to_theory(const ast::KeySig& key);

/// @brief A note for a message: `G3`, or `G3 (written G4)` if a call moved it there.
/// @param sounds  The note that sounds.
/// @param written The note as written, if a call moved it (see ast::Event::written).
std::string note_text(const theory::Pitch& sounds, const std::optional<theory::Pitch>& written);

/// @brief The same for a note of the tree.
std::string note_text(const ast::Event& event);

}  // namespace fuga::sema