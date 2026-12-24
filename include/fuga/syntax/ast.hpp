/// @file ast.hpp
/// @brief Abstract syntax tree of fuga score.
///
/// The AST mirrors what the user wrote, already decoded into numbers:
/// `Bb3:8.` becomes a Pitch {letter 'B', alter -1, octave 3} with a
/// NoteValue {denominator 8, dotted}. Sticky durations are already resolved:
///
/// Musical meaning (MIDI numbers, intervals, onsets in the bar) is computed
/// later, by the semantic phase.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "fuga/syntax/token.hpp"

namespace fuga::ast {

/// @brief A note name without octave, as written: `C`, `F#`, `Bb`, `E##`.
struct PitchClass {
    char letter = 'C';      ///< `A` to `G``
    std::int8_t alter = 0;  ///< Accidental: -2 (bb), -1 (b), 0, +1 (#), +2 (##)
};

/// @brief A note name with octave, as written: `C4`, `Bb2`.
struct Pitch {
    PitchClass pc;           ///< Letter and accidental.
    std::int8_t octave = 4;  ///< Scientific octave: C4 is middle C
};

/// @brief A written note value, such as `:4` (quarter) or `:8.` (dotted eighth).
struct NoteValue {
    std::uint8_t denominator = 4;  ///< 1, 2, 4, 8, 16 or 32
    bool dotted = false;           ///< True if followed by `.` (1.5 times longer)
    bool triplet = false;          ///< True if followed by `t` (2/3 as long)
};

/// @brief The mode of a key: major, minor, or one of the church modes.
enum class Mode : std::uint8_t {
    Major,       ///< C D E F G A B (also called ionian)
    Minor,       ///< A B C D E F G (aeolian)
    Dorian,      ///< D E F G A B C: minor, with a major sixth
    Phrygian,    ///< E F G A B C D: minor, with a minor second
    Lydian,      ///< F G A B C D E: major, with an augmented fourth
    Mixolydian,  ///< G A B C D E F: major, with a minor seventh
    Locrian,     ///< B C D E F G A: diminished fifth
};

/// @brief The name of a mode, as written after `key`: `dorian`.
std::string_view to_string(Mode mode);

/// @brief The mode called @p name, or std::nullopt if there is none.
std::optional<Mode> mode_from_name(std::string_view name);

/// @brief Key signature: `key C major`.
struct KeySig {
    PitchClass tonic;         ///< The tonic, e.g. C.
    Mode mode = Mode::Major;  ///< Its mode.
    SourceLoc loc;            ///< Location of the `key` keyword.
};

/// @brief Time signature: `time 4/4`.
struct TimeSig {
    std::uint32_t beats = 4;     ///< Numerator: beats per bar.
    std::uint8_t beat_unit = 4;  ///< Denominator: note value of one beat.
    SourceLoc loc;               ///< Location of the `time` keyword
};

/// @brief Tempo: `tempo 80`, in the header or in the music, where it changes it.
struct Tempo {
    std::uint32_t bpm = 90;  ///< Quarter notes per minute, 1 to 400.
    SourceLoc loc;           ///< Location of the `tempo` keyword.
};

/// @brief A gradual change of tempo, up to the next tempo written.
enum class TempoChange : std::uint8_t {
    Rit,    ///< `tempo rit`: slower and slower.
    Accel,  ///< `tempo accel`: faster and faster.
};

/// @brief The name of a change of tempo, as written after `tempo`: `rit`.
std::string_view to_string(TempoChange change);

/// @brief `tempo rit` or `tempo accel` written in the music.
struct TempoChangeMark {
    TempoChange change = TempoChange::Rit;  ///< Which one.
    SourceLoc loc;                          ///< Location of the `tempo` keyword.
};

/// @brief The style of a piece, which decides the warnings that apply to it.
enum class Style : std::uint8_t {
    Classical,  ///< Every rule, as in a chorale. The default.
    Jazz,       ///< No parallels or crossings, and the tensions of a chord are not clashes.
    Free,       ///< Only the warnings that always matter: range and the length of the parts.
};

/// @brief The name of a style, as written after `style`: `jazz`.
std::string_view to_string(Style style);

/// @brief The style called @p name, or std::nullopt if there is none.
std::optional<Style> style_from_name(std::string_view name);

/// @brief The style line: `style jazz`.
struct StyleLine {
    Style style = Style::Classical;  ///< Which one.
    SourceLoc loc;                   ///< Location of the `style` keyword.
};

/// @brief Pickup: `pickup 1/4`.
struct Pickup {
    std::uint32_t beats = 1;     ///< Numerator: how many beat units the pickup lasts.
    std::uint8_t beat_unit = 4;  ///< Denominator: note value of one beat unit.
    SourceLoc loc;               ///< Location of the `pickup` keyword.
};

/// @brief How loud the notes that follow are: `@p`, `@f`, or a gradual change.
enum class Dynamic : std::uint8_t {
    PPP,    ///< `@ppp`
    PP,     ///< `@pp`
    P,      ///< `@p`
    MP,     ///< `@mp`
    MF,     ///< `@mf`: the default
    F,      ///< `@f`
    FF,     ///< `@ff`
    FFF,    ///< `@fff`
    Cresc,  ///< `@cresc`: louder and louder, up to the next level written
    Dim,    ///< `@dim`: softer and softer, down to the next level written
};

/// @brief The name of a dynamic, as written after `@`: `mf`.
std::string_view to_string(Dynamic dynamic);

/// @brief The dynamic called @p name (without the `@`), or std::nullopt if there is none.
std::optional<Dynamic> dynamic_from_name(std::string_view name);

/// @brief One move of a note by a call: along the scale, `theme(up 3)`, or by an exact
///        interval, `theme(up major 2)`.
struct Shift {
    int steps = 0;                 ///< Letter steps, negative for down: 7 is an octave up.
    std::optional<int> semitones;  ///< For an exact interval, its size: 2 for a major second.
};

/// @brief How calls move a note: the moves of each call around it, the innermost first.
struct Move {
    std::vector<Shift> shifts;  ///< In the order they are made.
    std::string phrase;         ///< The last phrase called that moved it, for the messages.
    SourceLoc loc;              ///< Where that call is written.
};

/// @brief Whether an event sounds.
enum class EventKind : std::uint8_t {
    Note,
    Rest,
};

/// @brief A note or a rest with its duration.
struct Event {
    EventKind kind = EventKind::Note;  ///< Note or rest.
    Pitch pitch;                       ///< Only meaningful then kind is note
    NoteValue value;                   ///< Duration (sticky value already applied).
    bool tied = false;                 ///< Followed by `~`: tied to the next note.
    SourceLoc loc;                     ///< Location of the note or `r`.
    /// @brief The note as written, if a call moved it, as `theme(down 8)` does: `pitch`
    ///        is then the note that sounds. Set by expand(), with the first one written.
    std::optional<Pitch> written;
    std::optional<Dynamic> dynamic;  ///< A level written just before it: `@p C4`.
    std::optional<Dynamic> change;   ///< `@cresc` or `@dim` written just before it.
    std::optional<Tempo> tempo;      ///< A tempo written just before it: `tempo 120 C4`.
    std::optional<TempoChangeMark> tempo_change;  ///< `tempo rit` written just before it.
    std::optional<KeySig> key;    ///< A new key, at the start of a bar: `key D major F#4`.
    std::optional<TimeSig> time;  ///< A new time signature, at the start of a bar.
    /// @brief How far the calls that play it move it along the scale. expand() moves it at
    ///        the end, once it knows the key of the bar where it sounds.
    std::optional<Move> move;
};

/// @brief The events between two bar lines.
struct Bar {
    std::vector<Event> events;   ///< Never empty after a successful parse.
    SourceLoc loc;               ///< Location of the first event.
    std::string phrase;          ///< The phrase it comes from. Empty if written in a voice.
    std::size_t phrase_bar = 0;  ///< Its number in that phrase, starting at 1.
    /// @brief True for a bar of a drum pattern: its rests last a whole bar of the time
    ///        signature where it is played, whatever it is.
    bool fills_bar = false;
};

/// @brief The instrument written after `on`, as in `voice melody on trumpet`.
struct InstrumentRef {
    std::string name;  ///< As written. Empty if there is no `on`.
    SourceLoc loc;     ///< Location of the name.
};

/// @brief A call to a phrase or a progression: `ground`, `theme(down 8)`.
///
/// The parser keeps calls as they are written. expand() replaces them with the
/// bars they stand for, once every phrase of the file is known.
struct Call {
    std::string name;  ///< The phrase or progression called.
    int steps = 0;     ///< How many steps of the scale to move it: 7 is `(up 8)`.
    /// @brief `(up major 2)`: the size in semitones of an exact interval, 2. Nothing to move
    ///        along the scale.
    std::optional<int> semitones;
    SourceLoc loc;                   ///< Location of the name.
    std::optional<Dynamic> dynamic;  ///< Written before it, `@f chorus`: how loud it starts.
    std::optional<Dynamic> change;   ///< `@cresc` or `@dim` written before it.
    std::optional<Tempo> tempo;      ///< Written before it, `tempo 120 chorus`: from its start.
    std::optional<TempoChangeMark> tempo_change;  ///< `tempo rit` written before it.
    std::optional<KeySig> key;    ///< Written before it, `key D major chorus`: from its start.
    std::optional<TimeSig> time;  ///< Written before it, `time 3/4 waltz`: from its start.
};

/// @brief A call to @p name, written at @p loc, with nothing written before it.
inline Call call_to(std::string name, SourceLoc loc) {
    Call call;
    call.name = std::move(name);
    call.loc = loc;
    return call;
}

/// @brief What the body of a voice, phrase or list of chords is made of: bars
///        written there, or calls. `BarT` is Bar for notes and ChordBar for chords.
template <typename BarT>
using Part = std::variant<BarT, Call>;

/// @brief A file named by the piece: `use "lib/riffs.fuga"`, or the `from` of a voice.
struct Use {
    std::string path;  ///< As written, without the quotes. Relative to this file.
    SourceLoc loc;     ///< Location of `use` or `from`, for errors such as use-not-found.
};

/// @brief How a cell of a drum grid is played.
enum class Hit : std::uint8_t {
    Rest,    ///< `.`: nothing.
    Normal,  ///< `x`: a hit.
    Accent,  ///< `X`: a louder hit.
    Ghost,   ///< `g`: a ghost note, barely touched.
};

/// @brief One row of a drum grid: a drum and its cells, bar by bar.
struct DrumRow {
    std::string drum;                    ///< As written: `kick`. Checked against the kit later.
    std::vector<std::vector<Hit>> bars;  ///< The cells of each bar. Never empty after a parse.
    SourceLoc loc;                       ///< Location of the name of the drum.
};

/// @brief A drum pattern: `pattern rock { hat x x x x | kick x . . x }`.
///
/// A bar lasts a whole bar of the time signature, split into as many equal cells as it
/// has: 8 cells in 4/4 are eighths, 12 are triplet eighths. Every row has the same bars,
/// with the same number of cells in each.
struct Pattern {
    std::string name;           ///< e.g. `rock`.
    std::vector<DrumRow> rows;  ///< One per drum, in the order written.
    SourceLoc loc;              ///< Location of the `pattern` keyword.
};

/// @brief A hit of a voice on drums: a cell of a pattern, placed in the voice.
///
/// Its time is a cell of a bar, not a duration: the bar lasts what the time signature
/// says, and its cells split it equally. So a hit at cell 2 of 8 starts a quarter into a
/// bar of 4/4.
struct DrumHit {
    std::size_t bar = 0;    ///< Which bar of the voice, from 0.
    std::size_t cell = 0;   ///< Which cell of that bar, from 0.
    std::size_t cells = 1;  ///< How many cells the bar has.
    std::string drum;       ///< `kick`, `snare`...
    Hit hit = Hit::Normal;  ///< Normal, accent or ghost: never a rest.
    SourceLoc loc;          ///< Where its row is written.
};

/// @brief A named voice: `voice soprano { ... }`.
struct Voice {
    std::string name;              ///< voice name e.g. `soprano`.
    std::vector<Part<Bar>> parts;  ///< As written: bars and calls.
    std::vector<Bar> bars;         ///< The bars to play, calls expanded. Filled by expand().
    SourceLoc loc;                 ///< Location of the `voice` keyword.
    InstrumentRef instrument;      ///< What plays it. Empty for a choir voice.
    /// @brief `voice bass from "parts/bass.fuga"`: the file it comes from. The loader
    ///        fills in its parts and instrument with those of the voice of that name there.
    std::optional<Use> from;

    /// @brief The hits of a voice on drums, filled by expand(). Its `bars` are then
    ///        rests that last as long as its bars, so the length checks still see them.
    std::vector<DrumHit> hits;

    /// @brief True for a voice without an instrument. Only these follow the rules
    ///        of choral writing: parallels, crossings and the SATB ranges.
    [[nodiscard]] bool is_choral() const { return instrument.name.empty(); }

    /// @brief True for a voice on drums: `voice beat on drums { rock * 4 }`. It plays
    ///        patterns, not notes.
    [[nodiscard]] bool is_drums() const { return instrument.name == "drums"; }
};

/// @brief A named group of bars that voices can use: `phrase chorus { ... }`.
///
/// A phrase makes no sound by itself, only where a voice calls it.
struct Phrase {
    std::string name;              ///< phrase name e.g. `chorus`.
    std::vector<Part<Bar>> parts;  ///< As written: bars and calls.
    std::vector<Bar> bars;         ///< Its bars, calls expanded. Filled by expand().
    SourceLoc loc;                 ///< Location of the `phrase` keyword.
};

/// @brief A chord, or a rest, in a list of chords.
struct ChordEvent {
    std::string symbol;              ///< As written, e.g. `Am7`. Empty for a rest.
    std::optional<NoteValue> value;  ///< Duration, or nothing if the bar is shared equally.
    SourceLoc loc;                   ///< Location of the chord or `r`.
    std::optional<Dynamic> dynamic;  ///< A level written just before it: `@p C`.
    std::optional<Dynamic> change;   ///< `@cresc` or `@dim` written just before it.
    std::optional<Tempo> tempo;      ///< A tempo written just before it.
    std::optional<TempoChangeMark> tempo_change;  ///< `tempo rit` written just before it.
    std::optional<KeySig> key;    ///< A new key, at the start of a bar: `key D major D`.
    std::optional<TimeSig> time;  ///< A new time signature, at the start of a bar.
};

/// @brief The chords between two bar lines. Either all have a duration or none.
struct ChordBar {
    std::vector<ChordEvent> events;   ///< Never empty after a successful parse.
    SourceLoc loc;                    ///< Location of the first event.
    std::string progression;          ///< The progression it comes from, if any.
    std::size_t progression_bar = 0;  ///< Its number in that progression, starting at 1.
};

/// @brief A named list of chords: `progression verse { C | Am7 }`.
struct Progression {
    std::string name;                   ///< Progression name, e.g. `verse`.
    std::vector<Part<ChordBar>> parts;  ///< As written: bars and calls.
    std::vector<ChordBar> bars;         ///< Its bars, calls expanded. Filled by expand().
    SourceLoc loc;                      ///< Location of the `progression` keyword.
};

/// @brief The chords of the score: `chords { verse | F | G7 }`.
struct Chords {
    std::vector<Part<ChordBar>> parts;  ///< As written: bars and calls.
    std::vector<ChordBar> bars;         ///< The bars to play, calls expanded. Filled by expand().
    SourceLoc loc;                      ///< Location of the `chords` keyword.
    InstrumentRef instrument;           ///< What plays them. Empty for a piano.
};

/// @brief A key written in the music, in force from the start of a bar on.
struct KeyChange {
    std::size_t bar = 0;  ///< Which bar, from 0: the pickup, if there is one, is bar 0.
    KeySig key;           ///< The new key, where it was written.
};

/// @brief A time signature written in the music, in force from the start of a bar on.
struct TimeChange {
    std::size_t bar = 0;  ///< Which bar, from 0: the pickup, if there is one, is bar 0.
    TimeSig time;         ///< The new time signature, where it was written.
};

/// @brief A whole `.fuga` file.
struct Score {
    std::vector<Use> uses;  ///< The libraries it uses, in order. Empty if none.
    KeySig key;             ///< The key it starts in.
    TimeSig time;           ///< The time signature it starts with.
    /// @brief Where the music changes the key, by bar, written in any voice or in the
    ///        chords. Filled by expand(). Empty if it never changes.
    std::vector<KeyChange> key_changes;
    /// @brief Where the music changes the time signature, likewise.
    std::vector<TimeChange> time_changes;
    std::optional<Tempo> tempo;             ///< The tempo it starts with, if the header has one.
    std::vector<Voice> voices;              ///< The voices. At least one, unless there are chords.
    std::vector<Phrase> phrases;            ///< Zero or more phrases.
    std::vector<Progression> progressions;  ///< Zero or more progressions.
    std::vector<Pattern> patterns;          ///< Zero or more drum patterns.
    std::optional<Chords> chords;           ///< The chords, if the file has them.
    std::optional<Pickup> pickup;           ///< Pickup, if the file declares one.
    std::optional<StyleLine> style;         ///< Style, if the file declares one.
};

/// @brief The declaration called @p name in @p declared (voices, phrases, progressions),
///        or nullptr if there is none.
template <typename T>
const T* find_by_name(const std::vector<T>& declared, std::string_view name) {
    for (const T& d : declared) {
        if (d.name == name) return &d;
    }
    return nullptr;
}

/// @brief The key of bar @p bar (from 0) of @p score: the last one written up to it.
const KeySig& key_at(const Score& score, std::size_t bar);

/// @brief The time signature of bar @p bar (from 0) of @p score, likewise.
const TimeSig& time_at(const Score& score, std::size_t bar);

/// @brief True if @p a and @p b are the same key: same tonic and mode.
bool same_key(const KeySig& a, const KeySig& b);

/// @brief True if @p a and @p b are the same time signature: `time 6/8` is not `time 3/4`.
bool same_time(const TimeSig& a, const TimeSig& b);

/// @brief The style of @p score: the one it declares, or classical.
Style style_of(const Score& score);

/// @brief Prints the tree in a readable indented form (for `--dump-ast`).
/// @param out   Stream to print to.
/// @param score The tree to print.
void dump(std::FILE* out, const Score& score);

}  // namespace fuga::ast