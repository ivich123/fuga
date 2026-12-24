/// @file chord_tones.cpp
/// @brief Rule `non-chord-tone`: a note that starts with a bar or a chord belongs to the chord.

#include <cstddef>
#include <string>
#include <vector>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/chords.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/theory/duration.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

namespace {

/// @brief Which of the twelve notes of the octave a pitch sounds as: C is 0, B is 11.
int pitch_class(const theory::Pitch& p) { return ((p.midi() % 12) + 12) % 12; }

/// @brief The chord sounding at @p time, or nullptr after the last chord.
const TimedChord* chord_at(const std::vector<TimedChord>& chords, theory::Rational time) {
    for (const TimedChord& c : chords) {
        if (c.start <= time && time < c.end) return &c;
    }
    return nullptr;
}

/// @brief True if the harmony changes at @p c: it is not the chord before it played again,
///        as `F:4. F F:4` plays one F three times.
bool changes(const std::vector<TimedChord>& chords, const TimedChord& c) {
    if (&c == &chords.front()) return true;
    const TimedChord& before = *(&c - 1);
    if (!before.chord || !c.chord) return before.chord.has_value() != c.chord.has_value();
    return to_string(*before.chord) != to_string(*c.chord);
}

/// @brief `C (C E G)`: the symbol and the notes, so the clash is easy to see.
std::string chord_text(const theory::Chord& chord) {
    std::string text = to_string(chord) + " (";
    const std::vector<theory::Pitch> tones = theory::notes(chord, 4);
    for (std::size_t i = 0; i < tones.size(); ++i) {
        std::string name = to_string(tones[i]);
        name.pop_back();  // without the octave
        text += (i == 0 ? "" : " ") + name;
    }
    return text + ")";
}

}  // namespace

void check_chord_tones(const ast::Score& score, DiagnosticEngine& diags) {
    if (!score.chords) return;
    const std::vector<TimedChord> chords = chord_timeline(score);

    const theory::Rational bar = theory::bar_length(score.time.beats, score.time.beat_unit);

    // A pickup is the end of a bar: its first note is not on beat 1.
    const theory::Rational pickup =
        score.pickup ? theory::bar_length(score.pickup->beats, score.pickup->beat_unit) : bar;
    const theory::Rational shift = pickup < bar ? bar - pickup : theory::Rational(0);

    for (const ast::Voice& voice : score.voices) {
        theory::Rational time;   // from the start of the piece
        bool continues = false;  // the previous note is tied to this one
        for (const ast::Bar& b : voice.bars) {
            for (const ast::Event& ev : b.events) {
                const theory::Rational start = time;
                time += theory::note_value(ev.value.denominator, ev.value.dotted, ev.value.triplet);

                const bool held = continues;
                continues = ev.tied;
                if (ev.kind != ast::EventKind::Note || held) continue;

                const TimedChord* timed = chord_at(chords, start);
                if (!timed || !timed->chord) continue;
                const theory::Chord* chord = &*timed->chord;

                // Only where a clash is heard: on the first beat of a bar, or when a new
                // chord comes in. Elsewhere, passing notes and colours are normal.
                theory::Rational in_bar = start + shift;
                while (bar <= in_bar) in_bar -= bar;
                const bool new_chord = start == timed->start && changes(chords, *timed);
                if (in_bar != theory::Rational(0) && !new_chord) continue;

                const int pc = pitch_class(to_theory(ev.pitch));
                bool belongs = false;
                for (const theory::Pitch& tone : theory::notes(*chord, 4)) {
                    belongs = belongs || pitch_class(tone) == pc;
                }
                if (belongs) continue;

                diags.warning(
                    ev.loc, "note " + note_text(ev) + " is not in the chord " + chord_text(*chord),
                    "non-chord-tone");
            }
        }
    }
}

}  // namespace fuga::sema
