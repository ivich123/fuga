/// @file drums.cpp
/// @brief Rule `unknown-drum`: every row of a pattern names a drum of the kit.

#include "fuga/theory/drums.hpp"

#include <string>

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

void check_drums(const ast::Score& score, DiagnosticEngine& diags) {
    for (const ast::Pattern& pattern : score.patterns) {
        for (const ast::DrumRow& row : pattern.rows) {
            if (theory::find_drum(row.drum)) continue;
            std::string known;
            for (const theory::Drum& drum : theory::drums()) {
                known += (known.empty() ? "" : ", ") + std::string(drum.name);
            }
            diags.error(row.loc, "unknown drum '" + row.drum + "' (expected " + known + ")",
                        "unknown-drum");
        }
    }
}

}  // namespace fuga::sema
