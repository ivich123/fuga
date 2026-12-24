/// @file tempo.cpp
/// @brief Rule `tempo`: one tempo at a time, a ritardando that ends slower and an
///        accelerando that ends faster.

#include "fuga/sema/tempo.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

namespace {

/// @brief `tempo 120` or `tempo rit`, as written.
std::string text_of(const TempoMark& mark) {
    return "tempo " +
           (mark.bpm ? std::to_string(*mark.bpm) : std::string(ast::to_string(*mark.change)));
}

}  // namespace

void check_tempo(const ast::Score& score, DiagnosticEngine& diags) {
    const std::vector<TempoMark> marks = tempo_marks(score);
    std::uint32_t current = initial_tempo(score);
    for (std::size_t i = 0; i < marks.size(); ++i) {
        const TempoMark& mark = marks[i];

        // Two parts that say different things at the same moment: a new tempo, or a change.
        if (i > 0 && marks[i - 1].time == mark.time &&
            marks[i - 1].bpm.has_value() == mark.bpm.has_value()) {
            diags.error(mark.loc,
                        text_of(mark) + " at the same moment as " + text_of(marks[i - 1]) +
                            " (line " + std::to_string(marks[i - 1].loc.line) +
                            "): the piece has one tempo at a time",
                        "tempo");
            continue;
        }
        if (mark.bpm) {
            current = *mark.bpm;
            continue;
        }

        const bool rit = mark.change == ast::TempoChange::Rit;
        const std::optional<std::uint32_t> target = target_of(marks, i);
        if (!target) {
            diags.error(mark.loc,
                        text_of(mark) + " needs a tempo to reach after it, " +
                            (rit ? "slower" : "faster") + " than " + std::to_string(current),
                        "tempo");
            continue;
        }
        if (rit ? *target >= current : *target <= current) {
            diags.error(mark.loc,
                        text_of(mark) + " goes from " + std::to_string(current) + " to " +
                            std::to_string(*target) + ": " +
                            (rit ? "a ritardando ends slower" : "an accelerando ends faster"),
                        "tempo");
        }
    }
}

}  // namespace fuga::sema
