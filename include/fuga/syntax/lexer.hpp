/// @file lexer.hpp
/// @brief The Fuga lexer: turns source text into tokens.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "fuga/syntax/token.hpp"

namespace fuga {

/// @brief On-demand lexer over a source buffer.
///
/// Call next() repeatedly to obtain tokens. Whitespace and `//` comments are
/// skipped. Lexical errors do not throw: they are returned as tokens of kind
/// TokenKind::Error and lexing continues, so all errors in a file can be
/// reported in one run.
///
/// The lexer decides what to read from the first character alone:
/// - `A`-`G`: a note or pitch class (notes are always uppercase), or a chord.
/// - `a`-`z`: a keyword, identifier or rest.
/// - `0`-`9`: an integer.
/// - `:`: a duration.
///
/// `C7` is a note in a voice and a chord in a list of chords, so the lexer
/// remembers whether it is inside the braces of `chords` or `progression`.
///
/// @note The source buffer is not copied. It must outlive the lexer and all
///       tokens it returns.
class Lexer {
public:
    /// @brief Creates a lexer positioned at the start of @p source.
    /// @param source The whole text of a `.fuga` file.
    /// @param file   Its number, stored in every SourceLoc.
    explicit Lexer(std::string_view source, FileId file = 0) : src_(source) { loc_.file = file; }

    /// @brief Lexes and returns the next token.
    /// @return The next token. Once the input is exhausted, every call returns
    ///         a TokenKind::Eof token.
    Token next();

private:
    /// @brief What the letters A-G mean at the current position.
    enum class Block : std::uint8_t {
        Notes,        ///< Notes: everywhere except in a list of chords.
        ChordsAhead,  ///< After `chords` or `progression`, before the `{`.
        Chords,       ///< Inside the braces of a list of chords.
        GridAhead,    ///< After `pattern`, before the `{`.
        Grid,         ///< Inside the braces of a drum pattern.
    };

    /// @brief Reads the next token, without updating the kind of block.
    Token scan();

    /// @brief Looks at a character without consuming it.
    /// @param ahead How many characters past the current one to look.
    /// @return The character, or `'\0'` past the end of the input.
    [[nodiscard]] char peek(std::size_t ahead = 0) const;

    /// @brief Consumes one character and updates the line and column.
    /// @return The consumed character.
    /// @pre Not at the end of the input.
    char advance();

    /// @brief Skips whitespace and `//` comments.
    void skip_trivia();

    /// @brief Builds a token spanning from @p start to the current position.
    /// @param kind  Token kind.
    /// @param start Offset of the token's first character.
    /// @param loc   Location of the token's first character.
    Token make(TokenKind kind, std::size_t start, SourceLoc loc) const;

    /// @brief Builds an error token spanning from @p start to the current position.
    /// @param message Static description of the error.
    /// @param start   Offset of the offending text.
    /// @param loc     Location of the offending text.
    Token error(std::string_view message, std::size_t start, SourceLoc loc) const;

    /// @brief Lexes a note (`C#4`) or pitch class (`C#`).
    ///
    /// Reads a letter A-G, up to two accidentals of the same kind (`#`, `##`,
    /// `b`, `bb`) and an optional octave digit. Anything glued to it, as in
    /// `C44` or `Cx`, makes the whole run an error.
    Token lex_pitch(std::size_t start, SourceLoc loc);

    /// @brief Lexes a chord symbol: a letter A-G and everything glued to it.
    Token lex_chord(std::size_t start, SourceLoc loc);

    /// @brief Lexes a keyword, an identifier or the rest `r`.
    Token lex_word(std::size_t start, SourceLoc loc);

    /// @brief Lexes an unsigned integer.
    Token lex_integer(std::size_t start, SourceLoc loc);

    /// @brief Lexes a string: a double quote, anything but a newline, a double quote.
    /// @note The text of the token keeps both quotes. A string not closed on its line is
    ///       an error that ends before the newline, so the next line is lexed normally.
    Token lex_string(std::size_t start, SourceLoc loc);

    /// @brief Lexes a duration: `:`, one or more digits, optional `.`, optional `t`.
    /// @note Only the shape is checked here. Whether it is a valid note
    ///       value (1, 2, 4, 8...; not `:8.t`) is decided by the parser.
    Token lex_duration(std::size_t start, SourceLoc loc);

    std::string_view src_;        ///< The source text (not owned).
    std::size_t pos_ = 0;         ///< Offset of the next character to read.
    Block block_ = Block::Notes;  ///< Whether `C7` is a note or a chord.
    SourceLoc loc_;               ///< Location of the next character to read.
};

/// @brief Lexes a whole buffer.
/// @param source The text to lex. Must outlive the returned tokens.
/// @return Every token in order, ending with exactly one TokenKind::Eof.
std::vector<Token> tokenize(std::string_view source);

}  // namespace fuga