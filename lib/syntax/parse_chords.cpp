/// @file parse_chords.cpp
/// @brief Parser rules for chords and progressions.

#include <string>
#include <utility>

#include "fuga/syntax/decode.hpp"
#include "fuga/syntax/parser.hpp"

namespace fuga {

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
    forget_marks();  // a body starts with no dynamic or tempo kept
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof) && !at_declaration()) {
        if (check(TokenKind::Dynamic)) {
            parse_dynamic();  // for the call or the first chord that follows
            continue;
        }
        if (check(TokenKind::KwTempo)) {
            parse_tempo_mark();  // likewise
            continue;
        }
        if (check(TokenKind::KwKey) || check(TokenKind::KwTime)) {
            parse_signature_mark(true);  // a bar or a call starts after it
            continue;
        }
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
        if (!check(TokenKind::Star)) {
            if (!bar.events.empty()) parts.emplace_back(std::move(bar));
            accept(TokenKind::Bar);  // a bar line, or '}' on the next iteration
            continue;
        }
        const SourceLoc star = tok_.loc;
        const std::size_t times = parse_repeat();
        if (bar.events.empty()) {
            diags_.error(star, "nothing to repeat before '*'");
        } else {
            parts.insert(parts.end(), times, ast::Part<ast::ChordBar>(std::move(bar)));
        }
        expect_end_of_part("the repeated bar");
    }

    check_no_mark_left();
    if (!accept(TokenKind::RBrace)) {
        error_here("expected '}' to close " + what + ", found " + describe_current());
    } else if (parts.empty()) {
        diags_.error(loc, what + " has no chords");
    }
}

void Parser::parse_progression_call(std::vector<ast::Part<ast::ChordBar>>& parts) {
    const std::string name(tok_.text);
    ast::Call call = ast::call_to(name, tok_.loc);
    take_marks(call);
    advance();
    add_calls(parts, call, parse_repeat());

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
           !check(TokenKind::Star) && !at_declaration()) {
        if (check(TokenKind::Dynamic)) {
            parse_dynamic();
            continue;
        }
        if (check(TokenKind::KwTempo)) {
            parse_tempo_mark();
            continue;
        }
        if (check(TokenKind::KwKey) || check(TokenKind::KwTime)) {
            parse_signature_mark(bar.events.empty());
            continue;
        }
        if (check(TokenKind::Slash)) {
            error_here("a '/' and a bass note come right after a chord: C/E");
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
        take_marks(event);
        const bool chord = check(TokenKind::Chord);
        if (chord) event.symbol = std::string(tok_.text);
        advance();

        // `C/E`: another note in the bass. The checks say if it is one.
        if (chord && check(TokenKind::Slash)) {
            advance();
            if (check(TokenKind::Chord)) {
                event.symbol += "/" + std::string(tok_.text);
                advance();
            } else {
                error_here("expected a bass note after '/' (e.g. C/E), found " +
                           describe_current());
            }
        }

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

}  // namespace fuga
