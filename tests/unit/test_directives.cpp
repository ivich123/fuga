/// @file test_directives.cpp
/// @brief Unit tests for the `// fuga: ...` comments.

#include <gtest/gtest.h>

#include <string>
#include <utility>

#include "fuga/sema/checks.hpp"
#include "fuga/sema/directives.hpp"
#include "fuga/syntax/parser.hpp"

namespace {

/// @brief Parses @p source (valid syntax), reads its directives and runs the checks.
struct Checked {
    explicit Checked(std::string source) : text(std::move(source)) {
        fuga::Parser parser(text, diags);
        const fuga::ast::Score score = parser.parse();
        EXPECT_FALSE(diags.has_errors()) << "test input has syntax errors";
        fuga::sema::read_directives(text, 0, diags);
        fuga::sema::run_all_checks(score, diags);
    }

    /// @brief Number of diagnostics with rule id @p rule.
    [[nodiscard]] int count(const std::string& rule) const {
        int n = 0;
        for (const auto& d : diags.all()) n += d.rule == rule ? 1 : 0;
        return n;
    }

    std::string text;  ///< Owns the source.
    fuga::DiagnosticEngine diags;
};

/// @brief A bass with a note below its range (C2) on line 3, followed by @p comment.
std::string low_bass(const std::string& comment) {
    return "key C major\ntime 2/4\nvoice bass { C2:2 } " + comment + "\n";
}

}  // namespace

TEST(Directives, AllowOnTheSameLine) {
    EXPECT_EQ(Checked(low_bass("")).count("range"), 1);
    EXPECT_TRUE(Checked(low_bass("// fuga: allow range")).diags.all().empty());
}

TEST(Directives, SpacesDoNotMatter) {
    for (const char* comment : {"//fuga:allow range", "//  fuga:   allow   range  ",
                                "// fuga: allow\trange", "// fuga: allow range\r"}) {
        EXPECT_TRUE(Checked(low_bass(comment)).diags.all().empty()) << comment;
    }
}

TEST(Directives, AloneItAppliesToTheNextLineOfMusic) {
    Checked c{
        "key C major\ntime 2/4\nvoice bass {\n"
        "  // fuga: allow range\n"
        "\n"
        "  // Another comment in between.\n"
        "  C2:2 |\n"
        "  C2:2\n}"};
    ASSERT_EQ(c.diags.all().size(), 1u);  // only the last line
    EXPECT_EQ(c.diags.all().front().loc.line, 8u);
}

TEST(Directives, AtTheEndOfALineItDoesNotReachTheNextOne) {
    Checked c{"key C major\ntime 2/4\nvoice bass {\n  C3:2 | // fuga: allow range\n  C2:2\n}"};
    EXPECT_EQ(c.count("range"), 1);
}

TEST(Directives, OtherRulesAreStillReported) {
    EXPECT_EQ(Checked(low_bass("// fuga: allow voice-crossing")).count("range"), 1);
}

TEST(Directives, SeveralRules) {
    // The bass is out of range and above the tenor.
    const std::string music = "key C major\ntime 2/4\nvoice tenor { C4:2 }\nvoice bass { E4:2 } ";
    EXPECT_EQ(Checked(music).diags.all().size(), 2u);
    EXPECT_TRUE(Checked(music + "// fuga: allow range, voice-crossing").diags.all().empty());
}

TEST(Directives, ReasonAfterASecondComment) {
    EXPECT_TRUE(Checked(low_bass("// fuga: allow range // deep basses")).diags.all().empty());
}

TEST(Directives, MistakesAreReported) {
    const std::pair<const char*, const char*> cases[] = {
        {"// fuga: allow rang", "unknown rule 'rang'"},
        {"// fuga: allow", "expected the name of a rule"},
        {"// fuga: alow range", "unknown directive 'alow' (expected 'allow')"},
        {"// fuga: allow bar-length", "'bar-length' is an error and cannot be allowed"},
    };
    for (const auto& [comment, message] : cases) {
        Checked c(low_bass(comment));
        ASSERT_EQ(c.count("directive"), 1) << comment;
        EXPECT_EQ(c.diags.all().front().message, message);
        EXPECT_EQ(c.diags.all().front().severity, fuga::Severity::Warning);
        EXPECT_EQ(c.count("range"), 1) << comment;  // nothing is silenced
    }
}

TEST(Directives, MistakePointsAtTheWrongWord) {
    Checked c{"// fuga: allow range, rang\nkey C major\ntime 2/4\nvoice s { C4:2 }"};
    ASSERT_EQ(c.diags.all().size(), 1u);
    EXPECT_EQ(c.diags.all().front().loc.line, 1u);
    EXPECT_EQ(c.diags.all().front().loc.column, 23u);
}

TEST(Directives, NormalCommentsAreIgnored) {
    Checked c(low_bass("// we allow range problems here, says fuga: allow range"));
    EXPECT_EQ(c.count("range"), 1);
    EXPECT_EQ(c.count("directive"), 0);
}

TEST(Directives, ErrorsAreNeverSilenced) {
    Checked c{"key C major\ntime 2/4\nvoice s { C4:4 } // fuga: allow bar-length"};
    EXPECT_EQ(c.count("bar-length"), 1);
    EXPECT_TRUE(c.diags.has_errors());
}

TEST(Directives, OnlyActOnTheirOwnFile) {
    // A used file has its own number: its directives must not silence the piece.
    const std::string text = "voice bass { C2:2 } // fuga: allow range\n";
    fuga::DiagnosticEngine diags;
    fuga::sema::read_directives(text, 1, diags);
    diags.warning({1, 14, 0}, "too low", "range");  // the same line of another file
    diags.warning({1, 14, 1}, "too low", "range");  // silenced
    ASSERT_EQ(diags.all().size(), 1u);
    EXPECT_EQ(diags.all()[0].loc.file, 0u);
}
