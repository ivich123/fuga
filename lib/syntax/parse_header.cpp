/// @file parse_header.cpp
/// @brief Parser rules for the header: key, time, pickup and tempo.

#include <cstdint>
#include <string>

#include "fuga/syntax/decode.hpp"
#include "fuga/syntax/parser.hpp"

namespace fuga {

void Parser::parse_header(ast::Score& score) {
    if (!parse_key(score.key)) skip_until({TokenKind::KwTime});
    if (!parse_time(score.time)) {
        skip_until({TokenKind::KwPickup, TokenKind::KwTempo, TokenKind::KwStyle});
    }

    if (check(TokenKind::KwPickup)) {
        ast::Pickup pickup;
        if (parse_pickup(pickup)) {
            score.pickup = pickup;
        } else {
            skip_until({TokenKind::KwTempo, TokenKind::KwStyle});
        }
    }

    if (check(TokenKind::KwTempo)) {
        ast::Tempo tempo;
        if (parse_tempo(tempo)) {
            score.tempo = tempo;
        } else {
            skip_until({TokenKind::KwStyle});
        }
    }

    if (check(TokenKind::KwStyle)) {
        ast::StyleLine style;
        if (parse_style(style)) {
            score.style = style;
        } else {
            skip_to_declaration();
        }
    }
}

bool Parser::parse_style(ast::StyleLine& style) {
    style.loc = tok_.loc;
    if (!expect(TokenKind::KwStyle, "'style'")) return false;

    const auto name = check(TokenKind::Identifier) ? ast::style_from_name(tok_.text) : std::nullopt;
    if (!name) {
        error_here("expected a style (classical, jazz or free), found " + describe_current());
        return false;
    }
    style.style = *name;
    advance();
    return true;
}

bool Parser::parse_key(ast::KeySig& key) {
    key.loc = tok_.loc;
    if (!expect(TokenKind::KwKey, "'key'")) return false;

    // In a list of chords, `D` is read as a chord: it is the tonic if it is only a note.
    const auto tonic = check(TokenKind::PitchClass) || check(TokenKind::Chord)
                           ? decode_pitch_class(tok_.text)
                           : std::nullopt;
    if (!tonic) {
        error_here("expected a key note without octave (e.g. C, F#, Bb), found " +
                   describe_current());
        return false;
    }
    key.tonic = *tonic;
    advance();

    if (accept(TokenKind::KwMajor)) {
        key.mode = ast::Mode::Major;
    } else if (accept(TokenKind::KwMinor)) {
        key.mode = ast::Mode::Minor;
    } else if (const auto mode =
                   check(TokenKind::Identifier) ? ast::mode_from_name(tok_.text) : std::nullopt) {
        // The church modes are not keywords: `dorian` only means a mode here.
        key.mode = *mode;
        advance();
    } else {
        error_here(
            "expected a mode (major, minor, dorian, phrygian, lydian, mixolydian or locrian), "
            "found " +
            describe_current());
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
    const auto beats = decode_unsigned(tok_.text);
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
    const auto unit = decode_unsigned(tok_.text);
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

    const auto beats = decode_unsigned(tok_.text);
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

    const auto unit = decode_unsigned(tok_.text);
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
    const auto bpm = parse_bpm();
    if (!bpm) return false;
    tempo.bpm = *bpm;
    return true;
}

std::optional<std::uint32_t> Parser::parse_bpm() {
    if (!check(TokenKind::Integer)) {
        error_here("expected the tempo in beats per minute, found " + describe_current());
        return std::nullopt;
    }
    const auto bpm = decode_unsigned(tok_.text);
    if (!bpm || *bpm == 0 || *bpm > 400) {
        error_here("invalid tempo " + describe_current() + " (expected 1 to 400)");
        advance();
        return std::nullopt;
    }
    advance();
    return static_cast<std::uint32_t>(*bpm);
}

}  // namespace fuga
