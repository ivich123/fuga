/// @file parser.hpp
/// @brief Recursive-descent parser: tokens to AST.

#pragma once

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/lexer.hpp"

namespace fuga {

/// @brief What kind of file is parsed: a piece, or a library that a piece uses
enum class FileKind {
    Piece,    ///< Has a header (key, time ...) and the voices or chords to play
    Library,  ///< Only `use`, `phrase` and `progression`. No header, nothing to play.
};

/// @brief Builds an ast::Score from source text.
///
/// One function per grammar rule (see docs/grammar.ebnf), with one token of
/// lookahead. Errors are reported to the DiagnosticEngine and parsing goes
/// on: after an error the parser skips tokens until a safe point (the next
/// bar line, `}` or `voice`) so that several errors can be reported in one
/// run. Lexical errors are reported here too: the grammar functions never
/// see TokenKind::Error tokens.
///
/// Usage:
/// @code
/// fuga::DiagnosticEngine diags;
/// fuga::Parser parser(source, diags);
/// fuga::ast::Score score = parser.parse();
/// if (diags.has_errors()) { ... }
/// @endcode
///
/// @note The source buffer must outlive the parser.

class Parser {
public:
    /// @brief Creates a parser and reads the first token.
    /// @param source Text of a `.fuga` file.
    /// @param diags Where errors are reported.
    /// @param file Number of the file, for the positions (see SourceManager).
    Parser(std::string_view source, DiagnosticEngine& diags, FileId file = 0);

    /// @brief Parses a file that uses no others: parse_file(), then expand() and a check
    ///        that it has something to play.
    /// @return The tree. If errors were reported, it may be incomplete, so
    /// check DiagnosticEngine::has_errors() before using it.
    ast::Score parse();

    /// @brief Parses the whole input, without expanding the calls.
    /// @return The tree as written: calls to phrases and progressions are still calls,
    ///         because they may refer to other files (see expand()).
    ast::Score parse_file(FileKind kind);

private:
    // ----Token handling---- //

    /// @brief Moves to the next token, reporting and skipping lexical errors.
    void advance();

    /// @brief True if the current token is of kind @p kind.
    [[nodiscard]] bool check(TokenKind kind) const { return tok_.kind == kind; }

    /// @brief Consumes the current token if it is of kind @p kind.
    /// @return True if it was consumed
    bool accept(TokenKind kind);

    /// @brief Consumes a token of kind @p kind or reports an error.
    /// @param kind What is required.
    /// @param what How to call it in the message e.g. `"'{'"`.
    bool expect(TokenKind kind, std::string_view what);

    /// @brief Reports an error at the current token.
    void error_here(std::string message);

    /// @brief Skips tokens until one of @p kinds, a declaration (or Eof) is current.
    void skip_until(std::initializer_list<TokenKind> kinds);

    /// @brief True if a declaration starts here: `use`, `phrase`, `voice`, `progression`
    ///        or `chords`.
    [[nodiscard]] bool at_declaration() const {
        return check(TokenKind::KwPhrase) || check(TokenKind::KwVoice) ||
               check(TokenKind::KwProgression) || check(TokenKind::KwChords) ||
               check(TokenKind::KwUse);
    }

    /// @brief True if a line of the header starts here: `key`, `time`, `tempo` or `pickup`.
    [[nodiscard]] bool at_header() const {
        return check(TokenKind::KwKey) || check(TokenKind::KwTime) || check(TokenKind::KwTempo) ||
               check(TokenKind::KwPickup);
    }

    /// @brief Skips tokens until the next `phrase` or `voice` (or Eof).
    void skip_to_declaration();

    /// @brief Describes the current token for messages: `'C4'` or `end of file`
    [[nodiscard]] std::string describe_current() const;

    // ----Grammar rules---- //

    /// @brief header = key_decl, time_decl, [ pickup_decl ], [ tempo_decl ]
    void parse_header(ast::Score& score);
    /// @brief key_decl = "key", pitch_class, mode
    bool parse_key(ast::KeySig& key);
    /// @brief time_decl = "time", integer, "/", denominator
    bool parse_time(ast::TimeSig& time);

    /// @brief tempo_decl = "tempo", integer   (1 to 400 quarter notes per minute)
    bool parse_tempo(ast::Tempo& tempo);

    /// @brief pickup_decl = "pickup", integer, "/", denominator
    bool parse_pickup(ast::Pickup& pickup);

    /// @brief use = "use" , string
    bool parse_use(ast::Use& use);

    /// @brief Reports that a library declares something only a piece can (rule not-a-library).
    /// @param keyword What it declares, as written: `voice`, `chords`, `key`...
    void not_a_library(SourceLoc loc, std::string_view keyword);

    /// @brief Adds a phrase or a voice to the score, or reports that its name is taken.
    /// @param kind `phrase` or `voice`, for the message and the rule id.
    template <typename T>
    void add_declaration(std::vector<T>& declared, T&& item, const std::string& kind);

    /// @brief phrase = "phrase" , identifier , body
    bool parse_phrase(ast::Phrase& phrase);

    /// @brief progression = "progression" , identifier , chord_body
    bool parse_progression(ast::Progression& progression);

    /// @brief chords = "chords" , instrument , chord_body
    bool parse_chords(ast::Chords& chords);

    /// @brief The body of a list of chords, after its "{":
    ///        chord_part , { "|" , chord_part } , [ "|" ] , "}"
    ///        where chord_part = chord_bar | identifier
    /// @param bars Where the bars are added.
    /// @param what How to call it in the messages, e.g. `progression 'verse'`.
    /// @param loc  Where to report that it has no chords.
    void parse_chord_bars(std::vector<ast::Part<ast::ChordBar>>& parts, const std::string& what,
                          SourceLoc loc);
    /// @brief Adds a call to a progression to @p parts.
    void parse_progression_call(std::vector<ast::Part<ast::ChordBar>>& parts);
    /// @brief chord_bar = ( chord | rest ) , [ duration ] , { ... }
    void parse_chord_bar(ast::ChordBar& bar);

    /// @brief instrument = [ "on" , identifier ]
    /// @return False after an error. True if there is no instrument.
    bool parse_instrument(ast::InstrumentRef& instrument);

    /// @brief voice = "voice" , identifier , instrument , body
    bool parse_voice(ast::Voice& voice);
    /// @brief The body of a voice or a phrase, after its "{":
    ///        part , { "|" , part } , [ "|" ] , "}", where part = bar | call
    /// @param bars Where the bars are added.
    /// @param what How to call it in the messages, e.g. `voice 'bass'`.
    /// @param loc  Where to report that it has no notes.
    void parse_bars(std::vector<ast::Part<ast::Bar>>& parts, const std::string& what,
                    SourceLoc loc);
    /// @brief transposition = "(" , ( "up" | "down" ) , integer , ")"
    /// @return How many steps of the scale to move, negative for down: 7 for
    ///         `(up 8)`, 0 if there is no "(", or std::nullopt after an error.
    std::optional<int> parse_transposition();
    /// @brief call = identifier , [ transposition ]. Adds the call to @p parts.
    void parse_call(std::vector<ast::Part<ast::Bar>>& parts);
    /// @brief bar = event , { event }
    /// @param current Sticky note value of the voice, updated by explicit durations.
    void parse_bar(ast::Bar& bar, ast::NoteValue& current);
    /// @brief event = note, [ duration ], [ "~" ] | rest, [ duration ]
    /// @param current Sticky note value of the voice, updated by explicit durations.
    void parse_event(ast::Event& event, ast::NoteValue& current);

    Lexer lexer_;                                 ///< Token source.
    DiagnosticEngine& diags_;                     ///< Error sink
    Token tok_;                                   ///< Current token (the lookahead)
    std::vector<ast::Progression> progressions_;  ///< Progressions declared so far.
    std::vector<ast::Phrase> phrases_;            ///< Phrases declared so far.
};

/// @brief Decodes a pitch class token text such as `F#` or `Bb`.
/// @return The decoded value, or std::nullopt if the text is malformed
std::optional<ast::PitchClass> decode_pitch_class(std::string_view text);

/// @brief Decodes a note token text such as `C4` or `Bb2`
/// @return The decoded value, or std::nullopt if the text is malformed
std::optional<ast::Pitch> decode_note(std::string_view text);

/// @brief Decodes a duration token text such as `:4` or `:8`.
/// @return The decoded value, or std::nullopt if the number is not
/// 1, 2, 4, 8, 16 or 32 (e.g. `:3`).
std::optional<ast::NoteValue> decode_duration(std::string_view text);
}  // namespace fuga