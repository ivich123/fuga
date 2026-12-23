/// @file parallels.cpp
/// @brief Rules `parallel-fifths` and `parallel-octaves`.

#include <cstddef>
#include <string>
#include <vector>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/sema/timeline.hpp"
#include "fuga/theory/interval.hpp"

namespace fuga::sema {

namespace {

/// @brief Writes two notes as `A2-E5`.
std::string pair_text(const SoundingNote& a, const SoundingNote& b) {
    return note_text(a.pitch, a.written) + "-" + note_text(b.pitch, b.written);
}

}  // namespace

void check_parallels(const ast::Score& score, DiagnosticEngine& diags) {
    const std::vector<Slice> timeline = build_timeline(score);
    const std::size_t n = score.voices.size();

    for (std::size_t s = 1; s < timeline.size(); ++s) {
        const Slice& before = timeline[s - 1];
        const Slice& after = timeline[s];

        for (std::size_t i = 0; i < n; ++i) {
            if (!score.voices[i].is_choral()) continue;
            for (std::size_t j = i + 1; j < n; ++j) {
                if (!score.voices[j].is_choral()) continue;
                const auto& a1 = before.voices[i];
                const auto& b1 = before.voices[j];
                const auto& a2 = after.voices[i];
                const auto& b2 = after.voices[j];
                if (!a1 || !b1 || !a2 || !b2) continue;  // a rest breaks the line

                // Both voices must move. A held or repeated note is not motion.
                if (a1->pitch.midi() == a2->pitch.midi() || b1->pitch.midi() == b2->pitch.midi()) {
                    continue;
                }

                // Parallel means the same direction. One voice going up while
                // the other goes down is contrary motion.
                const bool a_rises = a2->pitch.midi() > a1->pitch.midi();
                const bool b_rises = b2->pitch.midi() > b1->pitch.midi();
                if (a_rises != b_rises) continue;

                const theory::Interval first = theory::interval_between(a1->pitch, b1->pitch);
                const theory::Interval second = theory::interval_between(a2->pitch, b2->pitch);

                const char* kind = nullptr;
                const char* rule = nullptr;
                if (first.is_perfect_fifth() && second.is_perfect_fifth()) {
                    kind = "fifths";
                    rule = "parallel-fifths";
                } else if (first.is_perfect_octave() && second.is_perfect_octave()) {
                    kind = "octaves";
                    rule = "parallel-octaves";
                } else {
                    continue;
                }

                const std::string& vi = score.voices[i].name;
                const std::string& vj = score.voices[j].name;
                diags.warning(a2->loc,
                              std::string("parallel ") + kind + " between '" + vi + "' and '" + vj +
                                  "' (" + pair_text(*a1, *b1) + " -> " + pair_text(*a2, *b2) + ")",
                              rule);
            }
        }
    }
}

}  // namespace fuga::sema