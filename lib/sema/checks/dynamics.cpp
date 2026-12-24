/// @file dynamics.cpp
/// @brief Rule `dynamics`: a crescendo leads to a louder level, a diminuendo to a softer one.

#include "fuga/sema/dynamics.hpp"

#include <string>
#include <vector>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/chords.hpp"

namespace fuga::sema {

namespace {

void check_marks(const std::vector<DynamicMark>& marks, DiagnosticEngine& diags) {
    ast::Dynamic level = ast::Dynamic::MF;  // the default
    for (std::size_t i = 0; i < marks.size(); ++i) {
        const ast::Dynamic dynamic = marks[i].dynamic;
        const bool cresc = dynamic == ast::Dynamic::Cresc;
        if (!cresc && dynamic != ast::Dynamic::Dim) {
            level = dynamic;
            continue;
        }
        const std::string name = "@" + std::string(ast::to_string(dynamic));
        const bool reached = i + 1 < marks.size() && marks[i + 1].dynamic != ast::Dynamic::Cresc &&
                             marks[i + 1].dynamic != ast::Dynamic::Dim;
        if (!reached) {
            diags.error(marks[i].loc,
                        name + " needs a level to reach after it, such as " + (cresc ? "@f" : "@p"),
                        "dynamics");
            continue;
        }
        const ast::Dynamic target = marks[i + 1].dynamic;
        const bool wrong_way = cresc ? velocity_of(target) <= velocity_of(level)
                                     : velocity_of(target) >= velocity_of(level);
        if (wrong_way) {
            diags.error(marks[i].loc,
                        name + " goes from @" + std::string(ast::to_string(level)) + " to @" +
                            std::string(ast::to_string(target)) + ": " +
                            (cresc ? "a crescendo ends louder" : "a diminuendo ends softer"),
                        "dynamics");
        }
    }
}

}  // namespace

void check_dynamics(const ast::Score& score, DiagnosticEngine& diags) {
    for (const ast::Voice& voice : score.voices) check_marks(dynamics_of(voice.bars), diags);
    if (score.chords) check_marks(dynamics_of(chord_timeline(score)), diags);
}

}  // namespace fuga::sema
