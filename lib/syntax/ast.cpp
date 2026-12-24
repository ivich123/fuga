

#include "fuga/syntax/ast.hpp"

#include <array>
#include <string>
#include <vector>

namespace fuga::ast {

namespace {

/// @brief Writes a pitch class back in source form: `C`, `F#`, `Bb`.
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

/// @brief Writes a note value back in source form: `:4`, `:8`.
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

/// @brief ` @f @cresc tempo 120 tempo rit`: the dynamics and tempos written before an
///        event or a chord, or nothing.
template <typename E>
std::string marks(const E& ev) {
    std::string text;
    if (ev.dynamic) text += " @" + std::string(to_string(*ev.dynamic));
    if (ev.change) text += " @" + std::string(to_string(*ev.change));
    if (ev.tempo) text += " tempo " + std::to_string(ev.tempo->bpm);
    if (ev.tempo_change) text += " tempo " + std::string(to_string(ev.tempo_change->change));
    if (ev.key)
        text += " key " + to_text(ev.key->tonic) + " " + std::string(to_string(ev.key->mode));
    if (ev.time) {
        text +=
            " time " + std::to_string(ev.time->beats) + "/" + std::to_string(ev.time->beat_unit);
    }
    return text;
}

/// @brief Prints the bars of a phrase or a voice. Bars that come from a call
///        say which bar of which phrase they are.
void dump_bars(std::FILE* out, const std::vector<Bar>& bars) {
    for (std::size_t b = 0; b < bars.size(); ++b) {
        const Bar& bar = bars[b];
        std::fprintf(out, "    Bar %zu", b + 1);
        if (!bar.phrase.empty()) {
            std::fprintf(out, "  (bar %zu of %s)", bar.phrase_bar, bar.phrase.c_str());
        }
        std::fprintf(out, "\n");
        for (const Event& ev : bar.events) {
            if (ev.kind == EventKind::Rest) {
                std::fprintf(out, "      Rest %s%s  <%u:%u>\n", to_text(ev.value).c_str(),
                             marks(ev).c_str(), ev.loc.line, ev.loc.column);
            } else {
                std::fprintf(out, "      Note %s%d %s%s%s  <%u:%u>\n", to_text(ev.pitch.pc).c_str(),
                             ev.pitch.octave, to_text(ev.value).c_str(), ev.tied ? " ~" : "",
                             marks(ev).c_str(), ev.loc.line, ev.loc.column);
            }
        }
    }
}

/// @brief Prints the bars of a progression or of the chords.
void dump_bars(std::FILE* out, const std::vector<ChordBar>& bars) {
    for (std::size_t b = 0; b < bars.size(); ++b) {
        const ChordBar& bar = bars[b];
        std::fprintf(out, "    Bar %zu", b + 1);
        if (!bar.progression.empty()) {
            std::fprintf(out, "  (bar %zu of %s)", bar.progression_bar, bar.progression.c_str());
        }
        std::fprintf(out, "\n");
        for (const ChordEvent& ev : bar.events) {
            const std::string text = ev.symbol.empty() ? "Rest" : "Chord " + ev.symbol;
            std::fprintf(out, "      %s%s%s  <%u:%u>\n", text.c_str(),
                         ev.value ? (" " + to_text(*ev.value)).c_str() : "", marks(ev).c_str(),
                         ev.loc.line, ev.loc.column);
        }
    }
}

/// @brief ` on trumpet`, or nothing if there is no instrument.
std::string to_text(const InstrumentRef& ref) { return ref.name.empty() ? "" : " on " + ref.name; }

}  // namespace

namespace {

/// @brief Every dynamic, in the order of the enum, with its name.
constexpr std::array<std::string_view, 10> kDynamicNames{"ppp", "pp", "p",   "mp",    "mf",
                                                         "f",   "ff", "fff", "cresc", "dim"};

/// @brief Every mode, in the order of the enum, with its name.
constexpr std::array<std::string_view, 7> kModeNames{"major",  "minor",      "dorian", "phrygian",
                                                     "lydian", "mixolydian", "locrian"};

}  // namespace

/// @brief Every style, in the order of the enum, with its name.
constexpr std::array<std::string_view, 3> kStyleNames{"classical", "jazz", "free"};

std::string_view to_string(Style style) { return kStyleNames[static_cast<std::size_t>(style)]; }

std::optional<Style> style_from_name(std::string_view name) {
    for (std::size_t i = 0; i < kStyleNames.size(); ++i) {
        if (kStyleNames[i] == name) return static_cast<Style>(i);
    }
    return std::nullopt;
}

Style style_of(const Score& score) { return score.style ? score.style->style : Style::Classical; }

const KeySig& key_at(const Score& score, std::size_t bar) {
    const KeySig* key = &score.key;
    for (const KeyChange& change : score.key_changes) {
        if (change.bar > bar) break;
        key = &change.key;
    }
    return *key;
}

const TimeSig& time_at(const Score& score, std::size_t bar) {
    const TimeSig* time = &score.time;
    for (const TimeChange& change : score.time_changes) {
        if (change.bar > bar) break;
        time = &change.time;
    }
    return *time;
}

bool same_key(const KeySig& a, const KeySig& b) {
    return a.tonic.letter == b.tonic.letter && a.tonic.alter == b.tonic.alter && a.mode == b.mode;
}

bool same_time(const TimeSig& a, const TimeSig& b) {
    return a.beats == b.beats && a.beat_unit == b.beat_unit;
}

std::string_view to_string(Dynamic dynamic) {
    return kDynamicNames[static_cast<std::size_t>(dynamic)];
}

std::optional<Dynamic> dynamic_from_name(std::string_view name) {
    for (std::size_t i = 0; i < kDynamicNames.size(); ++i) {
        if (kDynamicNames[i] == name) return static_cast<Dynamic>(i);
    }
    return std::nullopt;
}

std::string_view to_string(TempoChange change) {
    return change == TempoChange::Rit ? "rit" : "accel";
}

std::string_view to_string(Mode mode) { return kModeNames[static_cast<std::size_t>(mode)]; }

std::optional<Mode> mode_from_name(std::string_view name) {
    for (std::size_t i = 0; i < kModeNames.size(); ++i) {
        if (kModeNames[i] == name) return static_cast<Mode>(i);
    }
    return std::nullopt;
}

void dump(std::FILE* out, const Score& score) {
    std::fprintf(out, "Score\n");
    for (const Use& use : score.uses) {
        std::fprintf(out, "  Use \"%s\"  <%u:%u>\n", use.path.c_str(), use.loc.line,
                     use.loc.column);
    }

    std::fprintf(out, "  Key %s %s  <%u:%u>\n", to_text(score.key.tonic).c_str(),
                 std::string(to_string(score.key.mode)).c_str(), score.key.loc.line,
                 score.key.loc.column);
    std::fprintf(out, "  Time %u/%u  <%u:%u>\n", score.time.beats,
                 static_cast<unsigned>(score.time.beat_unit), score.time.loc.line,
                 score.time.loc.column);
    for (const KeyChange& change : score.key_changes) {
        std::fprintf(out, "  Key %s %s from bar %zu  <%u:%u>\n", to_text(change.key.tonic).c_str(),
                     std::string(to_string(change.key.mode)).c_str(), change.bar + 1,
                     change.key.loc.line, change.key.loc.column);
    }
    for (const TimeChange& change : score.time_changes) {
        std::fprintf(out, "  Time %u/%u from bar %zu  <%u:%u>\n", change.time.beats,
                     static_cast<unsigned>(change.time.beat_unit), change.bar + 1,
                     change.time.loc.line, change.time.loc.column);
    }
    if (score.pickup) {
        std::fprintf(out, "  Pickup %u/%u  <%u:%u>\n", score.pickup->beats,
                     static_cast<unsigned>(score.pickup->beat_unit), score.pickup->loc.line,
                     score.pickup->loc.column);
    }
    if (score.tempo) {
        std::fprintf(out, "  Tempo %u  <%u:%u>\n", score.tempo->bpm, score.tempo->loc.line,
                     score.tempo->loc.column);
    }
    if (score.style) {
        std::fprintf(out, "  Style %s  <%u:%u>\n",
                     std::string(to_string(score.style->style)).c_str(), score.style->loc.line,
                     score.style->loc.column);
    }

    for (const Phrase& phrase : score.phrases) {
        std::fprintf(out, "  Phrase %s  <%u:%u>\n", phrase.name.c_str(), phrase.loc.line,
                     phrase.loc.column);
        dump_bars(out, phrase.bars);
    }
    for (const Progression& progression : score.progressions) {
        std::fprintf(out, "  Progression %s  <%u:%u>\n", progression.name.c_str(),
                     progression.loc.line, progression.loc.column);
        dump_bars(out, progression.bars);
    }
    for (const Pattern& pattern : score.patterns) {
        std::fprintf(out, "  Pattern %s  <%u:%u>\n", pattern.name.c_str(), pattern.loc.line,
                     pattern.loc.column);
        for (const DrumRow& row : pattern.rows) {
            std::string cells;
            for (const std::vector<Hit>& bar : row.bars) {
                if (!cells.empty()) cells += " |";
                for (const Hit hit : bar) {
                    cells += hit == Hit::Normal   ? " x"
                             : hit == Hit::Accent ? " X"
                             : hit == Hit::Ghost  ? " g"
                                                  : " .";
                }
            }
            std::fprintf(out, "    Row %s%s  <%u:%u>\n", row.drum.c_str(), cells.c_str(),
                         row.loc.line, row.loc.column);
        }
    }
    if (score.chords) {
        std::fprintf(out, "  Chords%s  <%u:%u>\n", to_text(score.chords->instrument).c_str(),
                     score.chords->loc.line, score.chords->loc.column);
        dump_bars(out, score.chords->bars);
    }
    for (const Voice& voice : score.voices) {
        const std::string from = voice.from ? " from \"" + voice.from->path + "\"" : "";
        std::fprintf(out, "  Voice %s%s%s  <%u:%u>\n", voice.name.c_str(),
                     to_text(voice.instrument).c_str(), from.c_str(), voice.loc.line,
                     voice.loc.column);
        dump_bars(out, voice.bars);
    }
}

}  // namespace fuga::ast