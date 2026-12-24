/// @file test_key.cpp
/// @brief Unit tests for the keys and the transposition.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "fuga/syntax/decode.hpp"
#include "fuga/syntax/key.hpp"

namespace {

/// @brief A key from its tonic, e.g. `key("Bb")` or `key("A", Mode::Minor)`.
fuga::ast::KeySig key(std::string_view tonic, fuga::ast::Mode mode = fuga::ast::Mode::Major) {
    fuga::ast::KeySig k;
    k.tonic = *fuga::decode_pitch_class(tonic);
    k.mode = mode;
    return k;
}

/// @brief Moves a note and writes the result, e.g. `F#5`. `-` if it is not possible.
std::string moved(std::string_view note, int steps, const fuga::ast::KeySig& k) {
    fuga::ast::Pitch p = *fuga::decode_note(note);
    if (!fuga::transpose(p, steps, k)) return "-";
    std::string text(1, p.pc.letter);
    for (int i = 0; i < p.pc.alter; ++i) text += '#';
    for (int i = 0; i > p.pc.alter; --i) text += 'b';
    return text + std::to_string(p.octave);
}

/// @brief The same, by an exact interval of @p steps letters and @p semitones semitones.
std::string moved_exactly(std::string_view note, int steps, int semitones) {
    fuga::ast::Pitch p = *fuga::decode_note(note);
    if (!fuga::transpose_exactly(p, steps, semitones)) return "-";
    std::string text(1, p.pc.letter);
    for (int i = 0; i < p.pc.alter; ++i) text += '#';
    for (int i = 0; i > p.pc.alter; --i) text += 'b';
    return text + std::to_string(p.octave);
}

/// @brief The alterations of C D E F G A B in a key, e.g. `0 0 0 + 0 0 0` for G major.
std::string signature(const fuga::ast::KeySig& k) {
    std::string text;
    for (char letter : std::string_view("CDEFGAB")) {
        const int a = fuga::key_alteration(k, letter);
        text += a == 0 ? '.' : (a > 0 ? '#' : 'b');
    }
    return text;
}

}  // namespace

TEST(Key, Alterations) {
    using fuga::ast::Mode;
    EXPECT_EQ(signature(key("C")), ".......");
    EXPECT_EQ(signature(key("G")), "...#...");
    EXPECT_EQ(signature(key("D")), "#..#...");
    EXPECT_EQ(signature(key("F")), "......b");
    EXPECT_EQ(signature(key("Eb")), "..b..bb");
    EXPECT_EQ(signature(key("C#")), "#######");
    EXPECT_EQ(signature(key("Cb")), "bbbbbbb");
    EXPECT_EQ(signature(key("A", Mode::Minor)), ".......");
    EXPECT_EQ(signature(key("C", Mode::Minor)), "..b..bb");
    EXPECT_EQ(fuga::key_alteration(key("G#"), 'F'), 2);  // G# major has F##
}

TEST(Transpose, FollowsTheKey) {
    EXPECT_EQ(moved("C4", 2, key("C")), "E4");
    EXPECT_EQ(moved("D4", 2, key("C")), "F4");  // a minor third: F, not F#
    EXPECT_EQ(moved("D5", 2, key("D")), "F#5");
    EXPECT_EQ(moved("F#5", -2, key("D")), "D5");
    EXPECT_EQ(moved("G4", 2, key("F")), "Bb4");
    EXPECT_EQ(moved("B4", 4, key("C")), "F5");  // a diminished fifth: still in the key
}

TEST(Transpose, OctavesChangeAtC) {
    EXPECT_EQ(moved("B4", 1, key("C")), "C5");
    EXPECT_EQ(moved("C4", -1, key("C")), "B3");
    EXPECT_EQ(moved("E4", 9, key("C")), "G5");  // a tenth
}

TEST(Transpose, NotesOutsideTheKeyKeepTheirDistance) {
    EXPECT_EQ(moved("F#4", 2, key("C")), "A#4");
    EXPECT_EQ(moved("Bb4", -2, key("C")), "Gb4");
    EXPECT_EQ(moved("F4", 2, key("G")), "Ab4");  // a natural, in a key with F#
}

TEST(Transpose, OctavesKeepTheSpelling) {
    for (const char* tonic : {"C", "D", "Eb", "F#"}) {
        EXPECT_EQ(moved("F#4", 7, key(tonic)), "F#5");
        EXPECT_EQ(moved("Bbb4", -7, key(tonic)), "Bbb3");
    }
}

TEST(Transpose, GoingBackGivesTheSameNote) {
    for (const char* tonic : {"C", "A", "Bb", "E", "Ab"}) {
        for (int steps = 1; steps < 15; ++steps) {
            fuga::ast::Pitch p = *fuga::decode_note("C#5");
            ASSERT_TRUE(fuga::transpose(p, steps, key(tonic)));
            ASSERT_TRUE(fuga::transpose(p, -steps, key(tonic)));
            EXPECT_EQ(p.pc.letter, 'C');
            EXPECT_EQ(p.pc.alter, 1);
            EXPECT_EQ(p.octave, 5);
        }
    }
}

TEST(Transpose, ImpossibleNotesAreNotChanged) {
    EXPECT_EQ(moved("C0", -1, key("C")), "-");
    EXPECT_EQ(moved("B9", 1, key("C")), "-");
    EXPECT_EQ(moved("G##4", -1, key("G")), "-");  // would be F###
}

TEST(TransposeExactly, MovesByTheInterval) {
    // A major second up: every note of D major lands in E major.
    EXPECT_EQ(moved_exactly("D5", 1, 2), "E5");
    EXPECT_EQ(moved_exactly("F#5", 1, 2), "G#5");
    EXPECT_EQ(moved_exactly("G5", 1, 2), "A5");
    EXPECT_EQ(moved_exactly("C#6", 1, 2), "D#6");
    EXPECT_EQ(moved_exactly("B4", 1, 2), "C#5");  // across the octave, at C
    // Spelled as the interval says: a minor third above E is G, not F##.
    EXPECT_EQ(moved_exactly("E4", 2, 3), "G4");
    EXPECT_EQ(moved_exactly("F4", 3, 6), "B4");  // an augmented fourth, if asked for
    EXPECT_EQ(moved_exactly("D5", -2, -3), "B4");
    EXPECT_EQ(moved_exactly("Bb3", 4, 7), "F4");
    EXPECT_EQ(moved_exactly("C4", 8, 14), "D5");  // a ninth
}

TEST(TransposeExactly, ImpossibleNotesAreNotChanged) {
    EXPECT_EQ(moved_exactly("C0", -1, -2), "-");
    EXPECT_EQ(moved_exactly("B9", 1, 2), "-");
    EXPECT_EQ(moved_exactly("B##4", 1, 2), "-");  // would be C###5
}

// --- Modes -------------------------------------------------------------------------

TEST(Modes, ShareTheSignatureOfAMajorKey) {
    using fuga::ast::Mode;
    // All of these have the notes of C major: no sharps or flats.
    EXPECT_EQ(fuga::key_signature_fifths(key("D", Mode::Dorian)), 0);
    EXPECT_EQ(fuga::key_signature_fifths(key("E", Mode::Phrygian)), 0);
    EXPECT_EQ(fuga::key_signature_fifths(key("F", Mode::Lydian)), 0);
    EXPECT_EQ(fuga::key_signature_fifths(key("G", Mode::Mixolydian)), 0);
    EXPECT_EQ(fuga::key_signature_fifths(key("B", Mode::Locrian)), 0);
    EXPECT_EQ(fuga::key_signature_fifths(key("A", Mode::Dorian)), 1);       // the notes of G major
    EXPECT_EQ(fuga::key_signature_fifths(key("C", Mode::Lydian)), 1);       // F#
    EXPECT_EQ(fuga::key_signature_fifths(key("C", Mode::Mixolydian)), -1);  // Bb
}

TEST(Modes, MovesFollowTheMode) {
    using fuga::ast::Mode;
    EXPECT_EQ(moved("D4", 2, key("D", Mode::Dorian)), "F4");      // a minor third up
    EXPECT_EQ(moved("D4", 5, key("D", Mode::Dorian)), "B4");      // the major sixth of dorian
    EXPECT_EQ(moved("G4", 6, key("G", Mode::Mixolydian)), "F5");  // its minor seventh
    EXPECT_EQ(moved("F4", 3, key("F", Mode::Lydian)), "B4");      // its augmented fourth
    EXPECT_EQ(signature(key("E", Mode::Phrygian)), ".......");
}

TEST(Modes, HaveTheirNames) {
    EXPECT_EQ(fuga::ast::to_string(fuga::ast::Mode::Mixolydian), "mixolydian");
    EXPECT_EQ(fuga::ast::mode_from_name("dorian"), fuga::ast::Mode::Dorian);
    EXPECT_EQ(fuga::ast::mode_from_name("major"), fuga::ast::Mode::Major);
    EXPECT_FALSE(fuga::ast::mode_from_name("blues").has_value());
}
