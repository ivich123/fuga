

#include "fuga/syntax/ast.hpp"

#include <string>

namespace fuga::ast {

namespace {

///@brief Writes a pitch class back in source form: `C`, `F#`, `Bb`.
std::string to_text(const PitchClass& pc) {
    std::string s(1, pc.letter);
    if (pc.alter > 0) {
        s.append(static_cast<std::size_t>(pc.alter), '#');
    }
    if (pc.alter < 0) {
        s.append(static_cast<std::size_t>(-pc.alter), 'b');
    }
    return s;
}

///@brief Writes a note value back in source form: `:4`, `:8`.
std::string to_text(const NoteValue& v) {
    std::string s = ":" + std::to_string(v.denominator);
    if (v.dotted) {
        s += '.';
    }
    if (v.triplet) {
        s += 't';
    }
    return s;
}

}  // namespace

void dump(std::FILE* out, const Score& score) {
    std::fprintf(out, "Score\n");
    std::fprintf(out, "  Key %s %s  <%u:%u>\n", to_text(score.key.tonic).c_str(),
                 score.key.mode == Mode::Major ? "major" : "minor", score.key.loc.line,
                 score.key.loc.column);
    std::fprintf(out, "  Time %u/%u  <%u:%u>\n", score.time.beats,
                 static_cast<unsigned>(score.time.beat_unit), score.time.loc.line,
                 score.time.loc.column);
    if (score.pickup) {
        std::fprintf(out, "  Pickup %u/%u  <%u:%u>\n", score.pickup->beats,
                     static_cast<unsigned>(score.pickup->beat_unit), score.pickup->loc.line,
                     score.pickup->loc.column);
    }
    if (score.tempo) {
        std::fprintf(out, "  Tempo %u  <%u:%u>\n", score.tempo->bpm, score.tempo->loc.line,
                     score.tempo->loc.column);
    }

    for (const Voice& voice : score.voices) {
        std::fprintf(out, "  Voice %s  <%u:%u>\n", voice.name.c_str(), voice.loc.line,
                     voice.loc.column);
        for (std::size_t b = 0; b < voice.bars.size(); ++b) {
            std::fprintf(out, "    Bar %zu\n", b + 1);
            for (const Event& ev : voice.bars[b].events) {
                if (ev.kind == EventKind::Rest) {
                    std::fprintf(out, "      Rest %s  <%u:%u>\n", to_text(ev.value).c_str(),
                                 ev.loc.line, ev.loc.column);
                } else {
                    std::fprintf(out, "      Note %s%d %s%s  <%u:%u>\n",
                                 to_text(ev.pitch.pc).c_str(), ev.pitch.octave,
                                 to_text(ev.value).c_str(), ev.tied ? " ~" : "", ev.loc.line,
                                 ev.loc.column);
                }
            }
        }
    }
}
}  // namespace fuga::ast