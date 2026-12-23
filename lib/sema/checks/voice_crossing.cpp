/// @file voice_crossing.cpp
/// @brief Rule `voice-crossing`: a voice must not sound above a higher one.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/sema/timeline.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::sema {

namespace {

/// @brief Position of a voice in an SATB choir, from the highest (0) to the lowest (3).
/// @return The position, or std::nullopt for voices without a known order.
std::optional<int> position_of(const ast::Voice& voice) {
    if (!voice.is_choral()) return std::nullopt;
    const std::string_view name = voice.name;
    if (name == "soprano") return 0;
    if (name == "alto") return 1;
    if (name == "tenor") return 2;
    if (name == "bass") return 3;
    return std::nullopt;
}

/// @brief True if both voices sound and @p lower is above @p upper. Compared by
///        sound, and a unison is not a crossing.
bool crossed(const std::optional<SoundingNote>& upper, const std::optional<SoundingNote>& lower) {
    return upper && lower && lower->pitch.midi() > upper->pitch.midi();
}

}  // namespace

void check_voice_crossing(const ast::Score& score, DiagnosticEngine& diags) {
    const std::vector<Slice> timeline = build_timeline(score);
    const std::size_t n = score.voices.size();

    for (std::size_t s = 0; s < timeline.size(); ++s) {
        for (std::size_t u = 0; u < n; ++u) {
            for (std::size_t l = 0; l < n; ++l) {
                const auto upper_position = position_of(score.voices[u]);
                const auto lower_position = position_of(score.voices[l]);
                if (!upper_position || !lower_position) continue;
                if (*upper_position >= *lower_position) continue;

                const auto& upper = timeline[s].voices[u];
                const auto& lower = timeline[s].voices[l];
                if (!crossed(upper, lower)) continue;

                // Report only the moment where the crossing starts, at the note
                // that causes it: the lower voice, unless it was already there.
                bool lower_moved = true;
                if (s > 0) {
                    const auto& upper_before = timeline[s - 1].voices[u];
                    const auto& lower_before = timeline[s - 1].voices[l];
                    if (crossed(upper_before, lower_before)) continue;
                    lower_moved =
                        !lower_before || lower_before->pitch.midi() != lower->pitch.midi();
                }

                diags.warning(lower_moved ? lower->loc : upper->loc,
                              "'" + score.voices[l].name + "' crosses above '" +
                                  score.voices[u].name + "' (" +
                                  note_text(lower->pitch, lower->written) + " over " +
                                  note_text(upper->pitch, upper->written) + ")",
                              "voice-crossing");
            }
        }
    }
}

}  // namespace fuga::sema
