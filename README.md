# Fuga

[![CI](https://github.com/ivich123/fuga/actions/workflows/ci.yml/badge.svg)](https://github.com/ivich123/fuga/actions/workflows/ci.yml)

**Write music as text. Fuga's compiler checks your voice leading and compiles it to MIDI.**

Fuga is a small music notation language with a compiler that understands harmony.
It reports voice-leading problems (parallel fifths and octaves, notes out of range,
bars that don't add up) the way a C++ compiler reports type errors, with file, line
and column, and compiles your score to a MIDI file you can play anywhere.

```
key C major
time 4/4

voice soprano { E5:4 D5 C5 B4 | C5:1 }
voice bass    { A2:4 G2 F2 G2 | C3:1 }
```

```console
$ fugac parallel_fifths.fuga -o parallel_fifths.mid
parallel_fifths.fuga:10:22: warning: parallel fifths between 'soprano' and 'bass' (E5-A2 -> D5-G2) [parallel-fifths]
parallel_fifths.fuga:10:25: warning: parallel fifths between 'soprano' and 'bass' (D5-G2 -> C5-F2) [parallel-fifths]
```

> **Status:** v0.5. The pipeline works end to end (lexer, parser, semantic checks, MIDI
> output), it is enough to write whole songs with drums, dynamics and changes of tempo, key
> and time, and it understands their harmony. See the [changelog](CHANGELOG.md) and the
> [roadmap](#roadmap).

## Why

Classical harmony has rules: voices should not move in parallel fifths or octaves,
each voice has a comfortable range, every bar must add up to the time signature.
Students learn them by writing exercises that a teacher corrects by hand. Fuga turns
those rules into compiler diagnostics.

It works on real music too. While arranging Pachelbel's Canon for this repository,
the first draft compiled with three warnings:

```console
canon.fuga:12:34: warning: parallel fifths between 'soprano' and 'alto' (E5-A4 -> D5-G4) [parallel-fifths]
canon.fuga:21:34: warning: parallel fifths between 'alto' and 'tenor' (E4-A3 -> D4-G3) [parallel-fifths]
canon.fuga:29:3: warning: parallel fifths between 'tenor' and 'bass' (E3-A2 -> A3-D3) [parallel-fifths]
```

The first two were the same mistake, copied from voice to voice by the canon itself.
The fixed arrangement, [`examples/canon/song.fuga`](examples/canon/song.fuga), has no parallels
left. Its voices still cross a few times, which is normal in a canon, so those lines are
marked with [`// fuga: allow voice-crossing`](#allowing-a-warning).

🎧 **[Listen to it](examples/canon/song.mp3)**: the MIDI file `fugac` produced, rendered
with FluidSynth and the GeneralUser GS soundfont.

[`examples/canon/phrases.fuga`](examples/canon/phrases.fuga) is the same canon written with
[phrases](#phrases), and compiles to the same MIDI file.

There is also a chorale by Bach, *Christus, der ist mein Leben* (BWV 281), with a pickup
and ties: [`examples/bach_bwv281/song.fuga`](examples/bach_bwv281/song.fuga)
([listen](examples/bach_bwv281/song.mp3)). It compiles without a single warning.

Two classics for piano, with every note of a public edition: Beethoven's *Für Elise*, a
rondo in seven voices whose theme and episode come back as phrases, with its episode in
F major and its pedal on A ([`examples/fur_elise/song.fuga`](examples/fur_elise/song.fuga),
[listen](examples/fur_elise/song.mp3)); and the Aria of Bach's *Goldberg Variations*, with its
appoggiaturas written out and each half played twice
([`examples/goldberg_aria/song.fuga`](examples/goldberg_aria/song.fuga),
[listen](examples/goldberg_aria/song.mp3)). The same notes with the tempo and dynamics of Glenn
Gould's recording of 1981, measured bar by bar by aligning the recording with the score:
[`examples/goldberg_aria/gould.fuga`](examples/goldberg_aria/gould.fuga)
([listen](examples/goldberg_aria/gould.mp3)).

And for chords, *When the Saints Go Marching In* for trumpet, guitar and walking bass:
[`examples/when_the_saints/song.fuga`](examples/when_the_saints/song.fuga)
([listen](examples/when_the_saints/song.mp3)).

For richer harmony, *Last Metro* is an original soul ballad with ninths, borrowed dominants
and a bridge of ii–V–I chains: [`examples/last_metro/song.fuga`](examples/last_metro/song.fuga)
([listen](examples/last_metro/song.mp3)).

*Rain on Glass* is an original ballad for piano, bass and strings, written as a small
project in several files: the tune, the chords and each instrument live in a `lib/` folder
that the song [uses](#using-other-files):
[`examples/rain_on_glass/`](examples/rain_on_glass/)
([listen](examples/rain_on_glass/song.mp3)).

*Night Bus* is an original song in the style of today's pop, for flute, electric guitar,
bass, strings, electric piano and drums. Every part of the band is in a file of its own, and the
song is the index that brings them together:
[`examples/night_bus/`](examples/night_bus/) ([listen](examples/night_bus/song.mp3)).

And a *Drum Solo*, with grooves and rudiments in libraries: funk in sixteenths with ghost
notes, a shuffle in triplets, and a paradiddle around the toms:
[`examples/drum_solo/`](examples/drum_solo/) ([listen](examples/drum_solo/song.mp3)).
*Metal Solo* goes faster: double bass, a gallop, a blast beat and sextuplets down the toms
at 180 BPM: [`examples/metal_solo/`](examples/metal_solo/)
([listen](examples/metal_solo/song.mp3)).

*The Crossing* is an original piece that tells a ferry crossing in six parts, and uses
everything Fuga can write: it leaves the harbour in D major, gathers speed on the open sea
(`tempo accel`, `@cresc`), goes through a storm in B minor and 7/8, rests in a waltz in
G major and 3/4, and arrives in E major with the theme of the harbour a step higher
(`theme_a(up major 2)`), before a coda that slows down and fades out. Oboe, strings,
cello, bass, piano and drums, with chords such as D/F#, each part in a file of its own:
[`examples/the_crossing/`](examples/the_crossing/) ([listen](examples/the_crossing/song.mp3)).

## Quick start

### Download

Each [release](https://github.com/ivich123/fuga/releases) has `fugac` for Linux (x86_64)
and macOS (Apple Silicon):

```sh
tar -xzf fugac-0.5.0-macos-arm64.tar.gz
cd fugac-0.5.0-macos-arm64
./fugac --version
```

On macOS, a file downloaded with a browser is blocked the first time because it is not
signed. `xattr -d com.apple.quarantine fugac` lets it run.

### Build from source

Requirements: a C++20 compiler (GCC, Clang or Apple Clang), CMake 3.20+, and Python 3
for the golden tests. GoogleTest is downloaded automatically the first time you
configure.

```sh
cmake -S . -B build          # add -G Ninja if you have Ninja installed
cmake --build build

./build/tools/fugac/fugac examples/canon/song.fuga -o canon.mid
open canon.mid               # macOS; on Linux, any MIDI player or DAW
```

Run the tests:

```sh
ctest --test-dir build --output-on-failure
```

To skip the unit tests (and the GoogleTest download), configure with
`-DFUGA_BUILD_UNITTESTS=OFF`.

### Using Fuga as a library

Another CMake project can bring Fuga and use its libraries: the music theory, the parser,
the checks and the MIDI backend. Only the libraries are built then, not `fugac` or the tests:

```cmake
include(FetchContent)
FetchContent_Declare(fuga GIT_REPOSITORY https://github.com/ivich123/fuga.git GIT_TAG v0.5.0)
FetchContent_MakeAvailable(fuga)

target_link_libraries(my_app PRIVATE fuga::theory)  # also fuga::syntax, fuga::sema, fuga::backend
```

`fuga::theory` depends on nothing else: pitches, intervals, chords, keys and roman numerals.
[`tests/consumer/`](tests/consumer/) is a small project that uses all four.

The code is formatted with clang-format 22 (`.clang-format`); CI checks it:

```sh
clang-format -i $(git ls-files '*.cpp' '*.hpp')
```

## The language at a glance

| What            | How                                                     |
|-----------------|---------------------------------------------------------|
| Header          | `key D major`, `key Bb minor`, `time 3/4`, `time 6/8`   |
| Modes           | `key D dorian`, `key G mixolydian`, and the other modes |
| Pickup          | `pickup 1/4` (optional, after `time`): short first bar  |
| Tempo           | `tempo 80` (optional, after `time`; quarters/min)       |
| Style           | `style jazz` (optional, last in the header): see below  |
| Notes           | `C4` (middle C), `F#3`, `Bb2`, `E##5`, `Dbb4`           |
| Durations       | `:1` whole, `:2` half, `:4` quarter, `:8`, `:16`, `:32` |
| Dotted values   | `:4.` (dotted quarter)                                  |
| Triplets        | `C4:8t D4 E4` (three eighths in the time of two)        |
| Sticky duration | `C4:8 D4 E4` is three eighth notes                      |
| Default         | the first event of a voice is a quarter note            |
| Rests           | `r:4`                                                   |
| Ties            | `C4:2~ C4:4`, also across bar lines: `C4:1~ \| C4:2`   |
| Bar lines       | `\|` (a trailing one before `}` is allowed)             |
| Voices          | `voice soprano { ... }`, one or more                    |
| Instruments     | `voice melody on trumpet { ... }`, `chords on guitar`   |
| Phrases         | `phrase chorus { ... }`, then `chorus` in a voice       |
| Transposition   | `chorus(down 8)`, `chorus(up 3)`, `chorus(up major 2)`  |
| Repeats         | `chorus * 2`, `r:1 * 4` (four bars of silence)          |
| Dynamics        | `@p C4 D4 @cresc E4 F4 \| @f G4:1`, `@ff chorus`        |
| Tempo changes   | `tempo 120 G4:2 G4`, `tempo rit E4:2 D4 \| tempo 60 C4:1` |
| Key and time changes | `\| key D major F#4:1`, `\| time 3/4 D4:2.` (start of a bar) |
| Chords          | `chords { C \| Am7 \| F G7 }`                            |
| Drums           | `pattern rock { hat x x x x \| kick x . x . }`           |
| Other files     | `use "lib/riffs.fuga"` (first in the file)              |
| Parts in files  | `voice bass from "parts/bass.fuga"`                     |
| Comments        | `// ...` (`#` is the sharp sign, not a comment)         |

Full grammar: [`docs/grammar.ebnf`](docs/grammar.ebnf).

### Phrases

A phrase is a named group of bars, like a function. Voices call it by its name:

```
phrase ground { C3:2 G2 | A2 F2 }

voice bass { ground | ground | C3:1 }
```

It can be written anywhere in the file, or in [another file](#using-other-files). It takes
whole bars, and can call other phrases, but not itself. It always sounds the same:
durations are not inherited into a phrase or out of it. The rules check the expanded
voices, joins between calls included, and a mistake inside a phrase is reported once,
however many times it is called.

A call, or a bar, can be repeated with `* N`. `r:1 * 4` is four bars of silence, and
`C2:4 C2 C2 C2 * 8` is one bar played eight times:

```
voice bass { r:1 * 4 | ground * 8 | C3:1 }
```

A call can move the phrase up or down, by the intervals musicians use: 3 is a third, 8 an
octave. Notes follow the key, so this is a second voice in thirds:

```
key D major
time 4/4

phrase theme { D4:4 E4 F#4 G4 | A4:2 D4 }

voice soprano { theme(up 3) }   // F#4 G4 A4 B4 | C#5 F#4
voice alto    { theme }
```

With `major`, `minor` or `perfect`, the call moves the phrase by that exact interval instead,
whatever the key, as when a whole song is transposed. In E major, `theme(up major 2)` plays
the theme of D major a step higher, every note in the new key: E4 F#4 G#4 A4 | B4:2 E4.
`theme(up 2)` would move it along the scale of E, and keep the D and the G of D major.

### Chords

`chords` is a list of chords that sounds under the voices, on a piano unless you choose
[another instrument](#instruments). Lists can have names,
like phrases:

```
progression verse { C | Am7 | F G7 }

chords { verse | verse | C:2. r:4 }
```

Chords share their bar equally, so `F G7` is half a bar each, unless they have a duration.
`fugac` places the notes so that they move as little as possible from one chord to the next.

Any root works, such as `F#` or `Bb`, with these types: major (nothing), `m`, `dim`, `aug`,
`sus2`, `sus4`, `6`, `m6`, `7`, `maj7`, `m7`, `m7b5`, `dim7`, `add9`, `9`, `maj9` and `m9`.

A note after `/` goes in the bass: `C/E` is C with E at the bottom, and `F/G` is F over a
G that is not in the chord. A melody can rest on that note without a warning.

`fugac --analyze` names every chord by what it does in the key, as a roman numeral, so the
same progression reads the same in any key. Here, *Last Metro*:

```console
$ fugac --analyze examples/last_metro/song.fuga
key C major
bar   1  Fmaj9          IVmaj9
bar   2  E7             V7/vi
bar   3  Am9            vi9
bar   4  Gm9 C9         v9 V9/IV
```

`V7/vi` is a secondary dominant: E7 does not belong to C major, but leads to Am, the vi.
A note in the bass follows as its degree in the key: `C/E` is `I/3`, `G/B` is `V/7` and
`F/G` is `IV/5`.

### Using other files

Phrases and progressions you use in many pieces can live in a file of their own, a
*library*, with no header and nothing to play:

```
// lib/riffs.fuga
phrase ground { C3:2 G2 | A2 F2 }
progression verse { C | Am7 | F G7 }
```

A piece brings them in with `use`, before its header. The path is relative to the file
that writes it:

```
use "lib/riffs.fuga"

key C major
time 4/4

voice bass on bass { ground | ground | C3:1 }
chords { verse | F G7 | C }
```

A library can use other libraries. A file reached by two paths is read once, files that use
each other in a circle are an error, and a mistake inside a library is reported with its own
file and line. Phrases follow the key of the piece that calls them.
[`examples/rain_on_glass/`](examples/rain_on_glass/) is a whole song written this way.

A whole voice can live in a file of its own too, and the piece takes it by its name:

```
voice lead from "parts/lead.fuga"
voice bass from "parts/rhythm.fuga"     // a file can hold several voices
```

The instrument and the phrases come with the voice, so the piece reads as an index: the key,
the chords and who plays. [`examples/night_bus/`](examples/night_bus/) is a song of six
parts written this way.

### Instruments

Without an instrument, a voice is sung by a choir. With `on`, it is played:

```
voice melody on trumpet { G4:2 E4 }
voice low    on bass    { C2:4 E2 G2 E2 }

chords on guitar { C }
```

The instrument gives the sound in the MIDI file and the range of the voice. The rules of
choral writing (parallels, crossings and the ranges of the choir) are only for voices
without one: in a band, parallel fifths are normal.

- **Keyboards:** `piano`, `electric_piano`, `organ`
- **Guitars:** `guitar`, `electric_guitar`, `bass`, `double_bass`
- **Strings:** `violin`, `viola`, `cello`, `strings`
- **Winds:** `trumpet`, `trombone`, `horn`, `alto_sax`, `tenor_sax`, `oboe`, `clarinet`, `flute`

### Dynamics

A dynamic comes before what it shapes, and holds until the next one: `@ppp`, `@pp`, `@p`,
`@mp`, `@mf` (the default), `@f`, `@ff` and `@fff`. `@cresc` and `@dim` grow or fade, note by
note, up to the next level written:

```
voice melody on piano { @p C4:4 D4 @cresc E4 F4 | @f G4:1 | @pp chorus | @ff chorus }

chords { @mp C | @dim F | @pp C }
voice beat on drums { @p groove * 3 | @f fill }
```

Before a call it shapes the whole phrase, so a chorus can be soft the first time and loud
the last. On drums, accents and ghost notes keep their difference at any level, and chords
stay softer than the voices. In the MIDI file, dynamics are how hard each note is played.

### Tempo changes

The `tempo` of the header is where the piece starts. Written in the music, before a note, a
chord or a call, `tempo 120` changes it from there on, for the whole piece: one voice is
enough. `tempo rit` slows down and `tempo accel` speeds up, gradually, up to the next tempo
written:

```
voice melody on piano { C5:4 D5 E5 G5 | tempo 120 A5:2 G5 | tempo rit ending | tempo 60 C5:1 }

chords { C | F | tempo 100 tempo accel G | tempo 140 C }
voice beat on drums { groove * 3 | tempo rit fill | tempo 80 groove }
```

If two parts say a tempo at the same moment, it must be the same, and a `rit` may end in a
tempo written in another part. Patterns have no tempo: it goes in the voice that plays them.

### Key and time changes

The key and the time signature of the header are where the piece starts. At the start of a
bar, before its first note or chord, or before a call, `key D major` and `time 3/4` change
them from that bar on, for the whole piece:

```
voice lead on piano { rise | E5:1 | key D major rise(up 3) | F#5:1 | time 3/4 E5:2 D5:4 | D5:2. }

voice drums on drums { beat * 4 | beat * 2 }
chords { C | C | key D major Em | D | time 3/4 A7 | D }
```

One part is enough, and if two say a key or a time signature at the same bar, it must be
the same. Each bar is measured by the time signature in force there, and a pattern fills
the bar where it is played: the six cells of `beat` are quarter-note triplets in 4/4 and
eighths in 3/4. A phrase moved along the scale follows the key where it sounds, and
`fugac --analyze` names the chords of each bar in its key, with a `key` line where it
changes.

### Drums

Drums are written as a grid, as on a drum machine: one row per drum, one cell per beat or
part of one. `x` is a hit, `X` an accent, `g` a ghost note and `.` nothing:

```
pattern rock {
  hat   x x x x x x X x
  snare . . x . . . x g
  kick  x . . x x . . .
}

voice beat on drums { r:1 | rock * 7 | fill }
```

The cells split the bar equally, so 8 cells in 4/4 are eighths, 16 are sixteenths and 12 are
triplet eighths; each bar of a pattern can have its own number, and bars are split with `|`.
A voice `on drums` plays the patterns, repeated with `* N`, with bars of rest between them,
on the drum channel of General MIDI. A phrase can group patterns, to write the drums of a
section once, and patterns can live in a library or in a file of parts, like phrases
([`examples/drum_solo/`](examples/drum_solo/) is written this way):

```
phrase verse_drums { groove * 7 | fill }

voice beat on drums { verse_drums * 2 | chorus_drums }
```
 The drums are `kick`, `snare`, `rim`, `clap`, `hat`,
`ohat`, `pedal`, `tom1`, `tom2`, `floor`, `crash`, `ride`, `bell`, `splash`, `china`,
`cowbell` and `tambourine`.

## Rules

| Rule id            | Severity | Checks that…                                                      |
|--------------------|----------|-------------------------------------------------------------------|
| `pickup`           | error    | the pickup is shorter than a whole bar                            |
| `bar-length`       | error    | every bar lasts what `time` says (the first one, what `pickup` says) |
| `tie`              | error    | a tie joins two notes of the same pitch                           |
| `range`            | warning  | notes stay within the range of `soprano`, `alto`, `tenor`, `bass` |
| `parallel-fifths`  | warning  | two voices don't move from a perfect fifth to another             |
| `parallel-octaves` | warning  | two voices don't move from an octave (or unison) to another       |
| `voice-crossing`   | warning  | no voice sounds above a higher one, like the alto over the soprano |
| `voice-length`     | warning  | every voice, and the chords, has as many bars as the longest part |
| `non-chord-tone`   | warning  | a note that starts a bar, or a new chord, belongs to that chord   |

Syntax errors are reported too, with the id `[syntax]`, and so are two voices with
the same name (`[duplicate-voice]`), two phrases with the same name
(`[duplicate-phrase]`) and calls to phrases that do not exist (`[unknown-phrase]`). Progressions have the same
errors, and chords that do not exist are `[unknown-chord]`. Instruments
that do not exist are `[unknown-instrument]`. Using other files has its own errors: a file
that cannot be read (`[use-not-found]`), files that use each other in a circle
(`[recursive-use]`), a `use` after the header (`[misplaced-use]`), a used file with
voices, chords or a header (`[not-a-library]`), a voice that its file does not have
(`[unknown-voice]`) and a file of parts with a header or chords (`[not-a-part]`).

- **Ranges** (SATB choir): soprano C4–A5, alto F3–D5, tenor C3–A4, bass D2–D4.
  Voices with other names are not range-checked, and those with an instrument use its
  range. Notes are compared by sound, so
  B#3 counts as C4.
- **Parallels** count only when *both* voices move in the same direction. A held or
  repeated note is not motion, and a rest breaks the line. Compound intervals count
  (a twelfth is a fifth).
- **Crossings** are checked between `soprano`, `alto`, `tenor` and `bass`, and reported
  once, when they start. A unison is not a crossing.
- **Intervals are spelled**, not just counted in semitones: C–G is a perfect fifth,
  C–Abb is a diminished sixth, even though both span 7 semitones.

Errors stop the MIDI output; warnings don't. Details: [`docs/rules.md`](docs/rules.md).

### Styles

A ninth is a mistake in a chorale and a colour in jazz. `style`, the last line of the header,
says which kind of music a piece is, and so which warnings apply:

- **`classical`**, the default: every rule.
- **`jazz`**: no parallels or crossings, and the tensions of a chord (its 9th, its 13th,
  the b9 of a dominant...) are not clashes.
- **`free`**: only range and the length of the parts. For pop, rock or anything else.

Errors are the same in every style. Details: [`docs/rules.md`](docs/rules.md#styles).

### Allowing a warning

Rules have exceptions. When you break one on purpose, say so in a comment and the warning
goes away on that line only:

```
voice alto { G4:4 B4 F4 G4 }  // fuga: allow voice-crossing

// fuga: allow range, parallel-fifths
voice bass { C2:2 D2 }
```

At the end of a line it applies to that line; alone, to the next line of music. Errors
cannot be allowed, and a misspelled rule is reported.

## Command line

```
fugac <file.fuga> [-o <out.mid>] [--tempo <bpm>]   check and compile to MIDI
fugac --check <file.fuga>                           diagnostics only
fugac --analyze <file.fuga>                         the chords, bar by bar, as roman numerals
fugac --dump-tokens <file.fuga>                     print the tokens
fugac --dump-ast <file.fuga>                        print the syntax tree
fugac --help | --version
```

Without `-o`, `fugac` only checks. The tempo the piece starts with comes from `--tempo`,
then from the file's `tempo` line, and defaults to 90 BPM (1–400 allowed); the tempos
written in the music still change it.
Exit codes: `0` no errors, `1` errors reported, `2` bad usage or I/O error.

The MIDI output is a format 1 file: a conductor track (tempo, time and key
signature) plus one track per voice and one for the chords, each on its own channel. Voices
use the General MIDI "Choir Aahs" sound unless they have an instrument. Any player or DAW can change the instruments.

## How it works

```
.fuga files → lexer → parser → AST → loader → expansion → semantic checks → MIDI backend → .mid
                                       │                         │
                                 follows `use`        timeline of vertical slices
                                                      (which note sounds in every
                                                       voice, at every moment)
```

- **A loader that follows `use` lines** through the files, with the same three-state
  depth-first walk that finds phrases calling themselves: a file still being read that is
  used again closes a circle, and a file already read is not read twice.
- **Hand-written recursive-descent parser** with error recovery: one run reports
  every syntax error, not just the first.
- **Exact rational arithmetic** for musical time: durations are fractions of a whole
  note, never floating point, so bar lengths add up exactly.
- **Transposition inside the key:** a third above D is F# in D major and F in C major, in
  the key of the bar where the phrase sounds.
- **Spelled pitches and intervals** in a small music theory library (`fuga_theory`)
  that does not depend on the rest of the compiler.
- **Clang-style diagnostics** with a rule id per check, one check per file, like LLVM passes.
- **Tests:** GoogleTest unit tests plus golden tests (`.fuga` files that declare, in
  `// EXPECT:` comments, the diagnostics they must produce).

The layout follows LLVM conventions:

```
docs/          grammar and rules
include/fuga/  public headers: theory, syntax, sema, backend
lib/           implementation, one library per folder
tools/fugac/   compiler driver
tests/unit/    GoogleTest unit tests
tests/golden/  .fuga files with the diagnostics they must produce, one folder per feature
examples/      real pieces
```

## Roadmap

- **v0.2 — Writing real music:** done. Phrases, chords, instruments, ties, triplets, pickup
  bars, the `tempo` line, `use`, repeats and multi-bar rests (`r:1 * 4`).
- **v0.3 — Harmony:** done. Chord recognition from notes, the `non-chord-tone` warning,
  roman numerals with `fugac --analyze`, voices in files of their own, the church modes and
  style profiles (classical, jazz, free).
- **v0.4 — Drums:** done. Patterns written as a grid, with accents and ghost notes, voices
  on drums, phrases that group patterns, and patterns in other files.
- **v0.5 — Expression:** done. Dynamics with crescendos and diminuendos, chords with
  another bass note (`C/E`), tempo changes with `rit` and `accel`, key and time changes in
  the middle of a piece, and transpositions by an exact interval.
- **v0.6 — An accompanist:** a first version that listens to a MIDI keyboard, follows the
  chords you play and plays along, sounding through any MIDI synthesizer.
- **Later:** articulations and ornaments; an audio backend with its own language for
  instruments, compiled with LLVM, as a project of its own; a language server for editors,
  MusicXML and LilyPond export, a web playground (WebAssembly).

## License

[Apache 2.0](LICENSE)
