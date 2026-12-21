/// @file expand.hpp
/// @brief The expansion phase: replaces calls with the bars they stand for.

#pragma once

#include <cstddef>

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"

namespace fuga {

/// @brief The most bars a voice, phrase or list of chords can have once
///        expanded. A few nested phrases that call the previous one twice
///        would otherwise ask for millions of bars.
inline constexpr std::size_t kMaxBars = 10'000;

/// @brief Fills the `bars` of every phrase, progression, voice and of the
///        chords, from their `parts`.
///
/// It runs after the whole file is parsed, so a phrase may be called before it
/// is written. It reports:
/// - `unknown-phrase` and `unknown-progression`: a name that is not declared;
/// - `recursive-phrase` and `recursive-progression`: a cycle of calls, such as
///   `a` calling `b` and `b` calling `a`, which would never end;
/// - `too-many-bars`: an expansion longer than kMaxBars;
/// - `syntax`: a transposition that moves a note out of the octaves 0 to 9.
///
/// Every phrase and progression is expanded, even if nobody calls it, so its
/// mistakes are found too. Each one is expanded only once, and reused.
void expand(ast::Score& score, DiagnosticEngine& diags);

}  // namespace fuga
