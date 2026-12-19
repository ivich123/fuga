/// @file range.cpp
/// @brief Rule `range`: notes must stay within the range of their voice.

#include <optional>
#include <string>
#include <string_view>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/theory/pitch.hpp"

namespace fuga::sema
{

    namespace
    {

        /// @brief Lowest and highest pitch a voice can sing
        struct VoiceRange
        {
            theory::Pitch low;  ///< Lowest allowed pitch
            theory::Pitch high; ///< Highest allowed pitch
        };

        /// @brief SATB choir ranges used by the v0 (see docs/rules.md).
        /// @param name Voice name as written in the score.
        /// @return the range, or std::nullopt for voices without a known range.
        std::optional<VoiceRange> range_for(std::string_view name)
        {
            using theory::Letter;
            using theory::Pitch;
            if (name == "soprano")
                return VoiceRange{Pitch{Letter::C, 0, 4}, Pitch{Letter::A, 0, 5}};
            if (name == "alto")
                return VoiceRange{Pitch{Letter::F, 0, 3}, Pitch{Letter::D, 0, 5}};
            if (name == "tenor")
                return VoiceRange{Pitch{Letter::C, 0, 3}, Pitch{Letter::A, 0, 4}};
            if (name == "bass")
                return VoiceRange{Pitch{Letter::E, 0, 2}, Pitch{Letter::D, 0, 4}};
            return std::nullopt;
        }
    } // namespace

    void check_range(const ast::Score &score, DiagnosticEngine &diags)
    {
        for (const ast::Voice &voice : score.voices)
        {
            const auto range = range_for(voice.name);
            if (!range)
                continue; // voices with other names are not checked

            // compare by sound (MIDI number): B#3 is as high as C4.
            const int low = range->low.midi();
            const int high = range->high.midi();
            const std::string limits = to_string(range->low) + " to " + to_string(range->high);

            for (const ast::Bar &bar : voice.bars)
            {
                for (const ast::Event &ev : bar.events)
                {
                    if (ev.kind != ast::EventKind::Note)
                        continue;

                    const theory::Pitch pitch = to_theory(ev.pitch);
                    const int midi = pitch.midi();
                    if (midi >= low && midi <= high)
                        continue;

                    const char *where = midi < low ? "below" : "above";
                    diags.warning(ev.loc,
                                  "note " + to_string(pitch) + " is " + where +
                                      " the range of voice '" + voice.name + "' (" + limits + ")",
                                  "range");
                }
            }
        }
    }

} // namespace fuga::sema