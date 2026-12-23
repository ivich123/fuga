/// @file test_diagnostics.cpp
/// @brief Unit tests for the source manager and how diagnostics are written.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/parser.hpp"
#include "fuga/syntax/source.hpp"

namespace {

/// @brief Writes, without colors, a warning at @p line:@p column of @p text.
std::string written(std::string_view text, std::uint32_t line, std::uint32_t column) {
    fuga::SourceManager sources;
    const fuga::FileId file = sources.add("a.fuga", std::string(text));
    const fuga::Diagnostic d{fuga::Severity::Warning, {line, column, file}, "hello", "rule"};
    return fuga::format_diagnostic(d, sources, false);
}

}  // namespace

TEST(Diagnostics, ShowTheLineAndMarkTheToken) {
    EXPECT_EQ(written("key C major\nvoice s { C4:8 D4 }\n", 2, 11),
              "a.fuga:2:11: warning: hello [rule]\n"
              "    2 | voice s { C4:8 D4 }\n"
              "      |           ^~~~\n");
}

TEST(Diagnostics, MarkStopsAtPunctuation) {
    EXPECT_EQ(written("{ C4~ | D4}", 1, 3),
              "a.fuga:1:3: warning: hello [rule]\n"
              "    1 | { C4~ | D4}\n"
              "      |   ^~\n");
    // On a punctuation mark, or past the end of the line, only the ^.
    EXPECT_TRUE(written("{ C4 }", 1, 6).ends_with("      |      ^\n"));
    EXPECT_TRUE(written("{ C4 }", 1, 9).ends_with("      |       ^\n"));
}

TEST(Diagnostics, TabsAndAccentsKeepTheMarkInPlace) {
    // The tab is copied, and "é" is two bytes but one place on the screen.
    EXPECT_EQ(written("\tvoice é C4", 1, 11),
              "a.fuga:1:11: warning: hello [rule]\n"
              "    1 | \tvoice é C4\n"
              "      | \t        ^~\n");
}

TEST(Diagnostics, WindowsLineEndsAreNotShown) {
    EXPECT_EQ(written("a\r\nb C4\r\n", 2, 3),
              "a.fuga:2:3: warning: hello [rule]\n"
              "    2 | b C4\n"
              "      |   ^~\n");
}

TEST(Diagnostics, BigLineNumbersWidenTheMargin) {
    std::string text(12345, '\n');
    text += "C4";
    EXPECT_EQ(written(text, 12346, 1),
              "a.fuga:12346:1: warning: hello [rule]\n"
              " 12346 | C4\n"
              "       | ^~\n");
}

TEST(Diagnostics, ColorsOnlyWhenAsked) {
    fuga::SourceManager sources;
    sources.add("a.fuga", "C4");
    const fuga::Diagnostic d{fuga::Severity::Error, {1, 1, 0}, "bad", "syntax"};
    EXPECT_EQ(fuga::format_diagnostic(d, sources, false).find('\x1b'), std::string::npos);
    const std::string color = fuga::format_diagnostic(d, sources, true);
    EXPECT_NE(color.find("\x1b[1;31merror:\x1b[0m"), std::string::npos);
}

TEST(SourceManager, TextNeverMoves) {
    // Tokens point into the text, so adding files must not move it, not even
    // for short texts, which std::string may keep inside itself.
    fuga::SourceManager sources;
    const fuga::FileId first = sources.add("a.fuga", "C4");
    const char* before = sources.text(first).data();
    for (int i = 0; i < 1000; ++i) sources.add("b.fuga", "D4");
    EXPECT_EQ(sources.text(first).data(), before);
    EXPECT_EQ(sources.text(first), "C4");
}

TEST(SourceManager, LinesAndFiles) {
    fuga::SourceManager sources;
    sources.add("a.fuga", "one\ntwo\nthree");
    const fuga::FileId b = sources.add("b.fuga", "other");
    EXPECT_EQ(b, 1u);
    EXPECT_EQ(sources.path(b), "b.fuga");
    EXPECT_EQ(sources.line({2, 1, 0}), "two");
    EXPECT_EQ(sources.line({3, 1, 0}), "three");
    EXPECT_EQ(sources.line({4, 1, 0}), "");
    EXPECT_EQ(sources.line({1, 1, 1}), "other");
    EXPECT_EQ(sources.line({1, 1, 7}), "");
    EXPECT_FALSE(sources.load("/no/such/file.fuga").has_value());
}

TEST(SourceManager, PositionsSayWhichFile) {
    fuga::DiagnosticEngine diags;
    fuga::Parser parser("key C major\ntime 4/4\nvoice s { Q }", diags, 3);
    parser.parse();
    ASSERT_FALSE(diags.all().empty());
    EXPECT_EQ(diags.all()[0].loc.file, 3u);
}

TEST(Diagnostics, AllowedRuleIsForOneFileOnly) {
    fuga::DiagnosticEngine diags;
    diags.allow(0, 3, "range");
    diags.warning({3, 1, 0}, "too low", "range");  // silenced
    diags.warning({3, 1, 1}, "too low", "range");  // same line, another file
    ASSERT_EQ(diags.all().size(), 1u);
    EXPECT_EQ(diags.all()[0].loc.file, 1u);
}

TEST(Diagnostics, SameMistakeInTwoFilesIsKeptTwice) {
    fuga::DiagnosticEngine diags;
    diags.error({3, 5, 0}, "unknown phrase 'x'", "unknown-phrase");
    diags.error({3, 5, 1}, "unknown phrase 'x'", "unknown-phrase");
    diags.error({3, 5, 1}, "unknown phrase 'x'", "unknown-phrase");  // repeated: dropped
    EXPECT_EQ(diags.all().size(), 2u);
}
