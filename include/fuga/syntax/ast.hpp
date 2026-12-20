///@file ast.hpp
///@brief Abstract syntax tree of fuga score.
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
#include <vector>

#include "fuga/syntax/token.hpp"

namespace fuga::ast {

///@brief A note name without octvae, as written: `C`, `F#`, `Bb`, `E##`.
struct PitchClass {
    char letter = 'C';      ///< `A` to `G``
    std::int8_t alter = 0;  ///< Accidental: -2 (bb), -1 (b), 0, +1 (#), +2 (##)
};

///@brief A note name with octave, as written: `C4`, `Bb2`.
struct Pitch {
    PitchClass pc;           ///< Letter and accidental.
    std::int8_t octave = 4;  ///< Scientific octave: C4 is middle C
};

///@brief A written note value, such as `:4` (quarter) or `:8.` (dotted eight).
struct NoteValue {
    std::uint8_t denominator = 4;  ///< 1, 2, 4, 8, 16 or 32
    bool dotted = false;           ///< True if followed by `.` (1.5 times longer)
    bool triplet = false;          ///< True if followed by `t` (2/3 as long)
};

///@brief Major or minor mode.
enum class Mode : std::uint8_t {
    Major,
    Minor,
};

///@brief Key signature: `Key C major`.
struct KeySig {
    PitchClass tonic;         ///< The tonic, e.g. C.
    Mode mode = Mode::Major;  ///< Major or minor.
    SourceLoc loc;            ///< Location of the `key`keyword.
};

///@brief Time signature: `time 4/4`.
struct TimeSig {
    std::uint32_t beats = 4;     ///< Numerator: beats per bar.
    std::uint8_t beat_unit = 4;  ///< Denominator: note value of one beat.
    SourceLoc loc;               ///< Location of the `time`keyword
};

///@brief Tempo: `tempo 80`.
struct Tempo {
    std::uint32_t bpm = 90;  ///< Quarter notes per minute, 1 to 400.
    SourceLoc loc;           ///< Location of the `tempo` keyword.
};

///@brief Pickup: `pickup 1/4`.
struct Pickup {
    std::uint32_t beats = 1;     ///< Numerator: how many beat units the pickup lasts.
    std::uint8_t beat_unit = 4;  ///< Denominator: note value of one beat unit.
    SourceLoc loc;               ///< Location of the `pickup` keyword.
};

///@brief Whether an event sounds.
enum class EventKind : std::uint8_t {
    Note,
    Rest,
};

///@brief A note or a rest with its duration.
struct Event {
    EventKind kind = EventKind::Note;  ///< Note or rest.
    Pitch pitch;                       ///< Only meaningful then kind is note
    NoteValue value;                   ///< Duration (sticky value already applied).
    bool tied = false;                 ///< Followed by `~`: tied to the next note.
    SourceLoc loc;                     ///< Location of the note or `r`.
};

///@brief The events between two bar lines.
struct Bar {
    std::vector<Event> events;   ///< Never empty after a succesful parse.
    SourceLoc loc;               ///< Location of the first event.
    std::string phrase;          ///< The phrase it comes from. Empty if written in a voice.
    std::size_t phrase_bar = 0;  ///< Its number in that phrase, starting at 1.
};

/// @brief The instrument written after `on`, as in `voice melody on trumpet`.
struct InstrumentRef {
    std::string name;  ///< As written. Empty if there is no `on`.
    SourceLoc loc;     ///< Location of the name.
};

///@brief A named voice: `voice soprano { ... }`.
struct Voice {
    std::string name;          ///< voice name e.g. `soprano`.
    std::vector<Bar> bars;     ///< The bars, in order.
    SourceLoc loc;             ///< Location of the `voice`keyword.
    InstrumentRef instrument;  ///< What plays it. Empty for a choir voice.

    /// @brief True for a voice without an instrument. Only these follow the rules
    ///        of choral writing: parallels, crossings and the SATB ranges.
    [[nodiscard]] bool is_choral() const { return instrument.name.empty(); }
};

/// @brief A named group of bars that voices can use: `phrase chorus { ... }`.
///
/// A phrase makes no sound by itself, only where a voice calls it.
struct Phrase {
    std::string name;       ///< phrase name e.g. `chorus`.
    std::vector<Bar> bars;  ///< The bars, in order.
    SourceLoc loc;          ///< Location of the `phrase` keyword.
};

/// @brief A chord, or a rest, in a list of chords.
struct ChordEvent {
    std::string symbol;              ///< As written, e.g. `Am7`. Empty for a rest.
    std::optional<NoteValue> value;  ///< Duration, or nothing if the bar is shared equally.
    SourceLoc loc;                   ///< Location of the chord or `r`.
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
    std::string name;            ///< Progression name, e.g. `verse`.
    std::vector<ChordBar> bars;  ///< The bars, in order.
    SourceLoc loc;               ///< Location of the `progression` keyword.
};

/// @brief The chords of the score: `chords { verse | F | G7 }`.
struct Chords {
    std::vector<ChordBar> bars;  ///< The bars, in order.
    SourceLoc loc;               ///< Location of the `chords` keyword.
    InstrumentRef instrument;    ///< What plays them. Empty for a piano.
};

/// @brief A whole `.fuga` file.
struct Score {
    KeySig key;                             ///< Key signature.
    TimeSig time;                           ///< Time signature.
    std::optional<Tempo> tempo;             ///< Tempo, if the file declares one.
    std::vector<Voice> voices;              ///< The voices. At least one, unless there are chords.
    std::vector<Phrase> phrases;            ///< Zero or more phrases.
    std::vector<Progression> progressions;  ///< Zero or more progressions.
    std::optional<Chords> chords;           ///< The chords, if the file has them.
    std::optional<Pickup> pickup;           ///< Pickup, if the file declares one.
};

/// @brief Prints the tree in a readable indented form (for `--dump-ast`).
/// @param out   Stream to print to.
/// @param score The tree to print.
void dump(std::FILE* out, const Score& score);

}  // namespace fuga::ast