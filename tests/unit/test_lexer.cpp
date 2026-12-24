/// @file test_lexer.cpp
/// @brief Unit tests for the lexer.

#include <gtest/gtest.h>

#include <string_view>
#include <vector>

#include "fuga/syntax/lexer.hpp"

using fuga::Token;
using fuga::TokenKind;

namespace {

/// @brief Lexes @p source and returns only the token kinds (Eof included).
std::vector<TokenKind> kinds(std::string_view source) {
    std::vector<TokenKind> result;
    for (const Token& tok : fuga::tokenize(source)) result.push_back(tok.kind);
    return result;
}

/// @brief Lexes @p source, which must contain exactly one token before Eof.
Token single(std::string_view source) {
    const std::vector<Token> tokens = fuga::tokenize(source);
    EXPECT_EQ(tokens.size(), 2u) << "expected one token plus Eof in: " << source;
    return tokens.front();
}

}  // namespace

TEST(Lexer, EmptyInputIsJustEof) {
    EXPECT_EQ(kinds(""), std::vector<TokenKind>{TokenKind::Eof});
    EXPECT_EQ(kinds("   \n\t  "), std::vector<TokenKind>{TokenKind::Eof});
}

TEST(Lexer, EofRepeatsForever) {
    fuga::Lexer lexer("C4");
    EXPECT_EQ(lexer.next().kind, TokenKind::Note);
    EXPECT_EQ(lexer.next().kind, TokenKind::Eof);
    EXPECT_EQ(lexer.next().kind, TokenKind::Eof);
}

TEST(Lexer, Keywords) {
    EXPECT_EQ(single("key").kind, TokenKind::KwKey);
    EXPECT_EQ(single("time").kind, TokenKind::KwTime);
    EXPECT_EQ(single("tempo").kind, TokenKind::KwTempo);
    EXPECT_EQ(single("voice").kind, TokenKind::KwVoice);
    EXPECT_EQ(single("major").kind, TokenKind::KwMajor);
    EXPECT_EQ(single("minor").kind, TokenKind::KwMinor);
    EXPECT_EQ(single("pickup").kind, TokenKind::KwPickup);
    EXPECT_EQ(single("phrase").kind, TokenKind::KwPhrase);
    EXPECT_EQ(single("use").kind, TokenKind::KwUse);
}

TEST(Lexer, IdentifiersAndRest) {
    EXPECT_EQ(single("soprano").kind, TokenKind::Identifier);
    EXPECT_EQ(single("voice_2").kind, TokenKind::Identifier);
    EXPECT_EQ(single("keys").kind, TokenKind::Identifier);  // not the keyword "key"
    EXPECT_EQ(single("r").kind, TokenKind::Rest);
    EXPECT_EQ(single("rest").kind, TokenKind::Identifier);  // only "r" is a rest
}

TEST(Lexer, NotesWithAccidentals) {
    for (std::string_view text : {"C4", "F#3", "Bb2", "E##5", "Dbb0", "B9"}) {
        const Token tok = single(text);
        EXPECT_EQ(tok.kind, TokenKind::Note) << text;
        EXPECT_EQ(tok.text, text);
    }
}

TEST(Lexer, PitchClassHasNoOctave) {
    EXPECT_EQ(single("C").kind, TokenKind::PitchClass);
    EXPECT_EQ(single("F#").kind, TokenKind::PitchClass);
    EXPECT_EQ(single("Bb").kind, TokenKind::PitchClass);
}

TEST(Lexer, Durations) {
    EXPECT_EQ(single(":4").text, ":4");
    EXPECT_EQ(single(":16").text, ":16");
    EXPECT_EQ(single(":4.").text, ":4.");
    EXPECT_EQ(single(":8t").text, ":8t");
    EXPECT_EQ(single(":8.t").text, ":8.t");
    // The lexer only checks the shape: ":3" is rejected later, by the parser.
    EXPECT_EQ(single(":3").kind, TokenKind::Duration);
}

TEST(Lexer, Strings) {
    const Token path = single(R"("lib/riffs.fuga")");
    EXPECT_EQ(path.kind, TokenKind::String);
    EXPECT_EQ(path.text, R"("lib/riffs.fuga")");  // the quotes are part of the text

    const Token empty = single(R"("")");
    EXPECT_EQ(empty.kind, TokenKind::String);  // empty is fine here: the parser decides
    EXPECT_EQ(empty.text, R"("")");
}

TEST(Lexer, UseLine) {
    EXPECT_EQ(kinds(R"(use "lib/riffs.fuga")"),
              (std::vector<TokenKind>{TokenKind::KwUse, TokenKind::String, TokenKind::Eof}));
}

TEST(Lexer, NoteFollowedByDuration) {
    EXPECT_EQ(kinds("C4:8."),
              (std::vector<TokenKind>{TokenKind::Note, TokenKind::Duration, TokenKind::Eof}));
}

TEST(Lexer, Tie) {
    EXPECT_EQ(kinds("C4:2~ C4"),
              (std::vector<TokenKind>{TokenKind::Note, TokenKind::Duration, TokenKind::Tie,
                                      TokenKind::Note, TokenKind::Eof}));
    EXPECT_EQ(kinds("C4~"),
              (std::vector<TokenKind>{TokenKind::Note, TokenKind::Tie, TokenKind::Eof}));
}

TEST(Lexer, CallWithArguments) {
    // "down" is a normal name: only its place in the call gives it a meaning.
    EXPECT_EQ(
        kinds("theme(down 8)"),
        (std::vector<TokenKind>{TokenKind::Identifier, TokenKind::LParen, TokenKind::Identifier,
                                TokenKind::Integer, TokenKind::RParen, TokenKind::Eof}));
}

TEST(Lexer, Repeat) {
    EXPECT_EQ(kinds("ground * 8"), (std::vector<TokenKind>{TokenKind::Identifier, TokenKind::Star,
                                                           TokenKind::Integer, TokenKind::Eof}));
}

TEST(Lexer, Punctuation) {
    EXPECT_EQ(kinds("{ | } 4/4"),
              (std::vector<TokenKind>{TokenKind::LBrace, TokenKind::Bar, TokenKind::RBrace,
                                      TokenKind::Integer, TokenKind::Slash, TokenKind::Integer,
                                      TokenKind::Eof}));
}

TEST(Lexer, CommentsAreSkipped) {
    EXPECT_EQ(kinds("// a comment\nC4 // another\n"),
              (std::vector<TokenKind>{TokenKind::Note, TokenKind::Eof}));
}

TEST(Lexer, TracksLinesAndColumns) {
    const std::vector<Token> tokens = fuga::tokenize("key C\n  voice");
    ASSERT_EQ(tokens.size(), 4u);
    EXPECT_EQ(tokens[0].loc.line, 1u);
    EXPECT_EQ(tokens[0].loc.column, 1u);
    EXPECT_EQ(tokens[1].loc.column, 5u);
    EXPECT_EQ(tokens[2].loc.line, 2u);
    EXPECT_EQ(tokens[2].loc.column, 3u);
}

TEST(Lexer, MalformedNote) {
    for (std::string_view text : {"C44", "Cx", "Bb#3", "F###2"}) {
        const Token tok = single(text);
        EXPECT_EQ(tok.kind, TokenKind::Error) << text;
        EXPECT_EQ(tok.text, text);
        EXPECT_EQ(tok.message, "malformed note");
    }
}

TEST(Lexer, UnexpectedCharacter) {
    const Token tok = single("H");
    EXPECT_EQ(tok.kind, TokenKind::Error);
    EXPECT_EQ(tok.message, "unexpected character");
}

TEST(Lexer, DurationWithoutNumber) {
    const std::vector<Token> tokens = fuga::tokenize(":x");
    ASSERT_GE(tokens.size(), 1u);
    EXPECT_EQ(tokens[0].kind, TokenKind::Error);
    EXPECT_EQ(tokens[0].message, "expected a number after ':'");
}

TEST(Lexer, UnterminatedString) {
    const Token tok = single(R"("lib/riffs.fuga)");
    EXPECT_EQ(tok.kind, TokenKind::Error);
    EXPECT_EQ(tok.message, "unterminated string");
    EXPECT_EQ(tok.text, R"("lib/riffs.fuga)");  // everything up to the end of the file
}

TEST(Lexer, StringEndsAtTheNewline) {
    // An unclosed string stops before the newline, so the next line is lexed normally.
    const std::vector<Token> tokens = fuga::tokenize("\"lib/riffs\nkey");
    ASSERT_EQ(tokens.size(), 3u);
    EXPECT_EQ(tokens[0].kind, TokenKind::Error);
    EXPECT_EQ(tokens[0].message, "unterminated string");
    EXPECT_EQ(tokens[0].text, "\"lib/riffs");  // the newline is not part of it
    EXPECT_EQ(tokens[1].kind, TokenKind::KwKey);
    EXPECT_EQ(tokens[1].loc.line, 2u);
    EXPECT_EQ(tokens[1].loc.column, 1u);
}

TEST(Lexer, KeepsGoingAfterAnError) {
    EXPECT_EQ(kinds("H C4"),
              (std::vector<TokenKind>{TokenKind::Error, TokenKind::Note, TokenKind::Eof}));
}
TEST(Lexer, CellsOfADrumGrid) {
    // Inside `pattern`, x X g and . are cells, even glued together; a word is a drum.
    EXPECT_EQ(
        kinds("pattern p { hat x.Xg | x }"),
        (std::vector<TokenKind>{TokenKind::KwPattern, TokenKind::Identifier, TokenKind::LBrace,
                                TokenKind::Identifier, TokenKind::Cell, TokenKind::Cell,
                                TokenKind::Cell, TokenKind::Cell, TokenKind::Bar, TokenKind::Cell,
                                TokenKind::RBrace, TokenKind::Eof}));
}

TEST(Lexer, OutsideAGridXIsAWord) {
    const auto after = kinds("pattern p { hat x } voice x { C4 }");
    EXPECT_EQ(after[4], TokenKind::Cell);        // inside the grid
    EXPECT_EQ(after[7], TokenKind::Identifier);  // the name of the voice, after it
    EXPECT_EQ(kinds("voice x { C4 }")[1], TokenKind::Identifier);
}

TEST(Lexer, Dynamics) {
    EXPECT_EQ(single("@mf").kind, TokenKind::Dynamic);
    EXPECT_EQ(single("@cresc").text, "@cresc");
    EXPECT_EQ(single("@loud").kind, TokenKind::Dynamic);  // checked by the parser
    const Token alone = single("@");
    EXPECT_EQ(alone.kind, TokenKind::Error);
    EXPECT_EQ(alone.message, "expected a dynamic after '@' (e.g. @f)");
}
