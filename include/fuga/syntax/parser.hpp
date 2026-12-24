/// @file parser.hpp
/// @brief Recursive-descent parser: tokens to AST.

#pragma once

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/lexer.hpp"

namespace fuga {

/// @brief What kind of file is parsed: a piece, or a library that a piece uses
enum class FileKind {
    Piece,    ///< Has a header (key, time ...) and the voices or chords to play
    Library,  ///< Only `use`, `phrase` and `progression`. No header, nothing to play.
    Parts,    ///< Voices for a piece, which takes them with `from`: no header, no chords.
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
/// The rules are implemented by part of the language: parser.cpp (tokens, files and
/// declarations), parse_header.cpp, parse_notes.cpp (voices and phrases) and
/// parse_chords.cpp.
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

    /// @brief True if a declaration starts here: `use`, `phrase`, `voice`, `progression`,
    ///        `chords` or `pattern`.
    [[nodiscard]] bool at_declaration() const {
        return check(TokenKind::KwPhrase) || check(TokenKind::KwVoice) ||
               check(TokenKind::KwProgression) || check(TokenKind::KwChords) ||
               check(TokenKind::KwUse) || check(TokenKind::KwPattern);
    }

    /// @brief True if a line of the header starts here: `key`, `time`, `tempo` or `pickup`.
    [[nodiscard]] bool at_header() const {
        return check(TokenKind::KwKey) || check(TokenKind::KwTime) || check(TokenKind::KwTempo) ||
               check(TokenKind::KwPickup) || check(TokenKind::KwStyle);
    }

    /// @brief Skips tokens until the next `phrase` or `voice` (or Eof).
    void skip_to_declaration();

    /// @brief Describes the current token for messages: `'C4'` or `end of file`
    [[nodiscard]] std::string describe_current() const;

    // ----Grammar rules---- //

    /// @brief header = key_decl, time_decl, [ pickup_decl ], [ tempo_decl ], [ style_decl ]
    void parse_header(ast::Score& score);
    /// @brief key_decl = "key", pitch_class, mode
    bool parse_key(ast::KeySig& key);
    /// @brief time_decl = "time", integer, "/", denominator
    bool parse_time(ast::TimeSig& time);

    /// @brief tempo_decl = "tempo", integer   (1 to 400 quarter notes per minute)
    bool parse_tempo(ast::Tempo& tempo);
    /// @brief The integer after `tempo`, 1 to 400, read; reported if it is not one.
    std::optional<std::uint32_t> parse_bpm();

    /// @brief style_decl = "style", ( "classical" | "jazz" | "free" )
    bool parse_style(ast::StyleLine& style);

    /// @brief pickup_decl = "pickup", integer, "/", denominator
    bool parse_pickup(ast::Pickup& pickup);

    /// @brief use = "use" , string
    bool parse_use(ast::Use& use);

    /// @brief Reports that a library or a file of parts declares something only a piece can
    ///        (rules not-a-library and not-a-part).
    /// @param keyword What it declares, as written: `voice`, `chords`, `key`...
    void not_allowed(FileKind kind, SourceLoc loc, std::string_view keyword);

    /// @brief path = string: a file name in quotes, not empty.
    /// @param path Where it is written, without the quotes.
    bool parse_path(std::string& path);

    /// @brief Adds a phrase or a voice to the score, or reports that its name is taken.
    /// @param kind `phrase` or `voice`, for the message and the rule id.
    template <typename T>
    void add_declaration(std::vector<T>& declared, T&& item, const std::string& kind);

    /// @brief phrase = "phrase" , identifier , body
    bool parse_phrase(ast::Phrase& phrase);

    /// @brief progression = "progression" , identifier , chord_body
    bool parse_progression(ast::Progression& progression);

    /// @brief pattern = "pattern" , identifier , "{" , row , { row } , "}"
    ///        where row = identifier , cells , { "|" , cells } , [ "|" ]
    bool parse_pattern(ast::Pattern& pattern);
    /// @brief Reports rows that do not have the bars and cells of the first one.
    void check_grid(const ast::Pattern& pattern);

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

    /// @brief voice = "voice" , identifier , ( instrument , body | "from" , string )
    bool parse_voice(ast::Voice& voice);
    /// @brief The body of a voice or a phrase, after its "{":
    ///        part , { "|" , part } , [ "|" ] , "}", where part = bar | call
    /// @param bars Where the bars are added.
    /// @param what How to call it in the messages, e.g. `voice 'bass'`.
    /// @param loc  Where to report that it has no notes.
    void parse_bars(std::vector<ast::Part<ast::Bar>>& parts, const std::string& what,
                    SourceLoc loc);
    /// @brief transposition = "(" , ( "up" | "down" ) , [ quality ] , integer , ")",
    ///        where quality = "major" | "minor" | "perfect"
    /// @return The move: 7 steps for `(up 8)`, and also 2 semitones for `(up major 2)`, an
    ///         exact interval. No move if there is no "(", and std::nullopt after an error.
    std::optional<ast::Shift> parse_transposition();
    /// @brief dynamic = "@" , ( "ppp" | "pp" | "p" | "mp" | "mf" | "f" | "ff" | "fff" |
    ///        "cresc" | "dim" ). Kept until the next note, rest, chord or call takes it.
    void parse_dynamic();
    /// @brief tempo_mark = "tempo" , ( integer | "rit" | "accel" ). Kept, like a dynamic,
    ///        until the next note, rest, chord or call takes it.
    void parse_tempo_mark();
    /// @brief `key D major` or `time 3/4` in the music, kept for what comes next.
    /// @param at_bar_start False if a note or a chord of the bar came before it: then it is
    ///        reported, because a key or a time signature changes at a bar line.
    void parse_signature_mark(bool at_bar_start);
    /// @brief Gives what is kept, the dynamics, tempos, key and time signature written
    ///        before it, to a note, a rest, a chord or a call (an ast::Event,
    ///        ast::ChordEvent or ast::Call).
    template <typename T>
    void take_marks(T& to) {
        to.dynamic = std::exchange(dynamic_, std::nullopt);
        to.change = std::exchange(change_, std::nullopt);
        to.tempo = std::exchange(tempo_, std::nullopt);
        to.tempo_change = std::exchange(tempo_change_, std::nullopt);
        to.key = std::exchange(key_, std::nullopt);
        to.time = std::exchange(time_, std::nullopt);
    }
    /// @brief Adds @p call to @p parts @p times times. What is written before it, such as
    ///        `@cresc chorus * 2`, goes with the whole repeat: only the first copy keeps it.
    template <typename BarT>
    static void add_calls(std::vector<ast::Part<BarT>>& parts, ast::Call call, std::size_t times) {
        parts.emplace_back(call);
        call.dynamic.reset();
        call.change.reset();
        call.tempo.reset();
        call.tempo_change.reset();
        call.key.reset();
        call.time.reset();
        if (times > 1) parts.insert(parts.end(), times - 1, ast::Part<BarT>(call));
    }
    /// @brief Forgets what is kept: a body starts with nothing.
    void forget_marks() {
        dynamic_.reset();
        change_.reset();
        tempo_.reset();
        tempo_change_.reset();
        key_.reset();
        time_.reset();
    }
    /// @brief Reports a dynamic, a tempo, a key or a time signature kept at the end of a
    ///        body, with nothing after it.
    void check_no_mark_left();

    /// @brief repeat = [ "*" , integer ]: how many times a part is played.
    /// @return 1 if there is no "*", and after an error (so the part is kept once).
    std::size_t parse_repeat();
    /// @brief After a part and its repeat, only a bar line or the end of the body may follow.
    /// @param what The part, for the message: `phrase 'ground'`, `the bar`.
    void expect_end_of_part(const std::string& what);
    /// @brief call = identifier , [ transposition ] , repeat. Adds the call to @p parts.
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
    std::vector<ast::Pattern> patterns_;          ///< Drum patterns declared so far.
    std::optional<ast::Dynamic> dynamic_;         ///< A level read, for what comes next.
    std::optional<ast::Dynamic> change_;          ///< A `@cresc` or `@dim` read, likewise.
    SourceLoc dynamic_loc_;                       ///< Where the last of them was written.
    std::optional<ast::Tempo> tempo_;             ///< A `tempo 120` read, for what comes next.
    std::optional<ast::TempoChangeMark> tempo_change_;  ///< A `tempo rit` read, likewise.
    std::optional<ast::KeySig> key_;                    ///< A `key D major` read, likewise.
    std::optional<ast::TimeSig> time_;                  ///< A `time 3/4` read, likewise.
    std::vector<ast::Phrase> phrases_;                  ///< Phrases declared so far.
};

}  // namespace fuga