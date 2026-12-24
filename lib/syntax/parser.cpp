/// @file parser.cpp
/// @brief The parser: tokens, files and their declarations.
///
/// The grammar rules are in the parse_*.cpp files next to this one, by part of the
/// language: parse_header.cpp, parse_notes.cpp and parse_chords.cpp.

#include "fuga/syntax/parser.hpp"

#include <cstddef>
#include <string>
#include <utility>

#include "fuga/syntax/decode.hpp"
#include "fuga/syntax/expand.hpp"

namespace fuga {

// --- Token handling ----------------------------------------------------------

Parser::Parser(std::string_view source, DiagnosticEngine& diags, FileId file)
    : lexer_(source, file), diags_(diags) {
    advance();
}

void Parser::advance() {
    while (true) {
        tok_ = lexer_.next();
        if (tok_.kind != TokenKind::Error) return;
        // Lexical errors are reported here and skipped.
        diags_.error(tok_.loc, std::string(tok_.message) + " '" + std::string(tok_.text) + "'");
    }
}

bool Parser::accept(TokenKind kind) {
    if (!check(kind)) return false;
    advance();
    return true;
}

bool Parser::expect(TokenKind kind, std::string_view what) {
    if (accept(kind)) return true;
    error_here("expected " + std::string(what) + ", found " + describe_current());
    return false;
}

void Parser::error_here(std::string message) { diags_.error(tok_.loc, std::move(message)); }

void Parser::skip_until(std::initializer_list<TokenKind> kinds) {
    while (!check(TokenKind::Eof) && !at_declaration()) {
        for (TokenKind k : kinds) {
            if (check(k)) return;
        }
        advance();
    }
}

void Parser::skip_to_declaration() { skip_until({}); }

std::string Parser::describe_current() const {
    if (check(TokenKind::Eof)) return "end of file";
    return "'" + std::string(tok_.text) + "'";
}

// --- Files and declarations ----------------------------------------------------

template <typename T>
void Parser::add_declaration(std::vector<T>& declared, T&& item, const std::string& kind) {
    if (const T* first = ast::find_by_name(declared, item.name)) {
        diags_.error(item.loc,
                     kind + " '" + item.name + "' is already declared at line " +
                         std::to_string(first->loc.line),
                     "duplicate-" + kind);
        return;
    }
    declared.push_back(std::move(item));
}

ast::Score Parser::parse() {
    ast::Score score = parse_file(FileKind::Piece);

    // Second phase: replace every call with the bars it stands for.
    expand(score, diags_);

    if (score.voices.empty() && !score.chords && !diags_.has_errors()) {
        error_here("expected at least one voice, or chords");
    }
    return score;
}

ast::Score Parser::parse_file(FileKind kind) {
    ast::Score score;
    while (check(TokenKind::KwUse)) {
        ast::Use use;
        if (parse_use(use)) {
            score.uses.push_back(std::move(use));
        } else {
            skip_until({TokenKind::KwKey});
        }
    }

    if (kind == FileKind::Piece) parse_header(score);

    while (!check(TokenKind::Eof)) {
        if (check(TokenKind::KwPhrase)) {
            ast::Phrase phrase;
            if (parse_phrase(phrase)) {
                add_declaration(phrases_, std::move(phrase), "phrase");
            } else {
                skip_to_declaration();
            }
        } else if (check(TokenKind::KwVoice)) {
            // In a library the voice is read anyway, to skip it whole, and then dropped.
            ast::Voice voice;
            if (!parse_voice(voice)) {
                skip_to_declaration();
            } else if (kind == FileKind::Library) {
                not_allowed(kind, voice.loc, "voice");
            } else if (kind == FileKind::Parts && voice.from) {
                diags_.error(voice.from->loc,
                             "only the piece can take a voice from another file, not a file of "
                             "parts",
                             "not-a-part");
            } else {
                add_declaration(score.voices, std::move(voice), "voice");
            }
        } else if (check(TokenKind::KwProgression)) {
            ast::Progression progression;
            if (parse_progression(progression)) {
                add_declaration(progressions_, std::move(progression), "progression");
            } else {
                skip_to_declaration();
            }
        } else if (check(TokenKind::KwPattern)) {
            ast::Pattern pattern;
            if (parse_pattern(pattern)) {
                add_declaration(patterns_, std::move(pattern), "pattern");
            } else {
                skip_to_declaration();
            }
        } else if (check(TokenKind::KwUse)) {
            // Still read: the file it names is used anyway, so its phrases are not unknown.
            diags_.error(tok_.loc, "'use' lines must come first", "misplaced-use");
            ast::Use use;
            if (parse_use(use)) {
                score.uses.push_back(std::move(use));
            } else {
                skip_to_declaration();
            }
        } else if (check(TokenKind::KwChords)) {
            ast::Chords chords;
            if (!parse_chords(chords)) {
                skip_to_declaration();
            } else if (kind != FileKind::Piece) {
                not_allowed(kind, chords.loc, "chords");
            } else if (score.chords) {
                diags_.error(chords.loc, "the chords are already declared at line " +
                                             std::to_string(score.chords->loc.line));
            } else {
                score.chords = std::move(chords);
            }
        } else if (kind != FileKind::Piece && at_header()) {
            not_allowed(kind, tok_.loc, tok_.text);
            skip_to_declaration();
        } else {
            error_here("expected 'voice', 'phrase', 'chords', 'progression' or 'pattern', found " +
                       describe_current());
            skip_to_declaration();
        }
    }

    score.phrases = std::move(phrases_);
    score.progressions = std::move(progressions_);
    score.patterns = std::move(patterns_);
    return score;
}

void Parser::parse_dynamic() {
    const std::string_view name = tok_.text.substr(1);  // without the '@'
    const auto dynamic = ast::dynamic_from_name(name);
    const bool change = dynamic == ast::Dynamic::Cresc || dynamic == ast::Dynamic::Dim;
    if (!dynamic) {
        error_here("unknown dynamic " + describe_current() +
                   " (expected @ppp, @pp, @p, @mp, @mf, @f, @ff, @fff, @cresc or @dim)");
    } else if (change ? change_.has_value() : (dynamic_ || change_)) {
        // A level and then a change may come together: `@f @cresc C4`.
        error_here(
            "two dynamics in a row: before a note, a rest, a chord or a call there can "
            "be a level and then @cresc or @dim");
    } else {
        (change ? change_ : dynamic_) = dynamic;
        dynamic_loc_ = tok_.loc;
    }
    advance();
}

void Parser::parse_tempo_mark() {
    const SourceLoc loc = tok_.loc;
    advance();  // `tempo`
    if (check(TokenKind::Integer)) {
        const auto bpm = parse_bpm();
        if (!bpm) return;
        if (tempo_ || tempo_change_) {
            diags_.error(loc,
                         "two tempos in a row: before a note, a rest, a chord or a call there "
                         "can be a tempo and then rit or accel");
            return;
        }
        tempo_ = ast::Tempo{*bpm, loc};
        return;
    }
    const bool rit = check(TokenKind::Identifier) && tok_.text == "rit";
    const bool accel = check(TokenKind::Identifier) && tok_.text == "accel";
    if (!rit && !accel) {
        error_here("expected a tempo in beats per minute, rit or accel after 'tempo', found " +
                   describe_current());
        if (check(TokenKind::Identifier)) advance();  // `tempo fast`: one mistake, not two
        return;
    }
    advance();
    if (tempo_change_) {
        diags_.error(loc,
                     "two tempos in a row: before a note, a rest, a chord or a call there can "
                     "be a tempo and then rit or accel");
        return;
    }
    tempo_change_ =
        ast::TempoChangeMark{rit ? ast::TempoChange::Rit : ast::TempoChange::Accel, loc};
}

void Parser::parse_signature_mark(bool at_bar_start) {
    const bool key = check(TokenKind::KwKey);
    const std::string what = key ? "key" : "time signature";
    const SourceLoc loc = tok_.loc;
    ast::KeySig new_key;
    ast::TimeSig new_time;
    if (!(key ? parse_key(new_key) : parse_time(new_time))) return;  // reported
    if (!at_bar_start) {
        diags_.error(
            loc, "a new " + what + " goes at the start of a bar, before its first note or chord");
        return;
    }
    if (key ? key_.has_value() : time_.has_value()) {
        diags_.error(loc, "two " + std::string(key ? "keys" : "time signatures") +
                              " in a row: a bar starts with one");
        return;
    }
    if (key) {
        key_ = new_key;
    } else {
        time_ = new_time;
    }
}

void Parser::check_no_mark_left() {
    if (dynamic_ || change_) {
        diags_.error(dynamic_loc_,
                     "a dynamic is followed by a note, a rest, a chord or a call, not by the end");
    }
    if (tempo_ || tempo_change_) {
        diags_.error(tempo_ ? tempo_->loc : tempo_change_->loc,
                     "a tempo is followed by a note, a rest, a chord or a call, not by the end");
    }
    if (key_) {
        diags_.error(key_->loc,
                     "a new key is followed by a note, a rest, a chord or a call, not by the end");
    }
    if (time_) {
        diags_.error(time_->loc,
                     "a new time signature is followed by a note, a rest, a chord or a call, "
                     "not by the end");
    }
    forget_marks();
}

std::size_t Parser::parse_repeat() {
    if (!accept(TokenKind::Star)) return 1;

    if (!check(TokenKind::Integer)) {
        error_here("expected how many times after '*', found " + describe_current());
        // `* x` stands for a number written wrong: skip it. A bar line or a `}` is kept,
        // because it ends the part.
        if (!check(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
            !at_declaration()) {
            advance();
        }
        return 1;
    }
    const auto times = decode_unsigned(tok_.text);
    if (!times || *times == 0) {
        error_here("invalid number of times " + describe_current() + " (expected 1 or more)");
    } else if (*times > kMaxBars) {
        // Checked here, before the bars are copied: expand() only sees the copies.
        diags_.error(tok_.loc,
                     "a part cannot be repeated more than " + std::to_string(kMaxBars) +
                         " times, found " + describe_current(),
                     "too-many-bars");
    } else {
        advance();
        return *times;
    }
    advance();
    return 1;
}

void Parser::expect_end_of_part(const std::string& what) {
    if (accept(TokenKind::Bar) || check(TokenKind::RBrace) || check(TokenKind::Eof) ||
        at_declaration()) {
        return;
    }
    error_here("expected '|' after " + what + ", found " + describe_current());
}

void Parser::not_allowed(FileKind kind, SourceLoc loc, std::string_view keyword) {
    if (kind == FileKind::Parts) {
        diags_.error(loc,
                     "a file of parts can only declare voices, phrases and progressions, not '" +
                         std::string(keyword) + "'",
                     "not-a-part");
        return;
    }
    diags_.error(
        loc,
        "a used file can only declare phrases and progressions, not '" + std::string(keyword) + "'",
        "not-a-library");
}

bool Parser::parse_use(ast::Use& use) {
    use.loc = tok_.loc;
    if (!expect(TokenKind::KwUse, "'use'")) return false;
    return parse_path(use.path);
}

bool Parser::parse_path(std::string& path) {
    if (!check(TokenKind::String)) {
        error_here("expected a file name in quotes, found " + describe_current());
        return false;
    }
    std::string_view text = tok_.text;
    text.remove_prefix(1);
    text.remove_suffix(1);
    if (text.empty()) {
        error_here("expected a file name, found " + describe_current());
        return false;
    }
    path = text;
    advance();
    return true;
}

bool Parser::parse_instrument(ast::InstrumentRef& instrument) {
    // Not a keyword: "on" only has a meaning here.
    if (!check(TokenKind::Identifier) || tok_.text != "on") return true;
    advance();

    if (!check(TokenKind::Identifier)) {
        error_here("expected an instrument (e.g. piano), found " + describe_current());
        return false;
    }
    instrument.name = std::string(tok_.text);
    instrument.loc = tok_.loc;
    advance();
    return true;
}

}  // namespace fuga
