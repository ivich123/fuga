/// @file test_loader.cpp
/// @brief Unit tests for the loader.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include "fuga/syntax/loader.hpp"

namespace {

/// @brief The golden tests of `use`, whose libraries the tests below read.
const std::string kUse = std::string(FUGA_SOURCE_DIR) + "/tests/golden/use/";

/// @brief Loads a piece from the disk, with the files it uses.
struct LoadedFile {
    explicit LoadedFile(const std::string& path) {
        const auto root = sources.load(path);
        EXPECT_TRUE(root.has_value()) << "cannot read " << path;
        if (root) score = fuga::load(sources, *root, diags);
    }
    /// @brief The file a diagnostic is in, without its folder.
    [[nodiscard]] std::string file_of(const fuga::Diagnostic& d) const {
        return std::filesystem::path(sources.path(d.loc.file)).filename().string();
    }
    fuga::SourceManager sources;
    fuga::DiagnosticEngine diags;
    fuga::ast::Score score;
};

/// @brief A folder of its own in the temporary folder, emptied first.
std::filesystem::path scratch(const std::string& name) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("fuga_" + name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

/// @brief Writes @p text to @p path.
void write(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << text;
}

/// @brief Loads a piece kept in memory, with the files it can use.
struct Loaded {
    explicit Loaded(std::string text) {
        const fuga::FileId root = sources.add("song.fuga", std::move(text));
        score = fuga::load(sources, root, diags);
    }
    fuga::SourceManager sources;
    fuga::DiagnosticEngine diags;
    fuga::ast::Score score;
};

}  // namespace

TEST(Loader, PieceWithoutUse) {
    Loaded l("key C major\ntime 4/4\nphrase riff { C4:1 }\nvoice s { riff | riff }");
    EXPECT_FALSE(l.diags.has_errors());
    ASSERT_EQ(l.score.voices.size(), 1u);
    EXPECT_EQ(l.score.voices[0].bars.size(), 2u);  // expanded
}

TEST(Loader, NothingToPlayIsAnErrorAtTheEnd) {
    Loaded l("key C major\ntime 4/4\nphrase riff { C4:1 }\n");
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].message, "expected at least one voice, or chords");
    EXPECT_EQ(l.diags.all()[0].loc.line, 4u);  // where the parser's end of file would be
    EXPECT_EQ(l.diags.all()[0].loc.column, 1u);
}

TEST(ResolveUse, RelativeToTheFolderOfTheFile) {
    using fuga::resolve_use;
    EXPECT_EQ(resolve_use("song.fuga", "lib/riffs.fuga"), "lib/riffs.fuga");  // no folder
    EXPECT_EQ(resolve_use("tests/golden/use/lib/nested_outer.fuga", "nested_inner.fuga"),
              "tests/golden/use/lib/nested_inner.fuga");
    EXPECT_EQ(resolve_use("/home/me/song.fuga", "lib/riffs.fuga"), "/home/me/lib/riffs.fuga");
}

TEST(ResolveUse, IsTidied) {
    using fuga::resolve_use;
    EXPECT_EQ(resolve_use("lib/a.fuga", "../b.fuga"), "b.fuga");
    EXPECT_EQ(resolve_use("lib/a.fuga", "./b.fuga"), "lib/b.fuga");
    EXPECT_EQ(resolve_use("lib/a.fuga", "x/../b.fuga"), "lib/b.fuga");
    EXPECT_EQ(resolve_use("song.fuga", "../up.fuga"), "../up.fuga");  // above it: kept
}

TEST(ResolveUse, AbsolutePathIsKept) {
    EXPECT_EQ(fuga::resolve_use("lib/a.fuga", "/abs/b.fuga"), "/abs/b.fuga");
}

TEST(Loader, PhrasesOfALibraryCanBeCalled) {
    LoadedFile l(kUse + "01_use.fuga");
    EXPECT_FALSE(l.diags.has_errors());
    ASSERT_EQ(l.score.voices.size(), 1u);
    EXPECT_EQ(l.score.voices[0].bars.size(), 6u);  // ground, a bar, ground, a bar
    EXPECT_EQ(l.score.uses.size(), 1u);
}

TEST(Loader, DiamondReadsTheBaseOnce) {
    LoadedFile l(kUse + "05_use_diamond.fuga");
    EXPECT_FALSE(l.diags.has_errors());
    EXPECT_EQ(l.sources.size(), 4u);  // the piece, right, base and left: base only once
}

TEST(Loader, DuplicateSaysWhereTheFirstOneIs) {
    LoadedFile l(kUse + "07_use_duplicate.fuga");
    ASSERT_EQ(l.diags.all().size(), 1u);
    const auto& d = l.diags.all()[0];
    EXPECT_EQ(d.rule, "duplicate-phrase");
    EXPECT_EQ(l.file_of(d), "07_use_duplicate.fuga");  // the one read later
    EXPECT_EQ(d.loc.line, 10u);
    EXPECT_EQ(d.message, "phrase 'ground' is already declared in " + kUse + "lib/riffs.fuga:4");
}

TEST(Loader, CycleIsReportedWhereItCloses) {
    LoadedFile l(kUse + "06_use_cycle.fuga");
    ASSERT_EQ(l.diags.all().size(), 1u);
    const auto& d = l.diags.all()[0];
    EXPECT_EQ(d.rule, "recursive-use");
    EXPECT_EQ(l.file_of(d), "cycle_pong.fuga");
    EXPECT_EQ(d.loc.line, 4u);
    const std::string ping = kUse + "lib/cycle_ping.fuga";
    const std::string pong = kUse + "lib/cycle_pong.fuga";
    EXPECT_EQ(d.message,
              "file '" + ping + "' uses itself: " + ping + " -> " + pong + " -> " + ping);
}

TEST(Loader, ErrorInALibraryIsInThatFile) {
    LoadedFile l(kUse + "09_use_error_in_library.fuga");
    ASSERT_EQ(l.diags.all().size(), 0u);            // bar-length is a check: it runs after loading
    EXPECT_EQ(l.score.phrases.at(0).loc.file, 1u);  // the phrase knows its file
}

TEST(Loader, MissingFile) {
    Loaded l("use \"no/such/file.fuga\"\nkey C major\ntime 4/4\nvoice s { C4:1 }");
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].rule, "use-not-found");
    EXPECT_EQ(l.diags.all()[0].loc.line, 1u);
    EXPECT_EQ(l.diags.all()[0].message, "cannot read the file 'no/such/file.fuga'");
}

TEST(Loader, FileThatUsesItself) {
    const auto dir = scratch("self");
    write(dir / "lib.fuga", "use \"lib.fuga\"\nphrase riff { C4:1 }\n");
    write(dir / "song.fuga", "use \"lib.fuga\"\nkey C major\ntime 4/4\nvoice s { riff }\n");
    LoadedFile l((dir / "song.fuga").string());
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].rule, "recursive-use");
    EXPECT_EQ(l.file_of(l.diags.all()[0]), "lib.fuga");
}

TEST(Loader, SameFileWrittenTwoWaysIsReadOnce) {
    const auto dir = scratch("two_ways");
    write(dir / "lib" / "riff.fuga", "phrase riff { C4:1 }\n");
    write(dir / "song.fuga",
          "use \"lib/riff.fuga\"\nuse \"./lib/../lib/riff.fuga\"\n"
          "key C major\ntime 4/4\nvoice s { riff }\n");
    LoadedFile l((dir / "song.fuga").string());
    EXPECT_FALSE(l.diags.has_errors());  // no duplicate-phrase
    EXPECT_EQ(l.sources.size(), 2u);
}

// --- Voices from other files ----------------------------------------------------

TEST(Loader, TakesVoicesFromAFile) {
    const auto dir = scratch("voices");
    write(dir / "parts" / "rhythm.fuga",
          "phrase walk { C2:4 E2 G2 E2 }\n"
          "voice bass on bass { walk * 2 }\nvoice guitar on guitar { E4:1 | G4:1 }\n");
    write(dir / "song.fuga",
          "key C major\ntime 4/4\nvoice melody on piano { G5:1 | C5:1 }\n"
          "voice guitar from \"parts/rhythm.fuga\"\nvoice bass from \"parts/rhythm.fuga\"\n");
    LoadedFile l((dir / "song.fuga").string());
    EXPECT_FALSE(l.diags.has_errors());
    EXPECT_EQ(l.sources.size(), 2u);  // the file of parts is read once
    ASSERT_EQ(l.score.voices.size(), 3u);
    EXPECT_EQ(l.score.voices[1].name, "guitar");  // in the order of the piece
    EXPECT_EQ(l.score.voices[2].instrument.name, "bass");
    EXPECT_EQ(l.score.voices[2].bars.size(), 2u);  // walk * 2, expanded
    EXPECT_EQ(l.score.voices[2].loc.line, 5u);     // where the piece names it
}

TEST(Loader, UnknownVoice) {
    const auto dir = scratch("unknown_voice");
    write(dir / "parts.fuga", "voice bass on bass { C2:1 }\n");
    write(dir / "song.fuga", "key C major\ntime 4/4\nvoice drums from \"parts.fuga\"\n");
    LoadedFile l((dir / "song.fuga").string());
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].rule, "unknown-voice");
    EXPECT_EQ(l.diags.all()[0].message,
              "file '" + (dir / "parts.fuga").string() + "' has no voice 'drums'");
}

TEST(Loader, ALibraryHasNoVoices) {
    const auto dir = scratch("library_voices");
    write(dir / "lib.fuga", "phrase riff { C4:1 }\n");
    write(dir / "song.fuga",
          "use \"lib.fuga\"\nkey C major\ntime 4/4\nvoice x from \"lib.fuga\"\n");
    LoadedFile l((dir / "song.fuga").string());
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].rule, "unknown-voice");
}

TEST(Loader, PhrasesOfAFileOfPartsComeWithIt) {
    const auto dir = scratch("parts_phrases");
    write(dir / "parts.fuga", "phrase riff { C4:1 }\nvoice x on piano { riff }\n");
    write(dir / "song.fuga",
          "key C major\ntime 4/4\nvoice x from \"parts.fuga\"\n"
          "phrase riff { D4:1 }\n");
    LoadedFile l((dir / "song.fuga").string());
    ASSERT_EQ(l.diags.all().size(), 1u);  // one name for two phrases
    EXPECT_EQ(l.diags.all()[0].rule, "duplicate-phrase");
    EXPECT_EQ(l.file_of(l.diags.all()[0]), "song.fuga");
}

// --- Drums from other files -----------------------------------------------------

TEST(Loader, DrumsFromLibrariesAndFilesOfParts) {
    const auto dir = scratch("drums");
    write(dir / "lib" / "grooves.fuga", "pattern rock { hat x x x x\n kick x . x . }\n");
    write(dir / "parts" / "drums.fuga",
          "use \"../lib/grooves.fuga\"\npattern fill { snare x x x x }\n"
          "phrase verse { rock * 3 | fill }\nvoice beat on drums { verse * 2 }\n");
    write(dir / "song.fuga",
          "key C major\ntime 4/4\nvoice bass on bass { C2:1 * 8 }\n"
          "voice beat from \"parts/drums.fuga\"\n");
    LoadedFile l((dir / "song.fuga").string());
    EXPECT_FALSE(l.diags.has_errors());
    ASSERT_EQ(l.score.voices.size(), 2u);
    EXPECT_TRUE(l.score.voices[1].is_drums());
    EXPECT_EQ(l.score.voices[1].bars.size(), 8u);
    EXPECT_EQ(l.score.patterns.size(), 2u);  // rock from the library, fill from the part
}

TEST(Loader, DuplicatePatternInTwoFiles) {
    const auto dir = scratch("duplicate_pattern");
    write(dir / "a.fuga", "pattern rock { hat x }\n");
    write(dir / "b.fuga", "pattern rock { kick x }\n");
    write(dir / "song.fuga",
          "use \"a.fuga\"\nuse \"b.fuga\"\nkey C major\ntime 4/4\n"
          "voice d on drums { rock }\n");
    LoadedFile l((dir / "song.fuga").string());
    ASSERT_EQ(l.diags.all().size(), 1u);
    EXPECT_EQ(l.diags.all()[0].rule, "duplicate-pattern");
    EXPECT_EQ(l.file_of(l.diags.all()[0]), "b.fuga");
}
