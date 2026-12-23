/// @file voice_length.cpp
/// @brief Rule `voice-length`: every voice, and the chords, are as long as the longest part.

#include <cstddef>
#include <string>
#include <vector>

#include "fuga/sema/checks.hpp"

namespace fuga::sema {

namespace {

/// @brief A voice or the chords: what is compared.
struct Part {
    std::string name;  ///< `voice 'bass'` or `the chords`, for the message.
    bool plural;       ///< True for the chords: "the chords have".
    std::size_t bars;  ///< How many bars it has, its calls expanded.
    SourceLoc loc;     ///< Its `voice` or `chords` keyword.
};

/// @brief `1 bar`, `38 bars`.
std::string bars_text(std::size_t n) { return std::to_string(n) + (n == 1 ? " bar" : " bars"); }

}  // namespace

void check_voice_length(const ast::Score& score, DiagnosticEngine& diags) {
    std::vector<Part> parts;
    for (const ast::Voice& voice : score.voices) {
        parts.push_back({"voice '" + voice.name + "'", false, voice.bars.size(), voice.loc});
    }
    if (score.chords) {
        parts.push_back({"the chords", true, score.chords->bars.size(), score.chords->loc});
    }

    // The longest part sets the length of the piece. If several are as long, the first one
    // written is named.
    const Part* longest = nullptr;
    for (const Part& part : parts) {
        if (!longest || part.bars > longest->bars) longest = &part;
    }

    for (const Part& part : parts) {
        if (part.bars == longest->bars) continue;
        diags.warning(part.loc,
                      part.name + (part.plural ? " have " : " has ") + bars_text(part.bars) +
                          ", but " + longest->name + (longest->plural ? " have " : " has ") +
                          std::to_string(longest->bars),
                      "voice-length");
    }
}

}  // namespace fuga::sema
