/// @file main.cpp
/// @brief Uses the four libraries of Fuga from outside: a chord, a piece parsed and checked,
///        and its MIDI file.

#include <cstdio>

#include "fuga/backend/midi.hpp"
#include "fuga/sema/checks.hpp"
#include "fuga/syntax/parser.hpp"
#include "fuga/theory/chord.hpp"

int main() {
    const auto chord = fuga::theory::parse_chord("G7/B");
    if (!chord) return 1;

    fuga::DiagnosticEngine diags;
    fuga::Parser parser("key C major\ntime 4/4\nvoice v on piano { B3:1 }\nchords { G7/B }", diags);
    const fuga::ast::Score score = parser.parse();
    fuga::sema::run_all_checks(score, diags);
    if (diags.has_errors()) return 2;

    if (fuga::backend::to_midi(score).size() < 14) return 3;  // at least the header chunk
    std::puts("fuga works as a library");
    return 0;
}
