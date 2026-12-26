# Changelog

## Unreleased

### The build

- Fuga can be used as a library by another CMake project, with FetchContent or
  add_subdirectory: it then builds only its libraries, `fuga::theory`, `fuga::syntax`,
  `fuga::sema` and `fuga::backend`, and not `fugac` or its tests. `FUGA_BUILD_TOOLS` and
  `FUGA_BUILD_TESTS` choose otherwise.

## 0.5.0 — 2026-12-24

Expression: dynamics, tempo changes, key and time changes in the middle of a piece, chords
with another note in the bass, and transpositions by an exact interval. Download `fugac` for
Linux (x86_64) or macOS (Apple Silicon) below.

### The language

- Dynamics: `@ppp` to `@fff`, and `@cresc` and `@dim` that grow or fade up to the next level.
  They come before a note, a rest, a chord, a call or a pattern, and shape how hard each one
  is played in the MIDI file. Before a repeated call, `@cresc chorus * 2`, they go with the
  whole repeat.
- Chords with another note in the bass: `C/E`, `F/G`. The note goes at the bottom of the
  chord, and `fugac --analyze` shows it as a degree of the key: `C/E` is `I/3`.
- Tempo changes: `tempo 120` in the music changes the tempo of the whole piece from there,
  and `tempo rit` and `tempo accel` slow down or speed up gradually, up to the next tempo.
  `--tempo` only sets the tempo the piece starts with.
- Key and time changes: `key D major` and `time 3/4` at the start of a bar change them for
  the whole piece from there. Each bar is measured in its time signature, patterns fill the
  bar where they are played, phrases moved along the scale follow the key where they sound,
  and `fugac --analyze` names the chords of each bar in its key.
- Exact transpositions: `theme(up major 2)`, `(down minor 3)` or `(up perfect 5)` move a
  phrase by that interval, whatever the key, so a theme of D major can come back in E major.
  `theme(up 2)` still moves it along the scale.

### The checks

- `dynamics` checks that a crescendo leads to a louder level, and a diminuendo to a softer
  one.
- `non-chord-tone` counts the bass of `F/G` as a note of the chord.
- `tempo` checks that the parts agree on the tempo at each moment, that a ritardando leads
  to a slower tempo, and an accelerando to a faster one.
- `key-change` and `time-change` check that the parts agree on the key and the time
  signature of each bar.

### Examples

- *The Crossing*: an original piece in six parts, with changes of key, time signature,
  tempo and dynamics, chords with another bass note, and each part in a file of its own.
- *Für Elise*, by Beethoven, and the Aria of the *Goldberg Variations*, by Bach, for piano,
  from public editions.
- The same Aria with the tempo and dynamics of Glenn Gould's recording of 1981, measured on
  the recording.

## 0.4.0 — 2026-12-24

Drums: patterns written as a grid, as on a drum machine, with accents and ghost notes,
played by a voice on drums on the drum channel of General MIDI. Download `fugac` for Linux
(x86_64) or macOS (Apple Silicon) below.

### The language

- Drums: a `pattern` is a grid with one row per drum, where `x` is a hit, `X` an accent, `g`
  a ghost note and `.` nothing, and the cells split the bar equally. A voice `on drums`
  plays patterns, repeated with `* N`, on the drum channel of General MIDI. A phrase can
  group patterns, and patterns can live in libraries and files of parts, like phrases.

### The checks

- `unknown-drum`, `unknown-pattern` and `duplicate-pattern`, and the grid of a pattern is
  checked as it is read.
- The errors of `use` and of files of parts are now reported as errors that cannot be
  allowed, instead of as unknown rules, in a `// fuga: allow`.

### Examples

- *Night Bus* has drums, in a file of their own, written as phrases of patterns.
- *Drum Solo*, a solo with grooves and rudiments in libraries, and *Metal Solo*, a fast one
  with double bass, a blast beat and sextuplets down the toms.

## 0.3.0 — 2026-12-24

Harmony: Fuga now understands the chords it checks. It names them in roman numerals, warns
about notes that clash with them, knows the church modes, and adapts its warnings to the
style of the music. Download `fugac` for Linux (x86_64) or macOS (Apple Silicon) below.

### The language

- `style classical`, `style jazz` or `style free`, at the end of the header, says which
  warnings suit the music: jazz takes the tensions of a chord, free keeps only range and
  the length of the parts.
- Keys in the church modes: `key D dorian`, `key G mixolydian`, and `phrygian`, `lydian`
  and `locrian`. They move phrases, check chords and name them in roman numerals in their
  own scale.
- `voice bass from "parts/bass.fuga"` takes a voice, with its instrument and phrases, from a
  file of parts, so a song can keep every part in a file of its own.

### The compiler

- `fugac --analyze` prints the chords bar by bar as roman numerals: `IV`, `V7`, secondary
  dominants such as `V7/vi`, and chords from outside the key such as `bVII`.

### The checks

- `non-chord-tone` warns about a note that clashes with the chord where a clash is heard:
  on the first beat of a bar, or when a new chord comes in.

### The theory library

- `roman_numeral` names a chord by what it does in a key, and `Key` keeps the tonic and the
  mode of a piece.
- `recognize_chords` names the chords some notes can be, the most likely first: inversions
  (`C/E`), a missing fifth (C E Bb is `C7`), and every reading of ambiguous notes (C E G A
  is `C6`, or `Am7/C`).

### Examples

- *Night Bus*, an original song in the style of today's pop for five instruments, each part
  in a file of its own.
- *Rain on Glass*: its second voice now goes a sixth below the tune, so it no longer clashes
  with the chords.

## 0.2.0 — 2026-12-23

The first release. Download `fugac` for Linux (x86_64) or macOS (Apple Silicon) below, or
build it from source as the [README](https://github.com/ivich123/fuga#quick-start) explains.

### The language

- A header with `key` (major or minor) and `time`, and an optional `pickup` and `tempo`.
- Notes, rests, sticky durations, dotted notes, triplets and ties, also across bar lines.
- Voices, sung by a choir unless they are played `on` one of 19 instruments.
- Phrases: named groups of bars, called like functions, and moved along the key with
  `theme(up 3)` or `theme(down 8)`.
- Chords: 17 types on any root, named progressions, and voicings that move as little as
  possible from one chord to the next.
- `use "lib/riffs.fuga"`: phrases and progressions from other files, which can use others.
- Repeats: `ground * 8` plays a call eight times, and `r:1 * 4` is four bars of silence.

### The checks

- Errors: bars that do not add up to the time signature, bad pickups and ties, unknown or
  duplicate names, phrases or files that call themselves, and unknown chords and
  instruments.
- Warnings: notes out of range, parallel fifths and octaves, voices that cross, and parts
  that end before the rest of the piece. `// fuga: allow <rule>` silences one on purpose.
- Diagnostics in the style of Clang, with the line they point at, sorted and in color.
  A warning about a note moved by a call shows how it is written: `G3 (written G4)`.

### The compiler

- `fugac song.fuga -o song.mid` writes a MIDI file, with a track per voice and one for the
  chords. Also `--tempo`, `--check`, `--dump-tokens`, `--dump-ast`, `--help` and `--version`.

### Examples

Pachelbel's Canon (also written with phrases), a Bach chorale, *When the Saints Go Marching
In* for a band, and two original pieces: *Last Metro* and *Rain on Glass*, a song in several
files. Each one has an mp3 to listen to.
