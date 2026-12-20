/// @file parser.cpp
/// @brief Implementation of the recursive-descent parser.

#include "fuga/syntax/parser.hpp"

#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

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

/// @brief The voice called @p name, or nullptr if there is none yet.
const ast::Voice* find_voice(const ast::Score& score, std::string_view name) {
    for (const ast::Voice& v : score.voices) {
        if (v.name == name) return &v;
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

Parser::Parser(std::string_view source, DiagnosticEngine& diags) : lexer_(source), diags_(diags) {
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
    while (!check(TokenKind::Eof)) {
        for (TokenKind k : kinds) {
            if (check(k)) return;
        }
        advance();
    }
}

std::string Parser::describe_current() const {
    if (check(TokenKind::Eof)) return "end of file";
    return "'" + std::string(tok_.text) + "'";
}

// --- Grammar rules -------------------------------------------------------------

ast::Score Parser::parse() {
    ast::Score score;
    parse_header(score);

    while (!check(TokenKind::Eof)) {
        if (!check(TokenKind::KwVoice)) {
            error_here("expected 'voice', found " + describe_current());
            skip_until({TokenKind::KwVoice});
            continue;
        }
        ast::Voice voice;
        if (parse_voice(voice)) {
            if (const ast::Voice* first = find_voice(score, voice.name)) {
                diags_.error(voice.loc,
                             "voice '" + voice.name + "' is already declared at line " +
                                 std::to_string(first->loc.line),
                             "duplicate-voice");
            } else {
                score.voices.push_back(std::move(voice));
            }
        } else {
            skip_until({TokenKind::KwVoice});
        }
    }

    if (score.voices.empty() && !diags_.has_errors()) {
        error_here("expected at least one voice");
    }
    return score;
}

void Parser::parse_header(ast::Score& score) {
    if (!parse_key(score.key)) skip_until({TokenKind::KwTime, TokenKind::KwVoice});
    if (!parse_time(score.time)) {
        skip_until({TokenKind::KwPickup, TokenKind::KwTempo, TokenKind::KwVoice});
    }

    if (check(TokenKind::KwPickup)) {
        ast::Pickup pickup;
        if (parse_pickup(pickup)) {
            score.pickup = pickup;
        } else {
            skip_until({TokenKind::KwTempo, TokenKind::KwVoice});
        }
    }

    if (check(TokenKind::KwTempo)) {
        ast::Tempo tempo;
        if (parse_tempo(tempo)) {
            score.tempo = tempo;
        } else {
            skip_until({TokenKind::KwVoice});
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

bool Parser::parse_voice(ast::Voice& voice) {
    voice.loc = tok_.loc;
    if (!expect(TokenKind::KwVoice, "'voice'")) return false;

    if (!check(TokenKind::Identifier)) {
        error_here("expected a voice name (e.g. soprano), found " + describe_current());
        return false;
    }
    voice.name = std::string(tok_.text);
    advance();

    if (!expect(TokenKind::LBrace, "'{'")) return false;

    ast::NoteValue current;  // sticky duration: starts as a quarter note
    while (true) {
        if (accept(TokenKind::RBrace)) {
            if (voice.bars.empty()) {
                diags_.error(voice.loc, "voice '" + voice.name + "' has no notes");
            }
            return true;
        }
        if (check(TokenKind::Eof) || check(TokenKind::KwVoice)) {
            // Missing '}': report it and keep what we have.
            error_here("expected '}' to close voice '" + voice.name + "', found " +
                       describe_current());
            return true;
        }
        if (check(TokenKind::Bar)) {
            error_here("empty bar");
            advance();
            continue;
        }

        ast::Bar bar;
        parse_bar(bar, current);
        if (!bar.events.empty()) voice.bars.push_back(std::move(bar));
        accept(TokenKind::Bar);  // a bar line, or '}' on the next iteration
    }
}

void Parser::parse_bar(ast::Bar& bar, ast::NoteValue& current) {
    bar.loc = tok_.loc;
    while (!check(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
           !check(TokenKind::KwVoice)) {
        if (check(TokenKind::Note) || check(TokenKind::Rest)) {
            ast::Event event;
            parse_event(event, current);
            bar.events.push_back(event);
        } else {
            error_here("expected a note or a rest, found " + describe_current());
            advance();
        }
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