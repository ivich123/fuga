/// @file chord_tones.cpp
/// @brief Rule `non-chord-tone`: a note that starts with a bar or a chord belongs to the chord.

#include <cctype>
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

/// @brief Semitones above the root of the tensions a chord takes in jazz: the ninths,
///        elevenths and thirteenths that colour it without clashing.
std::vector<int> tensions_of(const std::string& type) {
    // A dominant takes the altered ones too: b9, #9, #11 and b13.
    if (type == "7" || type == "9") return {1, 2, 3, 6, 8, 9};
    if (type == "m" || type == "m6" || type == "m7" || type == "m9") return {2, 5, 9};
    if (type == "m7b5") return {2, 5, 8};
    if (type == "dim" || type == "dim7") return {2, 5, 8, 11};
    if (type == "aug") return {2, 6};
    // Major chords: 9, #11 and 13. Not the natural 11, which clashes with the third.
    return {2, 6, 9};
}

/// @brief A note's name without the octave: `E` for E4.
std::string name_of(const theory::Pitch& pitch) {
    std::string name = to_string(pitch);
    while (!name.empty() &&
           (std::isdigit(static_cast<unsigned char>(name.back())) || name.back() == '-')) {
        name.pop_back();
    }
    return name;
}

/// @brief `C (C E G)`: the symbol and the notes, so the clash is easy to see. A bass that
/// is not one of them is named apart: `F/G (F A C, G in the bass)`.
std::string chord_text(const theory::Chord& chord) {
    std::string text = to_string(chord) + " (";
    const std::vector<theory::Pitch> tones = theory::notes(chord, 4);
    bool bass_in_chord = false;
    for (std::size_t i = 0; i < tones.size(); ++i) {
        text += (i == 0 ? "" : " ") + name_of(tones[i]);
        if (chord.bass && theory::pitch_class(tones[i]) == theory::pitch_class(*chord.bass)) {
            bass_in_chord = true;
        }
    }
    if (chord.bass && !bass_in_chord) text += ", " + name_of(*chord.bass) + " in the bass";
    return text + ")";
}

}  // namespace

void check_chord_tones(const ast::Score& score, DiagnosticEngine& diags) {
    if (!score.chords) return;
    const std::vector<TimedChord> chords = chord_timeline(score);
    const bool jazz = ast::style_of(score) == ast::Style::Jazz;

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

                const int pc = theory::pitch_class(to_theory(ev.pitch));
                bool belongs = false;
                for (const theory::Pitch& tone : theory::notes(*chord, 4)) {
                    belongs = belongs || theory::pitch_class(tone) == pc;
                }
                // The note in the bass of `C/E` belongs to it, even when it is not in C.
                if (chord->bass && theory::pitch_class(*chord->bass) == pc) belongs = true;
                if (!belongs && jazz) {
                    const int above =
                        (pc - theory::pitch_class(theory::Pitch{chord->root, chord->alter, 4}) +
                         12) %
                        12;
                    for (const int t : tensions_of(chord->type)) belongs = belongs || above == t;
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
