/// @file token.hpp
/// @brief Tokens produced by the Fuga lexer.
///
/// A token is a classified slice of the source text. Tokens do not own their
/// text: Token::text is a view into the source buffer, so the buffer must
/// outlive every token that refers to it.

#pragma once

#include <cstdint>
#include <string_view>

namespace fuga {

/// @brief Number of a file in a compilation: 0 for the first one (see SourceManager).
using FileId = std::uint32_t;

/// @brief A position in a source file.
///
/// Both fields start at 1. Columns are counted in bytes, so a multi-byte
/// UTF-8 character advances the column by more than one.
struct SourceLoc {
    std::uint32_t line = 1;    ///< Line number, starting at 1.
    std::uint32_t column = 1;  ///< Column in bytes, starting at 1.
    FileId file = 0;           ///< Which file. 0 when there is only one.
};

/// @brief The kind of a token.
enum class TokenKind : std::uint8_t {
    // Keywords
    KwKey,          ///< `key`
    KwTime,         ///< `time`
    KwTempo,        ///< `tempo`
    KwStyle,        ///< `style`
    KwVoice,        ///< `voice`
    KwMajor,        ///< `major`
    KwMinor,        ///< `minor`
    KwPickup,       ///< `pickup`
    KwPhrase,       ///< `phrase`
    KwChords,       ///< `chords`
    KwProgression,  ///< `progression`
    KwPattern,      ///< `pattern`
    KwUse,          ///< `use`

    // Literals
    Identifier,  ///< Voice name: lowercase letters, digits and `_` (e.g. `soprano`).
    PitchClass,  ///< Note without octave, used in `key` (e.g. `C`, `F#`, `Bb`).
    Note,        ///< Note with octave (e.g. `C4`, `F#3`, `Bb2`). C4 is middle C.
    Rest,        ///< `r`
    Chord,       ///< Chord symbol (e.g. `C`, `Am7`). Only inside `chords` and `progression`.
    Duration,    ///< Colon, denominator, optional `.` or `t` (e.g. `:4`, `:4.`, `:8t`).
    Cell,        ///< A cell of a drum grid: `x`, `X`, `g` or `.`. Only inside `pattern`.
    Dynamic,     ///< `@` and a word: `@p`, `@mf`, `@cresc`. The word is checked later.
    Integer,     ///< Unsigned integer, used in `time 4/4` and `tempo 80`.
    String,      ///< File path in double quotes (e.g. `"lib/riffs.fuga"`). Keeps the quotes.

    // Punctuation
    Slash,   ///< `/`
    LBrace,  ///< `{`
    RBrace,  ///< `}`
    Bar,     ///< `|` (bar line)
    Tie,     ///< `~` (ties a note to the next one)
    Star,    ///< `*` (repeats a bar or a call: `ground * 8`)
    LParen,  ///< `(`
    RParen,  ///< `)`

    // Special
    Eof,    ///< End of input. The lexer returns it forever once reached.
    Error,  ///< Lexical error. Token::message says what went wrong.
};

/// @brief Returns the name of a token kind, for debugging and dumps.
/// @param kind The token kind.
/// @return A static string such as `"Note"`. Never empty.
std::string_view to_string(TokenKind kind);

/// @brief A classified piece of source text.
struct Token {
    TokenKind kind = TokenKind::Eof;  ///< What kind of token this is.
    std::string_view text;            ///< The exact source text (view into the source buffer).
    SourceLoc loc;                    ///< Position of the first character.
    std::string_view message;  ///< Error description. Only set when kind is TokenKind::Error.
};

}  // namespace fuga