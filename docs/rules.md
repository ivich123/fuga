# Fuga: rules (v0.1)

Every diagnostic carries an id in brackets, like clang warnings:

```
parallel_fifths.fuga:10:22: warning: parallel fifths between 'soprano' and 'bass' (E5-A2 -> D5-G2) [parallel-fifths]
```

Format: `<file>:<line>:<column>: <error|warning>: <message> [<rule-id>]`

Each one is followed by the line it points at, with the token marked, as Clang does:

```
canon.fuga:20:15: warning: 'alto' crosses above 'soprano' (D5 over C#5) [voice-crossing]
   20 |   F#5:4 E5 D5 C#5 | B4 A4 B4 C#5 |
      |               ^~~
```

Diagnostics are sorted by file and line, and printed to stderr, in color if it is a terminal (set
`NO_COLOR` to turn colors off). **Errors** stop the MIDI output and make `fugac`
exit with code 1; **warnings** don't.

| Rule id            | Severity | Implemented in                                                         |
|--------------------|----------|------------------------------------------------------------------------|
| `syntax`           | error    | [`lib/syntax/`](../lib/syntax/) (lexer and parser)                     |
| `duplicate-voice`  | error    | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp)                    |
| `duplicate-phrase` | error    | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp), [`loader.cpp`](../lib/syntax/loader.cpp) |
| `unknown-phrase`   | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `recursive-phrase` | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `too-many-bars`    | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp), [`parser.cpp`](../lib/syntax/parser.cpp) |
| `duplicate-progression` | error | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp), [`loader.cpp`](../lib/syntax/loader.cpp) |
| `unknown-progression` | error | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `recursive-progression` | error | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                |
| `misplaced-use`    | error    | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp)                    |
| `not-a-library`    | error    | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp)                    |
| `use-not-found`    | error    | [`lib/syntax/loader.cpp`](../lib/syntax/loader.cpp)                    |
| `recursive-use`    | error    | [`lib/syntax/loader.cpp`](../lib/syntax/loader.cpp)                    |
| `unknown-voice`    | error    | [`lib/syntax/loader.cpp`](../lib/syntax/loader.cpp)                    |
| `not-a-part`       | error    | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp)                    |
| `unknown-chord`    | error    | [`lib/sema/checks/chords.cpp`](../lib/sema/checks/chords.cpp)          |
| `unknown-instrument` | error  | [`lib/sema/checks/instruments.cpp`](../lib/sema/checks/instruments.cpp) |
| `unknown-drum`     | error    | [`lib/sema/checks/drums.cpp`](../lib/sema/checks/drums.cpp)            |
| `unknown-pattern`  | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `duplicate-pattern` | error   | [`lib/syntax/parser.cpp`](../lib/syntax/parser.cpp)                    |
| `pickup`           | error    | [`lib/sema/checks/pickup.cpp`](../lib/sema/checks/pickup.cpp)          |
| `bar-length`       | error    | [`lib/sema/checks/bar_length.cpp`](../lib/sema/checks/bar_length.cpp)  |
| `tie`              | error    | [`lib/sema/checks/ties.cpp`](../lib/sema/checks/ties.cpp)              |
| `dynamics`         | error    | [`lib/sema/checks/dynamics.cpp`](../lib/sema/checks/dynamics.cpp)      |
| `tempo`            | error    | [`lib/sema/checks/tempo.cpp`](../lib/sema/checks/tempo.cpp)            |
| `key-change`       | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `time-change`      | error    | [`lib/syntax/expand.cpp`](../lib/syntax/expand.cpp)                    |
| `range`            | warning  | [`lib/sema/checks/range.cpp`](../lib/sema/checks/range.cpp)            |
| `parallel-fifths`  | warning  | [`lib/sema/checks/parallels.cpp`](../lib/sema/checks/parallels.cpp)    |
| `parallel-octaves` | warning  | [`lib/sema/checks/parallels.cpp`](../lib/sema/checks/parallels.cpp)    |
| `voice-crossing`   | warning  | [`lib/sema/checks/voice_crossing.cpp`](../lib/sema/checks/voice_crossing.cpp) |
| `voice-length`     | warning  | [`lib/sema/checks/voice_length.cpp`](../lib/sema/checks/voice_length.cpp) |
| `non-chord-tone`   | warning  | [`lib/sema/checks/chord_tones.cpp`](../lib/sema/checks/chord_tones.cpp) |
| `directive`        | warning  | [`lib/sema/directives.cpp`](../lib/sema/directives.cpp)                |

The semantic checks (`unknown-instrument`, `unknown-chord`, `non-chord-tone`, `pickup`, `bar-length`, `voice-length`, `tie`, `dynamics`, `tempo`, `range`,
parallels, `voice-crossing`) only run when the parser reported no errors, because they assume a complete syntax tree.

## Styles

`style jazz`, the last line of the header, says which warnings suit the music. Errors are
the same in every style.

| Warning                                | `classical` (default) | `jazz`             | `free` |
|----------------------------------------|-----------------------|--------------------|--------|
| `range`, `voice-length`                | yes                   | yes                | yes    |
| `non-chord-tone`                       | yes                   | yes, with tensions | no     |
| `parallel-fifths`, `parallel-octaves`  | yes                   | no                 | no     |
| `voice-crossing`                       | yes                   | no                 | no     |

In jazz, the tensions of a chord count as its notes: the 9th, #11 and 13th of a major chord,
the 9th, 11th and 13th of a minor one, and on a dominant the altered ones too (b9, #9, b13).
The natural 11th of a major chord still clashes with its third, so it is still reported.

## Allowing a warning

`// fuga: allow <rule>` silences a rule where breaking it is intended:

- **At the end of a line of music**, it applies to that line. This is the line shown in
  the warning.
- **Alone on its line**, it applies to the next line of music, skipping blank lines and
  other comments.
- **Several rules** are separated by commas: `// fuga: allow range, voice-crossing`.
- **A reason** can follow in a second comment: `// fuga: allow range // deep basses`.

Only warnings can be allowed: `range`, `parallel-fifths`, `parallel-octaves`,
`voice-crossing`, `voice-length` and `non-chord-tone`. A warning that involves two voices is silenced on the line it points at.

A directive only acts on its own file: one in a piece does not silence a warning in a file
it uses, even on a line with the same number.

Warnings about the notes of a phrase point at the phrase, so allowing a rule there
allows it in every call. If the call moves the phrase, the message shows the note that
sounds, and how it is written in the phrase: `theme(down 8)` with a G4 is reported as
`G3 (written G4)`.

## `directive` (warning)

A `// fuga:` comment has a mistake: an unknown rule, a rule that is an error, or a word
other than `allow`. It is reported so that a typo does not go unnoticed.

```
allow_unknown_rule.fuga:8:37: warning: unknown rule 'rnage' [directive]
```

---

## `syntax` (error)

The file does not follow the [grammar](grammar.ebnf). Some examples:

- unexpected characters or malformed notes (`C44`, `Bb#3`, `Q`);
- an invalid duration (`:3`; valid values are 1, 2, 4, 8, 16 and 32, optionally
  followed by `.` (dotted) or `t` (triplet), but not both: `:8.t` is an error; written without leading zeros: `:04` is an error);
- an invalid time signature (beats must be 1 to 64, the beat unit 1, 2, 4, 8, 16 or 32);
- an invalid tempo (`tempo 500`; it must be 1 to 400) or a `tempo` line before `time`;
- an invalid pickup (`pickup 1/5`; same numbers as `time`) or a `pickup` line after `tempo`;
- a key note with an octave (`key C4 major`), or a mode that does not exist (`key C blues`;
  the modes are `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian` and `locrian`);
- a tied rest (`r:2~`);
- a `use` without a file name in quotes (`use 42`, `use ""`);
- an invalid transposition: `theme(down 0)`, `theme(8)`, or one that moves a note out of
  the octaves 0 to 9;
- a repeat without a number, or with 0 (`ground * 0`), something after it other than a
  bar line (`C4:1 * 2 D4:1`), or a `*` with nothing before it;
- an empty bar, a voice without notes, a missing `}`, or a file without voices.

The parser recovers from errors, so a single run reports every syntax error instead
of stopping at the first one. For example, after an invalid duration it keeps the
previous duration and goes on parsing.

```
invalid_duration.fuga:8:24: error: invalid duration ':3' (expected 1, 2, 4, 8, 16 or 32, with an optional '.' or 't') [syntax]
```

## `duplicate-voice` (error)

Two voices have the same name. Voice names identify the voices in diagnostics and
in the MIDI tracks, so they must be unique. The first voice is kept and the second
one is discarded.

```
duplicate_voice.fuga:9:1: error: voice 'soprano' is already declared at line 7 [duplicate-voice]
```

## `duplicate-phrase` (error)

Two phrases have the same name. The first one is kept. A phrase and a voice may share a
name.

The two can be in different files. Then the one read later is the duplicate, and the
message says where the first one is. The files a piece uses are read before it, so the
duplicate is the phrase of the piece:

```
use_duplicate.fuga:10:1: error: phrase 'ground' is already declared in lib/riffs.fuga:4 [duplicate-phrase]
```

## `unknown-phrase` (error)

A voice or a phrase calls a phrase that is not declared anywhere: not in the file, and not
in the files it uses.

```
unknown_phrase.fuga:9:39: error: unknown phrase 'chorus' [unknown-phrase]
```

## `recursive-phrase` and `recursive-progression` (errors)

A phrase calls itself, directly or through others, so it would never end. The message shows
the calls that make the cycle:

```
recursive_phrase.fuga:10:19: error: phrase 'a' calls itself: a -> b -> a [recursive-phrase]
```

## `too-many-bars` (error)

Once its calls are expanded, a voice, phrase or list of chords would have more than 10,000
bars. A few phrases that each call the previous one twice are enough to ask for millions.
A single repeat of more than 10,000 (`r:1 * 99999`) is reported too, where it is written.

## `duplicate-progression` and `unknown-progression` (errors)

The same as `duplicate-phrase` and `unknown-phrase`, for the named lists of chords.

## Using other files

`use "lib/riffs.fuga"` reads the phrases and progressions of another file. The path is
relative to the file that writes it. A used file is a *library*: it has no header and
nothing to play, and it can use other libraries. A file reached by two paths is read once.

### `misplaced-use` (error)

`use` lines go first, before the header (in a library, before its phrases). One written
later is still used, so the calls to its phrases do not add more errors.

```
use_after_header.fuga:8:1: error: 'use' lines must come first [misplaced-use]
```

### `not-a-library` (error)

A used file declares something only a piece can: a voice, `chords`, or a line of the
header (`key`, `time`, `tempo`, `pickup`). It is left out, and the rest of the file is still
read, so its phrases can be called.

```
lib/not_a_library.fuga:5:1: error: a used file can only declare phrases and progressions, not 'voice' [not-a-library]
```

### `use-not-found` (error)

The file named in a `use` cannot be read. The message shows the path it looked for.

```
use_not_found.fuga:4:1: error: cannot read the file 'lib/nope.fuga' [use-not-found]
```

### `recursive-use` (error)

Files use each other in a circle, so reading them would never end. It is reported at the
`use` that closes the circle, with the files that make it:

```
lib/cycle_pong.fuga:4:1: error: file 'lib/cycle_ping.fuga' uses itself: lib/cycle_ping.fuga -> lib/cycle_pong.fuga -> lib/cycle_ping.fuga [recursive-use]
```

When two files need each other, move what they share to a third one that both use.

### Voices from other files

`voice bass from "parts/bass.fuga"` takes the voice called `bass` from that file, with its
instrument and the phrases it calls. That file is a *file of parts*: voices, phrases and
progressions, with no header and no chords. One file can hold several voices, and two voices
taken from it read it once. A missing file is `use-not-found`, and a circle of files is
`recursive-use`.

### `unknown-voice` (error)

The file has no voice of that name, or it is used as a library, which has no voices.

```
unknown_voice.fuga:7:13: error: file 'lib/band.fuga' has no voice 'drums' [unknown-voice]
```

### `not-a-part` (error)

A file of parts declares something only the piece can: a line of the header, the chords, or
a voice taken from yet another file.

```
lib/with_header.fuga:3:1: error: a file of parts can only declare voices, phrases and progressions, not 'key' [not-a-part]
```

## `unknown-chord` (error)

The symbol is not a chord that Fuga knows: the types are listed in the
[grammar](grammar.ebnf). After `/` comes a note name for the bass, so `C/H` and `C/Em` are
not chords either. Progressions are checked even if they are never used.

```
unknown_chord.fuga:7:25: error: unknown chord 'Amin' [unknown-chord]
```

The other rules about notes (`range`, parallels, `voice-crossing`) look only at the voices,
not at the notes of the chords.

## `unknown-instrument` (error)

The name after `on` is not an instrument that Fuga knows. The message lists them all; they
are in [`lib/theory/instrument.cpp`](../lib/theory/instrument.cpp). `drums` is one more, for
a voice only: the chords cannot be played on drums.

## `unknown-drum`, `unknown-pattern` and `duplicate-pattern` (errors)

A row of a pattern names a drum that is not in the kit (the message lists them; they are in
[`lib/theory/drums.cpp`](../lib/theory/drums.cpp)), a voice on drums calls a pattern that
does not exist, or two patterns have the same name. A voice that is not on drums calling a
pattern is `unknown-phrase`, with a hint:

```
unknown_pattern.fuga:12:20: error: 'rock' is a drum pattern: only a voice on drums plays it, as in `voice beat on drums { rock }` [unknown-phrase]
```

A phrase that calls a pattern is a phrase of drums: only a voice on drums plays it, and the
same hint is given if another voice calls it. A voice on drums can also call a phrase of
rests, but not one with notes.

The grid of a pattern is checked as it is read: every row must have the bars of the first
one, with as many cells in each, and no bar may be empty. Those mistakes are `syntax`. A
pattern lasts whole bars, so in a pickup the drums start with a rest: `r:4 | rock * 8`.

## `pickup` (error)

A pickup (anacrusis) is a short first bar that leads into the first full one. It is
declared once in the header, after `time`, and applies to every voice. It must be
shorter than a whole bar: `pickup 3/4` in `time 3/4` is just a full bar.

```
pickup_too_long.fuga:7:1: error: pickup 3/4 must be shorter than a bar of 3/4 [pickup]
```

When the pickup is invalid, `bar-length` skips the first bar of each voice, so that
one mistake in the header gives a single error.

In the MIDI output, the pickup is a short first bar with its own time signature, so
that other programs draw the bar lines in the right place.

## `bar-length` (error)

The durations in each bar must add up exactly to the time signature in force there, that
of the header or the last one written in the music: in `time 4/4` a bar lasts one whole
note, in `time 3/4` three quarters, in `time 6/8` six eighths.
Every bar of every voice is checked, the last one included. If the header has a
`pickup` line, the first bar of each voice must last exactly that instead, and the
last bar of the piece may be either full or shortened to complete the pickup: with
`pickup 1/4` in `time 3/4`, it may last three quarters or two. Durations are exact fractions, so there are no rounding errors.

The message gives the length in beats of the time signature:

```
bad_bar_length.fuga:7:17: error: bar 1 of voice 'soprano' has 5 beats, but time 4/4 needs 4 [bar-length]
pickup_bar_mismatch.fuga:9:17: error: bar 1 of voice 'soprano' has 2 beats, but pickup 1/4 needs 1 [bar-length]
```

The bars of a phrase are checked where it is called, but the message names the phrase,
and the same mistake is reported only once:

```
phrase_bad_bar.fuga:7:27: error: bar 2 of phrase 'ground' has 2 beats, but time 4/4 needs 4 [bar-length]
```

Bars of `chords` are checked too, if their chords have durations. Without them, the chords
share the bar and always fill it.

There is no separate rule for triplets: one with a missing note leaves the bar short, so
it is reported here.

```
incomplete_triplet.fuga:9:22: error: bar 2 of voice 'soprano' has 8/3 beats, but time 3/4 needs 3 [bar-length]
```

A voice that ends early is treated as silent from then on, and reported by
[`voice-length`](#voice-length-warning).

A bar played many times (`C4 D4 * 4`) is written once, so its mistake is reported once.

## `dynamics` (error)

`@cresc` must lead to a louder level written after it, and `@dim` to a softer one: from the
level it starts at (`mf` if none was written) to the next one. Without a level after it, the
music would not know how far to go.

```
dynamics_mistakes.fuga:8:27: error: @cresc needs a level to reach after it, such as @f [dynamics]
dynamics_mistakes.fuga:9:28: error: @dim goes from @f to @ff: a diminuendo ends softer [dynamics]
```

A dynamic that is not one of `@ppp` to `@fff`, `@cresc` and `@dim`, two levels or two changes
in a row, or a dynamic with nothing after it, is a `syntax` error.

## `tempo` (error)

A tempo written in the music changes it for the whole piece, so the parts must agree: two
different tempos, or a `rit` and an `accel`, at the same moment are an error, wherever they
are written. The same tempo in several parts is fine.

`tempo rit` must lead to a slower tempo written after it, and `tempo accel` to a faster one:
from the tempo it starts at (that of the header, or 90) to the next one, which may be in
another part.

```
tempo_mistakes.fuga:11:44: error: tempo rit goes from 120 to 140: a ritardando ends slower [tempo]
tempo_mistakes.fuga:12:27: error: tempo 100 at the same moment as tempo 120 (line 11): the piece has one tempo at a time [tempo]
tempo_mistakes.fuga:13:22: error: tempo accel needs a tempo to reach after it, faster than 140 [tempo]
```

A tempo that is not a number from 1 to 400, `rit` or `accel`, two tempos or two changes in
a row, a tempo with nothing after it, or a tempo inside a pattern, is a `syntax` error.

## `key-change` and `time-change` (errors)

A key or a time signature written in the music changes it for the whole piece from that
bar, so the parts must agree: two different keys, or time signatures, at the start of the
same bar are an error, wherever they are written. The same one in several parts is fine,
and the first one written counts.

```
change_mistakes.fuga:11:27: error: key E minor at the same bar as key G major (line 10): the piece has one key at a time [key-change]
change_mistakes.fuga:11:39: error: time 2/4 at the same bar as time 3/4 (line 10): the piece has one time signature at a time [time-change]
```

A key or a time signature after the first note or chord of a bar, two in a row, one with
nothing after it, or one inside a pattern, is a `syntax` error.

## `tie` (error)

A note followed by `~` must be followed, in the same voice, by a note written the
same way: same letter, accidental and octave. Ties may cross bar lines, and several
notes may be tied in a row (`C4:1~ | C4:1~ | C4:2`).

These are errors:

- a tie into a different note (`C4:2~ D4:2`), including an enharmonic one
  (`C#4~ Db4`: they sound the same, but a tie joins the same written note);
- a tie into a rest (`C4:2~ r:2`);
- a tie on the last note of a voice.

```
bad_tie.fuga:7:17: error: note C5 is tied to a different note, D5 [tie]
```

Tied notes are one sound: the MIDI output plays them as one long note, `range`
reports them once, and for the parallel checks the second note is not motion.

## `range` (warning)

Every note must lie within the range of its voice. v0.1 knows the ranges of an SATB
choir:

| Voice     | Range   |
|-----------|---------|
| `soprano` | C4 – A5 |
| `alto`    | F3 – D5 |
| `tenor`   | C3 – A4 |
| `bass`    | D2 – D4 |

A voice with an instrument uses the range of the instrument instead, whatever its name:
`voice bass on bass` goes from E1 to G4. Those ranges are approximate, for a good player,
and are written as the instrument sounds.

Other voices have no range and are not checked. Notes are compared by
how they sound, so B#3 counts as C4 and is within the soprano range. A tied note is
reported once, not once per written note.

```
out_of_range.fuga:7:19: warning: note C2 is below the range of voice 'bass' (D2 to D4) [range]
```

## `parallel-fifths` (warning)

Two voices form a perfect fifth, **both move in the same direction**, and they form a
perfect fifth again.

Example: bass A2 → G2 while the soprano goes E5 → D5.

Details:

- **Every pair of voices** is checked, not only adjacent ones, if neither has an
  instrument: in a band, parallel fifths are normal.
- **Both voices must move.** If one of them holds, repeats or ties its note, it does
  not count.
- **The direction must be the same**, up or down, even if the leaps are different. A
  fifth reached by contrary motion (one voice rises, the other falls) does not count.
- **A rest breaks the line:** if either voice is silent in one of the two moments,
  nothing is reported.
- **Compound intervals count:** a twelfth (octave + fifth) is treated as a fifth.
- **Intervals are spelled.** A perfect fifth must span five letter names *and* seven
  semitones (modulo the octave). C–G is a perfect fifth; C–Abb also spans seven
  semitones but is a diminished sixth, so it is not reported.
- The warning points at the note where the second fifth starts, in the first of the
  two voices, and shows both pairs of notes.

```
parallel_fifths.fuga:10:22: warning: parallel fifths between 'soprano' and 'bass' (E5-A2 -> D5-G2) [parallel-fifths]
```

## `parallel-octaves` (warning)

The same as `parallel-fifths`, but with perfect octaves and unisons (and compound
octaves: a fifteenth, ...). The interval must span a multiple of seven letter names
and of twelve semitones, so C4–B#4 is not an octave.

As with fifths, octaves reached by contrary motion (C4–C5 → D5–D4) are not reported.

```
parallel_octaves.fuga:4:22: warning: parallel octaves between 'soprano' and 'bass' (C5-C3 -> D5-D3) [parallel-octaves]
```

## `voice-crossing` (warning)

A voice sounds above another one that should be higher: the order is `soprano`, `alto`,
`tenor`, `bass`. The ear follows the highest note, so a crossing can hide the melody.

Details:

- **Only those four names are checked**, without an instrument, every pair of them, whatever order they are
  declared in. Voices with other names have no known order.
- **Each crossing is reported once**, when it starts, however long it lasts.
- **The warning points at the note that causes it:** usually the lower voice, or the
  higher one if it drops below a note that was already sounding.
- **A unison is not a crossing.** Notes are compared by how they sound, so B#3 and C4
  are a unison.
- **A rest ends the crossing:** if the voices are still crossed after it, that is a new one.

```
voice_crossing.fuga:8:22: warning: 'alto' crosses above 'soprano' (B4 over G4) [voice-crossing]
```

Crossings are often intentional. They are common between the inner voices of Bach's
chorales, and hard to avoid in a canon.

## `voice-length` (warning)

A voice, or the chords, has fewer bars than the longest part, so it ends before the rest of
the piece. In a song spread over several files, a missing bar is easy to miss.

- **Bars are counted with the calls expanded**, and a pickup counts as a bar, in every part.
- **Each shorter part is reported** at its `voice` or `chords` keyword, and the message names
  the longest one. If several are as long, the first one written is named.
- **It is a warning:** a part may end early on purpose. Say so with
  `// fuga: allow voice-length` on the line of its `voice`.

```
voice_length.fuga:10:1: warning: voice 'bass' has 2 bars, but voice 'melody' has 3 [voice-length]
voice_length.fuga:11:1: warning: the chords have 2 bars, but voice 'melody' has 3 [voice-length]
```

---

## `non-chord-tone` (warning)

A note clashes with the chord sounding under it, where a clash is heard: on the first beat
of a bar, or when a new chord comes in.

- **Other beats are free:** passing notes, neighbour notes and colours such as a sixth or a
  ninth are normal between the strong moments.
- **A chord played again is not a new one:** `F:4. F F:4` is one F, so only its first beat
  is checked.
- **A note tied from before is a suspension**, and is not checked.
- **Notes are compared by how they sound:** B#3 over C is a C.
- **The bass of `F/G` belongs to it:** a G over F/G is not a clash.
- With a pickup, bars are counted from the first full bar.

```
non_chord_tone.fuga:9:25: warning: note D5 is not in the chord C (C E G) [non-chord-tone]
```

An appoggiatura is a clash on purpose: say so with `// fuga: allow non-chord-tone`.

## How the voice checks work

The parallel checks look at the score as a **timeline of vertical slices**
([`timeline.hpp`](../include/fuga/sema/timeline.hpp)): one slice for every moment
where some voice starts a note or a rest, with the note sounding in each voice at
that moment. A note that is still sounding appears in every slice until it ends.
Consecutive slices are compared pair by pair:

```
time:      0     1/4    1/2    3/4
soprano:   E5    D5     C5     B4
bass:      A2    G2     F2     G2
           ^ one slice per moment where some note starts
```

Intervals come from the theory library
([`interval.hpp`](../include/fuga/theory/interval.hpp)), which measures both letter
steps and semitones, always from the lower note to the higher one.

## Ideas for later

`hidden-octaves`, `hidden-fifths`, `voice-overlap`, `spacing` (more than an octave between upper voices), `leading-tone` (the leading tone must
resolve), `large-leap`, configurable ranges and rule profiles to turn rules on and off.
