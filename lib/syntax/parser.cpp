/// @file parser.cpp
/// @brief Implementation of the recursive-descent parser.

#include "fuga/syntax/parser.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "fuga/syntax/expand.hpp"

namespace fuga {

namespace {

/// @brief True if @p n is a valid note value denominator (1, 2, 4, 8, 16, 32).
bool is_valid_denominator(unsigned n) {
    return n == 1 || n == 2 || n == 4 || n == 8 || n == 16 || n == 32;
}

/// @brief Parses a whole string of digits.
/// @return The number, or std::nullopt if empty, not all digits, too big, or
///         written with leading zeros ("04"; "0" alone is fine).
std::optional<unsigned> parse_unsigned(std::string_view text) {
    if (text.size() > 1 && text.front() == '0') return std::nullopt;
    unsigned value = 0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) return std::nullopt;
    return value;
}

/// @brief True for a word like `c4` or `bb3`: a note written in lowercase.
bool looks_like_a_note(std::string_view word) {
    if (word.size() < 2 || word.front() < 'a' || word.front() > 'g') return false;
    for (std::size_t i = 1; i + 1 < word.size(); ++i) {
        if (word[i] != 'b' && word[i] != '#') return false;
    }
    return word.back() >= '0' && word.back() <= '9';
}

/// @brief `c4` as it should be written: `C4`.
std::string to_uppercase_note(std::string_view word) {
    std::string note(word);
    note.front() = static_cast<char>(note.front() - 'a' + 'A');
    return note;
}

/// @brief The voice or phrase called @p name, or nullptr if there is none yet.
template <typename T>
const T* find_by_name(const std::vector<T>& declared, std::string_view name) {
    for (const T& d : declared) {
        if (d.name == name) return &d;
    }
    return nullptr;
}

}  // namespace

// --- Value decoders ---------------------------------------------------------

std::optional<ast::PitchClass> decode_pitch_class(std::string_view text) {
    if (text.empty() || text[0] < 'A' || text[0] > 'G') return std::nullopt;

    ast::PitchClass pc;
    pc.letter = text[0];

    std::size_t i = 1;
    while (i < text.size() && (text[i] == '#' || text[i] == 'b')) {
        pc.alter = static_cast<std::int8_t>(pc.alter + (text[i] == '#' ? 1 : -1));
        ++i;
    }
    if (i != text.size() || pc.alter < -2 || pc.alter > 2) return std::nullopt;
    return pc;
}

std::optional<ast::Pitch> decode_note(std::string_view text) {
    if (text.size() < 2) return std::nullopt;

    const char octave = text.back();
    if (octave < '0' || octave > '9') return std::nullopt;

    const auto pc = decode_pitch_class(text.substr(0, text.size() - 1));
    if (!pc) return std::nullopt;

    return ast::Pitch{*pc, static_cast<std::int8_t>(octave - '0')};
}

std::optional<ast::NoteValue> decode_duration(std::string_view text) {
    if (text.empty() || text.front() != ':') return std::nullopt;
    text.remove_prefix(1);

    bool triplet = false;
    if (!text.empty() && text.back() == 't') {
        triplet = true;
        text.remove_suffix(1);
    }

    bool dotted = false;
    if (!text.empty() && text.back() == '.') {
        dotted = true;
        text.remove_suffix(1);
    }

    if (dotted && triplet) return std::nullopt;

    const auto n = parse_unsigned(text);
    if (!n || !is_valid_denominator(*n)) return std::nullopt;
    return ast::NoteValue{static_cast<std::uint8_t>(*n), dotted, triplet};
}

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

// --- Grammar rules -------------------------------------------------------------

template <typename T>
void Parser::add_declaration(std::vector<T>& declared, T&& item, const std::string& kind) {
    if (const T* first = find_by_name(declared, item.name)) {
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
                not_a_library(voice.loc, "voice");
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
            } else if (kind == FileKind::Library) {
                not_a_library(chords.loc, "chords");
            } else if (score.chords) {
                diags_.error(chords.loc, "the chords are already declared at line " +
                                             std::to_string(score.chords->loc.line));
            } else {
                score.chords = std::move(chords);
            }
        } else if (kind == FileKind::Library && at_header()) {
            not_a_library(tok_.loc, tok_.text);
            skip_to_declaration();
        } else {
            error_here("expected 'voice', 'phrase', 'chords' or 'progression', found " +
                       describe_current());
            skip_to_declaration();
        }
    }

    score.phrases = std::move(phrases_);
    score.progressions = std::move(progressions_);
    return score;
}

void Parser::parse_header(ast::Score& score) {
    if (!parse_key(score.key)) skip_until({TokenKind::KwTime});
    if (!parse_time(score.time)) {
        skip_until({TokenKind::KwPickup, TokenKind::KwTempo});
    }

    if (check(TokenKind::KwPickup)) {
        ast::Pickup pickup;
        if (parse_pickup(pickup)) {
            score.pickup = pickup;
        } else {
            skip_until({TokenKind::KwTempo});
        }
    }

    if (check(TokenKind::KwTempo)) {
        ast::Tempo tempo;
        if (parse_tempo(tempo)) {
            score.tempo = tempo;
        } else {
            skip_to_declaration();
        }
    }
}

bool Parser::parse_key(ast::KeySig& key) {
    key.loc = tok_.loc;
    if (!expect(TokenKind::KwKey, "'key'")) return false;

    if (!check(TokenKind::PitchClass)) {
        error_here("expected a key note without octave (e.g. C, F#, Bb), found " +
                   describe_current());
        return false;
    }
    key.tonic = *decode_pitch_class(tok_.text);  // the lexer guarantees the shape
    advance();

    if (accept(TokenKind::KwMajor)) {
        key.mode = ast::Mode::Major;
    } else if (accept(TokenKind::KwMinor)) {
        key.mode = ast::Mode::Minor;
    } else {
        error_here("expected 'major' or 'minor', found " + describe_current());
        return false;
    }
    return true;
}

bool Parser::parse_time(ast::TimeSig& time) {
    time.loc = tok_.loc;
    if (!expect(TokenKind::KwTime, "'time'")) return false;

    if (!check(TokenKind::Integer)) {
        error_here("expected the number of beats, found " + describe_current());
        return false;
    }
    const auto beats = parse_unsigned(tok_.text);
    if (!beats || *beats == 0 || *beats > 64) {
        error_here("invalid number of beats " + describe_current() + " (expected 1 to 64)");
        return false;
    }
    time.beats = *beats;
    advance();

    if (!expect(TokenKind::Slash, "'/'")) return false;

    if (!check(TokenKind::Integer)) {
        error_here("expected the beat unit, found " + describe_current());
        return false;
    }
    const auto unit = parse_unsigned(tok_.text);
    if (!unit || !is_valid_denominator(*unit)) {
        error_here("invalid beat unit " + describe_current() + " (expected 1, 2, 4, 8, 16 or 32)");
        return false;
    }
    time.beat_unit = static_cast<std::uint8_t>(*unit);
    advance();
    return true;
}

bool Parser::parse_pickup(ast::Pickup& pickup) {
    pickup.loc = tok_.loc;
    if (!expect(TokenKind::KwPickup, "'pickup'")) return false;
    if (!check(TokenKind::Integer)) {
        error_here("expected the number of beats, found " + describe_current());
        return false;
    }

    const auto beats = parse_unsigned(tok_.text);
    if (!beats || *beats == 0 || *beats > 64) {
        error_here("invalid number of beats " + describe_current() + " (expected 1 to 64)");
        return false;
    }
    pickup.beats = *beats;
    advance();
    if (!expect(TokenKind::Slash, "'/'")) return false;

    if (!check(TokenKind::Integer)) {
        error_here("expected the beat unit, found " + describe_current());
        return false;
    }

    const auto unit = parse_unsigned(tok_.text);
    if (!unit || !is_valid_denominator(*unit)) {
        error_here("invalid beat unit " + describe_current() + " (expected 1, 2, 4, 8, 16 or 32)");
        return false;
    }
    pickup.beat_unit = static_cast<std::uint8_t>(*unit);
    advance();
    return true;
}

void Parser::not_a_library(SourceLoc loc, std::string_view keyword) {
    diags_.error(
        loc,
        "a used file can only declare phrases and progressions, not '" + std::string(keyword) + "'",
        "not-a-library");
}

bool Parser::parse_use(ast::Use& use) {
    use.loc = tok_.loc;
    if (!expect(TokenKind::KwUse, "'use'")) return false;

    if (!check(TokenKind::String)) {
        error_here("expected a file name in quotes, found " + describe_current());
        return false;
    }
    std::string_view path = tok_.text;
    path.remove_prefix(1);
    path.remove_suffix(1);
    if (path.empty()) {
        error_here("expected a file name, found " + describe_current());
        return false;
    }
    use.path = path;
    advance();
    return true;
}

bool Parser::parse_tempo(ast::Tempo& tempo) {
    tempo.loc = tok_.loc;
    if (!expect(TokenKind::KwTempo, "'tempo'")) return false;

    if (!check(TokenKind::Integer)) {
        error_here("expected the tempo in beats per minute, found " + describe_current());
        return false;
    }
    const auto bpm = parse_unsigned(tok_.text);
    if (!bpm || *bpm == 0 || *bpm > 400) {
        error_here("invalid tempo " + describe_current() + " (expected 1 to 400)");
        return false;
    }
    tempo.bpm = *bpm;
    advance();
    return true;
}

bool Parser::parse_phrase(ast::Phrase& phrase) {
    phrase.loc = tok_.loc;
    if (!expect(TokenKind::KwPhrase, "'phrase'")) return false;

    if (!check(TokenKind::Identifier)) {
        error_here("expected a phrase name (e.g. chorus), found " + describe_current());
        return false;
    }
    phrase.name = std::string(tok_.text);
    advance();

    if (!expect(TokenKind::LBrace, "'{'")) return false;

    parse_bars(phrase.parts, "phrase '" + phrase.name + "'", phrase.loc);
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

bool Parser::parse_progression(ast::Progression& progression) {
    progression.loc = tok_.loc;
    if (!expect(TokenKind::KwProgression, "'progression'")) return false;

    if (!check(TokenKind::Identifier)) {
        error_here("expected a progression name (e.g. verse), found " + describe_current());
        return false;
    }
    progression.name = std::string(tok_.text);
    advance();

    if (!expect(TokenKind::LBrace, "'{'")) return false;

    parse_chord_bars(progression.parts, "progression '" + progression.name + "'", progression.loc);
    return true;
}

bool Parser::parse_chords(ast::Chords& chords) {
    chords.loc = tok_.loc;
    if (!expect(TokenKind::KwChords, "'chords'")) return false;
    if (!parse_instrument(chords.instrument)) return false;
    if (!expect(TokenKind::LBrace, "'{'")) return false;

    parse_chord_bars(chords.parts, "'chords'", chords.loc);
    return true;
}

void Parser::parse_chord_bars(std::vector<ast::Part<ast::ChordBar>>& parts, const std::string& what,
                              SourceLoc loc) {
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof) && !at_declaration()) {
        if (check(TokenKind::Bar)) {
            error_here("empty bar");
            advance();
            continue;
        }
        if (check(TokenKind::Identifier)) {
            parse_progression_call(parts);
            continue;
        }

        ast::ChordBar bar;
        parse_chord_bar(bar);
        if (!bar.events.empty()) parts.emplace_back(std::move(bar));
        accept(TokenKind::Bar);  // a bar line, or '}' on the next iteration
    }

    if (!accept(TokenKind::RBrace)) {
        error_here("expected '}' to close " + what + ", found " + describe_current());
    } else if (parts.empty()) {
        diags_.error(loc, what + " has no chords");
    }
}

void Parser::parse_progression_call(std::vector<ast::Part<ast::ChordBar>>& parts) {
    const std::string name(tok_.text);
    parts.emplace_back(ast::Call{name, 0, tok_.loc});
    advance();

    if (!accept(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
        !at_declaration()) {
        error_here("expected '|' after progression '" + name + "', found " + describe_current());
        skip_until({TokenKind::Bar, TokenKind::RBrace});
        accept(TokenKind::Bar);
    }
}

void Parser::parse_chord_bar(ast::ChordBar& bar) {
    bar.loc = tok_.loc;
    std::optional<ast::NoteValue> current;  // inherited inside the bar only
    while (!check(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
           !at_declaration()) {
        if (check(TokenKind::Slash)) {
            error_here("chords with another bass note, like C/E, are not supported yet");
            advance();
            if (check(TokenKind::Chord)) advance();
            continue;
        }
        if (!check(TokenKind::Chord) && !check(TokenKind::Rest)) {
            error_here("expected a chord or a rest, found " + describe_current());
            advance();
            continue;
        }

        ast::ChordEvent event;
        event.loc = tok_.loc;
        if (check(TokenKind::Chord)) event.symbol = std::string(tok_.text);
        advance();

        if (check(TokenKind::Duration)) {
            const auto value = decode_duration(tok_.text);
            if (!value) {
                error_here("invalid duration " + describe_current() +
                           " (expected 1, 2, 4, 8, 16 or 32, with an optional '.' or 't')");
            } else if (!current && !bar.events.empty()) {
                error_here("the first chord of the bar has no duration: write one, or none at all");
            } else {
                current = *value;
            }
            advance();
        }
        event.value = current;
        bar.events.push_back(std::move(event));
    }
}

bool Parser::parse_voice(ast::Voice& voice) {
    voice.loc = tok_.loc;
    if (!expect(TokenKind::KwVoice, "'voice'")) return false;

    if (!check(TokenKind::Identifier)) {
        error_here("expected a voice name (e.g. soprano), found " + describe_current());
        return false;
    }
    voice.name = std::string(tok_.text);
    advance();
    if (!parse_instrument(voice.instrument)) return false;

    if (!expect(TokenKind::LBrace, "'{'")) return false;

    parse_bars(voice.parts, "voice '" + voice.name + "'", voice.loc);
    return true;
}

std::optional<int> Parser::parse_transposition() {
    if (!accept(TokenKind::LParen)) return 0;

    // After a mistake, go on at the end of the call.
    const auto fail = [&]() -> std::optional<int> {
        skip_until({TokenKind::RParen, TokenKind::Bar, TokenKind::RBrace});
        accept(TokenKind::RParen);
        return std::nullopt;
    };

    // Not keywords: they only have a meaning here, so phrases can use these names.
    const bool up = tok_.text == "up";
    if (!up && tok_.text != "down") {
        error_here("expected 'up' or 'down', found " + describe_current());
        return fail();
    }
    advance();

    if (!check(TokenKind::Integer)) {
        error_here("expected an interval (e.g. 8, an octave), found " + describe_current());
        return fail();
    }
    const auto interval = parse_unsigned(tok_.text);
    if (!interval || *interval < 2 || *interval > 70) {
        error_here("invalid interval " + describe_current() +
                   " (expected 2 to 70; 8 is an octave)");
        return fail();
    }
    advance();

    if (!expect(TokenKind::RParen, "')'")) return fail();

    // Musicians count both ends: an octave is 8 notes, but 7 steps.
    const int steps = static_cast<int>(*interval) - 1;
    return up ? steps : -steps;
}

void Parser::parse_call(std::vector<ast::Part<ast::Bar>>& parts) {
    ast::Call call{std::string(tok_.text), 0, tok_.loc};

    // A note right after a name that is not a phrase written above is most
    // likely a note in lowercase, not a call.
    const Token name = tok_;
    advance();
    if ((check(TokenKind::Note) || check(TokenKind::Rest)) && !find_by_name(phrases_, name.text)) {
        diags_.error(name.loc,
                     looks_like_a_note(name.text)
                         ? "notes are written in uppercase: '" + to_uppercase_note(name.text) +
                               "', not '" + std::string(name.text) + "'"
                         : "expected a note or a rest, found '" + std::string(name.text) + "'");
        return;
    }
    call.steps = parse_transposition().value_or(0);
    parts.emplace_back(std::move(call));

    // A call takes whole bars, so only a bar line or the end may follow.
    if (!accept(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
        !at_declaration()) {
        error_here("expected '|' after phrase '" + std::get<ast::Call>(parts.back()).name +
                   "', found " + describe_current());
    }
}

void Parser::parse_bar(ast::Bar& bar, ast::NoteValue& current) {
    bar.loc = tok_.loc;
    while (!check(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
           !at_declaration()) {
        if (check(TokenKind::Note) || check(TokenKind::Rest)) {
            ast::Event event;
            parse_event(event, current);
            bar.events.push_back(event);
        } else if (check(TokenKind::Identifier) && find_by_name(phrases_, tok_.text)) {
            error_here("expected '|' before phrase " + describe_current());
            advance();
        } else {
            error_here("expected a note or a rest, found " + describe_current());
            advance();
        }
    }
}

void Parser::parse_bars(std::vector<ast::Part<ast::Bar>>& parts, const std::string& what,
                        SourceLoc loc) {
    ast::NoteValue current;  // sticky duration: starts as a quarter note
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof) && !at_declaration()) {
        if (check(TokenKind::Bar)) {
            error_here("empty bar");
            advance();
            continue;
        }
        if (check(TokenKind::Identifier)) {
            parse_call(parts);
            continue;
        }

        ast::Bar bar;
        parse_bar(bar, current);
        if (!bar.events.empty()) parts.emplace_back(std::move(bar));
        accept(TokenKind::Bar);  // a bar line, or '}' on the next iteration
    }

    if (!accept(TokenKind::RBrace)) {
        // Missing '}': report it and keep what we have.
        error_here("expected '}' to close " + what + ", found " + describe_current());
    } else if (parts.empty()) {
        diags_.error(loc, what + " has no notes");
    }
}

void Parser::parse_event(ast::Event& event, ast::NoteValue& current) {
    event.loc = tok_.loc;
    if (check(TokenKind::Rest)) {
        event.kind = ast::EventKind::Rest;
    } else {
        event.kind = ast::EventKind::Note;
        event.pitch = *decode_note(tok_.text);  // the lexer guarantees the shape
    }
    advance();

    if (check(TokenKind::Duration)) {
        if (const auto value = decode_duration(tok_.text)) {
            current = *value;
        } else {
            // Keep the previous duration and go on.
            error_here("invalid duration " + describe_current() +
                       " (expected 1, 2, 4, 8, 16 or 32, with an optional '.' or 't')");
        }
        advance();
    }
    event.value = current;

    if (check(TokenKind::Tie)) {
        if (event.kind == ast::EventKind::Rest) {
            error_here("a rest cannot be tied");
        } else {
            event.tied = true;
        }
        advance();
    }
}

}  // namespace fuga