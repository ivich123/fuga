/// @file parse_notes.cpp
/// @brief Parser rules for voices and phrases: bars, notes, calls and transpositions.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "fuga/syntax/decode.hpp"
#include "fuga/syntax/parser.hpp"

namespace fuga {

namespace {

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

}  // namespace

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

    // Not a keyword: "from" only has a meaning here.
    if (check(TokenKind::Identifier) && tok_.text == "from") {
        if (!voice.instrument.name.empty()) {
            // Still read the path, so the voice is kept and its calls are not unknown.
            error_here("the instrument of a voice from another file is written in that file");
        }
        ast::Use from;
        from.loc = tok_.loc;
        advance();
        if (!parse_path(from.path)) return false;
        voice.instrument = {};
        voice.from = std::move(from);
        return true;
    }

    if (!expect(TokenKind::LBrace, "'{'")) return false;

    parse_bars(voice.parts, "voice '" + voice.name + "'", voice.loc);
    return true;
}

std::optional<ast::Shift> Parser::parse_transposition() {
    if (!accept(TokenKind::LParen)) return ast::Shift{};

    // After a mistake, go on at the end of the call.
    const auto fail = [&]() -> std::optional<ast::Shift> {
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

    // `major 2`, `minor 3`, `perfect 5`: an exact interval, whatever the key.
    std::optional<std::string> quality;
    if (check(TokenKind::KwMajor) || check(TokenKind::KwMinor) ||
        (check(TokenKind::Identifier) && tok_.text == "perfect")) {
        quality = std::string(tok_.text);
        advance();
    }

    if (!check(TokenKind::Integer)) {
        error_here("expected an interval (e.g. 8, an octave), found " + describe_current());
        return fail();
    }
    const auto interval = decode_unsigned(tok_.text);
    if (!interval || *interval < 2 || *interval > 70) {
        error_here("invalid interval " + describe_current() +
                   " (expected 2 to 70; 8 is an octave)");
        return fail();
    }

    // Musicians count both ends: an octave is 8 notes, but 7 steps.
    const int steps = static_cast<int>(*interval) - 1;
    ast::Shift shift{up ? steps : -steps, std::nullopt};
    if (quality) {
        // Seconds, thirds, sixths and sevenths are major or minor; fourths, fifths and
        // octaves are perfect. In semitones, the major or perfect one of each.
        static constexpr int kSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
        const int simple = steps % 7;
        const bool perfect = simple == 0 || simple == 3 || simple == 4;
        if (perfect != (*quality == "perfect")) {
            const std::string number(tok_.text);
            error_here(number + " is " +
                       (perfect ? "a perfect interval, not " + *quality
                                : "a major or minor interval, not perfect") +
                       ": (" + (up ? "up " : "down ") + (perfect ? "perfect " : "major ") + number +
                       ")");
            advance();
            return fail();
        }
        const int semitones = kSemitones[simple] + 12 * (steps / 7) - (*quality == "minor" ? 1 : 0);
        shift.semitones = up ? semitones : -semitones;
    }
    advance();

    if (!expect(TokenKind::RParen, "')'")) return fail();
    return shift;
}

void Parser::parse_call(std::vector<ast::Part<ast::Bar>>& parts) {
    ast::Call call = ast::call_to(std::string(tok_.text), tok_.loc);
    take_marks(call);

    // A note right after a name that is not a phrase written above is most
    // likely a note in lowercase, not a call.
    const Token name = tok_;
    advance();
    if ((check(TokenKind::Note) || check(TokenKind::Rest)) &&
        !ast::find_by_name(phrases_, name.text)) {
        diags_.error(name.loc,
                     looks_like_a_note(name.text)
                         ? "notes are written in uppercase: '" + to_uppercase_note(name.text) +
                               "', not '" + std::string(name.text) + "'"
                         : "expected a note or a rest, found '" + std::string(name.text) + "'");
        return;
    }
    const ast::Shift shift = parse_transposition().value_or(ast::Shift{});
    call.steps = shift.steps;
    call.semitones = shift.semitones;
    const std::size_t times = parse_repeat();
    const std::string what = "phrase '" + call.name + "'";
    add_calls(parts, std::move(call), times);

    // A call takes whole bars, so only a bar line or the end may follow.
    expect_end_of_part(what);
}

void Parser::parse_bar(ast::Bar& bar, ast::NoteValue& current) {
    bar.loc = tok_.loc;
    while (!check(TokenKind::Bar) && !check(TokenKind::RBrace) && !check(TokenKind::Eof) &&
           !check(TokenKind::Star) && !at_declaration()) {
        if (check(TokenKind::Dynamic)) {
            parse_dynamic();
        } else if (check(TokenKind::KwTempo)) {
            parse_tempo_mark();
        } else if (check(TokenKind::KwKey) || check(TokenKind::KwTime)) {
            parse_signature_mark(bar.events.empty());
        } else if (check(TokenKind::Note) || check(TokenKind::Rest)) {
            ast::Event event;
            take_marks(event);
            parse_event(event, current);
            bar.events.push_back(event);
        } else if (check(TokenKind::Identifier) && ast::find_by_name(phrases_, tok_.text)) {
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
    forget_marks();          // a body starts with no dynamic or tempo kept
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof) && !at_declaration()) {
        if (check(TokenKind::Dynamic)) {
            parse_dynamic();  // for the call or the first note that follows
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
            parse_call(parts);
            continue;
        }

        ast::Bar bar;
        parse_bar(bar, current);
        if (!check(TokenKind::Star)) {
            if (!bar.events.empty()) parts.emplace_back(std::move(bar));
            accept(TokenKind::Bar);  // a bar line, or '}' on the next iteration
            continue;
        }
        // `C4 D4 E4 F4 * 2`: the bar, played again. The copies share its place in the
        // file, so a mistake in it is reported once.
        const SourceLoc star = tok_.loc;
        const std::size_t times = parse_repeat();
        if (bar.events.empty()) {
            diags_.error(star, "nothing to repeat before '*'");
        } else {
            parts.insert(parts.end(), times, ast::Part<ast::Bar>(std::move(bar)));
        }
        expect_end_of_part("the repeated bar");
    }

    check_no_mark_left();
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
