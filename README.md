# Fuga

Fuga is a small language for writing music as text, with a compiler that
understands harmony. It reports voice-leading problems (parallel fifths,
notes out of range, bars that don't add up) the way a C++ compiler reports
type errors, and compiles your score to MIDI.

```
key C major
time 4/4

voice soprano { E5:4 D5 C5 B4 | C5:1 }
voice bass    { A2:4 G2 F2 G2 | C3:1 }
```

```
quintas.fuga:10:22: warning: parallel fifths between soprano and bass [parallel-fifths]
```

> Status: design stage. The grammar and the first tests exist; the compiler does not yet.

## Syntax at a glance

| What            | How                                   |
|-----------------|---------------------------------------|
| Notes           | `C4` (middle C), `F#3`, `Bb2`         |
| Durations       | `:1` whole, `:2` half, `:4` quarter, `:8` eighth, `:4.` dotted quarter |
| Sticky duration | `C4:8 D4 E4` = three eighth notes     |
| Rests           | `r:4`                                 |
| Bars            | `|`                                   |
| Voices          | `voice soprano { ... }` (soprano, alto, tenor, bass have ranges) |
| Comments        | `// ...`                              |

Full grammar: [`docs/grammar.ebnf`](docs/grammar.ebnf). Rules: [`docs/rules.md`](docs/rules.md).

## Build

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Layout

```
docs/          grammar and rule documentation
include/fuga/  public headers  (theory, syntax, sema, backend)
lib/           implementation  (same folders)
tools/fugac/   compiler driver
tests/golden/  .fuga files with the diagnostics they must produce
tests/unit/    unit tests
examples/      real pieces
```

## Roadmap

- [ ] v0: lexer, parser, AST
- [ ] v0: music theory library (pitches, intervals, durations)
- [ ] v0: timeline (vertical slices) and checks: `bar-length`, `range`, `parallel-fifths`, `parallel-octaves`
- [ ] v0: MIDI output
- [ ] Bach chorales as a test corpus
- [ ] Chord symbols, more rules, rule profiles (classical, jazz, free)
- [ ] LilyPond output
- [ ] AI-assisted suggestions

## License

Apache 2.0
