/// @file checks.hpp
/// @brief Semantic checks: the musical rules applied to a parsed score.
///
/// Each check reads the AST and reports problems to the DiagnosticEngine,
/// using its own rule id (see docs/rules.md). Checks never modify the AST.
/// One check per file in lib/sema/checks/, like LLVM passes.

#pragma once

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"

namespace fuga::sema {

/// @brief Rule `bar-length` (error): every bar must last exactly what the
///        time signature says.
///
/// In `time 4/4` a bar must add up to one whole note; in `time 3/4` to three
/// quarters. Applies to every bar, the last one included. With a valid `pickup`
/// line, the first bar of each voice must last the pickup instead, and the last
/// bar of the piece may be either full or shortened to complete the pickup.
void check_bar_length(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `range` (warning): every note must lie within the range of
/// its voice
///
/// Ranges are known for `soprano`, `alto`, `tenor`, and `bass`(see
/// docs/rules.md), and for every instrument, which is used instead if the voice
/// has one. Other voices are not checked. Notes are compared
/// by how they sound, so B#3 counts as C4. The second note of a tie is the same
/// sound as the first, so it is not reported again.
void check_range(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rules `parallel-fifths` and `parallel-octaves` (warnings): two
///        voices must not move from a perfect fifth (or octave) to another.
///
/// Uses the timeline: for every pair of consecutive slices and every pair of
/// voices, if both voices move in the same direction and the interval between
/// them is a perfect fifth (or an octave or unison, compound included) in both
/// slices, it is reported. A held or repeated note is not motion, and a rest breaks the line.
/// Only voices without an instrument are checked: in a band, parallels are normal.
void check_parallels(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `voice-crossing` (warning): a voice must not sound above a
///        higher one, such as the alto above the soprano.
///
/// Only `soprano`, `alto`, `tenor` and `bass` are checked, without an instrument
/// and whatever order they are declared in. Each crossing is reported once, when it starts, at the
/// note that causes it. A unison is not a crossing.
void check_voice_crossing(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `unknown-instrument` (error): the name after `on` must be one of
///        theory::instruments.
void check_instruments(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `dynamics` (error): `@cresc` must lead to a louder level written after it,
///        and `@dim` to a softer one: `@p @cresc C4 D4 @f E4`.
void check_dynamics(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `tempo` (error): the voices and the chords agree on the tempo at each
///        moment, `tempo rit` leads to a slower tempo written after it, and `tempo accel`
///        to a faster one: `tempo rit C4 D4 | tempo 60 E4`.
void check_tempo(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `unknown-drum` (error): each row of a pattern must name a drum of the kit:
///        `kick`, `snare`, `hat`... (see theory::drums()).
void check_drums(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `unknown-chord` (error): every chord symbol must be one of those
///        listed in theory::parse_chord.
void check_chords(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `pickup` (error): a pickup must be shorter than a whole bar.
///
/// `pickup 3/4` in `time 3/4` is a full bar, not a pickup. Scores without a
/// `pickup` line are not checked.
void check_pickup(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `tie` (error): a tie must join two notes of the same pitch.
///
/// A note followed by `~` must be followed, in the same voice, by a note with
/// the same spelling and octave (`C4:2~ C4:4`), even across a bar line. A tie
/// at the end of a voice, or into a rest or a different note, is an error.
void check_ties(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `voice-length` (warning): every voice, and the chords, must have as many
///        bars as the longest part, so that they all end together.
///
/// Bars are counted with the calls expanded, and a pickup counts as a bar. Each shorter
/// part is reported at its `voice` or `chords` keyword, naming the longest part.
void check_voice_length(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Rule `non-chord-tone` (warning): a note that starts on the first beat of a bar,
///        or when a new chord comes in, must be a note of that chord.
///
/// That is where a clash is heard. Elsewhere, passing notes and colours such as a sixth or
/// a ninth are normal. A note tied from before is not checked either: it is a suspension.
/// Notes are compared by how they sound, so B# is C. In jazz, the tensions of the chord
/// count as its notes: the ninth of a C, or the flat ninth of a C7.
void check_chord_tones(const ast::Score& score, DiagnosticEngine& diags);

/// @brief Runs the checks, in a fixed order: every error, and the warnings that the style of
///        the piece asks for (see ast::Style). Classical has them all; jazz leaves out the
///        parallels and the crossings; free leaves out non-chord-tone too.
/// @pre The score was parsed without errors (the checks assume a complete tree).
void run_all_checks(const ast::Score& score, DiagnosticEngine& diags);

}  // namespace fuga::sema