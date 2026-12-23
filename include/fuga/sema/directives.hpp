/// @file directives.hpp
/// @brief Comments that talk to the compiler: `// fuga: allow <rule>`.

#pragma once

#include <string_view>

#include "fuga/syntax/diagnostics.hpp"

namespace fuga::sema {

/// @brief Reads the directives of a file and tells @p diags which warnings to silence.
///
/// - At the end of a line of music, `// fuga: allow voice-crossing` silences
///   that rule on that line.
/// - Alone on its line, it applies to the next line of music.
///
/// Several rules are separated by commas, and a second `//` starts a normal
/// comment. Only warnings can be silenced. A mistake in a directive is reported
/// as a warning with the rule id `directive`, so that a typo is never ignored.
///
/// Must be called before the checks: it only affects warnings reported later.
/// @param source The text of the `.fuga` file.
/// @param file   Which file it is (see SourceManager): a directive only acts on its own file.
/// @param diags  Where the silenced rules are stored and mistakes are reported.
void read_directives(std::string_view source, FileId file, DiagnosticEngine& diags);

}  // namespace fuga::sema
