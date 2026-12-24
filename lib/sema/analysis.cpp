/// @file analysis.cpp
/// @brief Implementation of the harmonic analysis.

#include "fuga/sema/analysis.hpp"

#include "fuga/sema/convert.hpp"
#include "fuga/theory/chord.hpp"
#include "fuga/theory/harmony.hpp"

namespace fuga::sema {

std::vector<BarHarmony> analyze_harmony(const ast::Score& score) {
    std::vector<BarHarmony> result;
    if (!score.chords) return result;

    for (std::size_t i = 0; i < score.chords->bars.size(); ++i) {
        const theory::Key key = to_theory(ast::key_at(score, i));
        BarHarmony bar;
        bar.bar = i + 1;
        bar.key = theory::to_string(key);
        for (const ast::ChordEvent& event : score.chords->bars[i].events) {
            const std::string written = event.symbol.empty() ? "r" : event.symbol;
            if (!bar.chords.empty() && bar.chords.back() == written) continue;  // played again
            bar.chords.push_back(written);
            const auto chord = theory::parse_chord(event.symbol);
            bar.numerals.push_back(chord ? theory::roman_numeral(*chord, key) : "-");
        }
        result.push_back(std::move(bar));
    }
    return result;
}

}  // namespace fuga::sema
