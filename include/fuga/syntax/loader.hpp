/// @file loader.hpp
/// @brief Loads a piece and every library it uses, into one tree.

#pragma once

#include <string>

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/source.hpp"

namespace fuga {

/// @brief Parses a piece and the libraries it uses, then expands the calls.
///
/// It starts at @p root and follows every `use` line, in the libraries too.
/// A path in a `use` is relative to the file that writes it, and a file
/// reached by two paths (a "diamond") is read only once. Each file is added
/// to @p sources, so diagnostics show its name and its lines.
///
/// The tree has the header, voices and chords of @p root, and the phrases,
/// progressions and drum patterns of every file: those of a library come before those of the
/// file that uses it. Then expand() replaces the calls with their bars.
///
/// It reports, besides the errors of each file:
/// - `use-not-found`: a `use` names a file that cannot be read;
/// - `recursive-use`: files use each other in a circle, at the `use` that
///   closes it;
/// - `duplicate-phrase`, `duplicate-progression` and `duplicate-pattern`: the same
///   name in two files, at the one read later;
/// - that the piece has no voice and no chords.
///
/// @param sources Where the files are: @p root is already there, the others are added.
/// @param root The piece: the file given to the compiler.
/// @param diags Where errors are reported.
/// @return The tree. If errors were reported, it may be incomplete, so check
///         DiagnosticEngine::has_errors() before using it.
ast::Score load(SourceManager& sources, FileId root, DiagnosticEngine& diags);

/// @brief The path of a file named in a `use` line.
///
/// Only the text is used: the disk is not read, so the file may not exist. An
/// absolute @p written is kept as it is. The result always uses `/`, also on
/// Windows, so messages and tests look the same everywhere.
///
/// @param from The path of the file that writes the `use`.
/// @param written The path in the `use`, relative to the folder of @p from.
/// @return The two joined and tidied: `lib/a.fuga` and `../b.fuga` give `b.fuga`.
std::string resolve_use(const std::string& from, const std::string& written);

}  // namespace fuga
