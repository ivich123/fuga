#include "fuga/syntax/lexer.hpp"

namespace fuga {

namespace {

// Own helpers instead of <cctype>: no locale, no int/char conversions

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_lower(char c) { return c >= 'a' && c <= 'z'; }
bool is_upper(char c) { return c >= 'A' && c <= 'Z'; }
bool is_note_letter(char c) { return c >= 'A' && c <= 'G'; }
bool is_word_char(char c) { return is_lower(c) || is_digit(c) || c == '_'; }
bool is_alnum(char c) { return is_lower(c) || is_upper(c) || is_digit(c); }

TokenKind keyword_or_identifier(std::string_view word) {
    if (word == "key") return TokenKind::KwKey;
    if (word == "time") return TokenKind::KwTime;
    if (word == "tempo") return TokenKind::KwTempo;
    if (word == "style") return TokenKind::KwStyle;
    if (word == "voice") return TokenKind::KwVoice;
    if (word == "major") return TokenKind::KwMajor;
    if (word == "minor") return TokenKind::KwMinor;
    if (word == "pickup") return TokenKind::KwPickup;
    if (word == "phrase") return TokenKind::KwPhrase;
    if (word == "chords") return TokenKind::KwChords;
    if (word == "progression") return TokenKind::KwProgression;
    if (word == "pattern") return TokenKind::KwPattern;
    if (word == "use") return TokenKind::KwUse;
    if (word == "r") return TokenKind::Rest;
    return TokenKind::Identifier;
}

}  // namespace

char Lexer::peek(std::size_t ahead) const {
    std::size_t i = pos_ + ahead;
    return i < src_.size() ? src_[i] : '\0';
}

char Lexer::advance() {
    char c = src_[pos_++];
    if (c == '\n') {
        ++loc_.line;
        loc_.column = 1;
    } else {
        ++loc_.column;
    }
    return c;
}

void Lexer::skip_trivia() {
    while (pos_ < src_.size()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek(1) == '/') {
            while (pos_ < src_.size() && peek() != '\n') advance();
        } else {
            return;
        }
    }
}

Token Lexer::make(TokenKind kind, std::size_t start, SourceLoc loc) const {
    return Token{kind, src_.substr(start, pos_ - start), loc, {}};
}

Token Lexer::error(std::string_view message, std::size_t start, SourceLoc loc) const {
    return Token{TokenKind::Error, src_.substr(start, pos_ - start), loc, message};
}

Token Lexer::next() {
    const Token tok = scan();
    switch (tok.kind) {
        case TokenKind::KwChords:
        case TokenKind::KwProgression:
            block_ = Block::ChordsAhead;
            break;
        case TokenKind::KwPattern:
            block_ = Block::GridAhead;
            break;
        case TokenKind::LBrace:
            block_ = block_ == Block::ChordsAhead ? Block::Chords
                     : block_ == Block::GridAhead ? Block::Grid
                                                  : Block::Notes;
            break;
        case TokenKind::KwVoice:
        case TokenKind::KwPhrase:
        case TokenKind::RBrace:
            block_ = Block::Notes;
            break;
        default:
            break;
    }
    return tok;
}

Token Lexer::scan() {
    skip_trivia();

    const std::size_t start = pos_;
    const SourceLoc loc = loc_;

    if (pos_ >= src_.size()) {
        return make(TokenKind::Eof, start, loc);
    }

    const char c = peek();

    // In a drum grid each x, X, g or . is a cell, even when glued to the next: `x.x.`.
    // No drum is named with an x or a g first, so a word means a drum.
    if (block_ == Block::Grid && (c == 'x' || c == 'X' || c == 'g' || c == '.')) {
        advance();
        return make(TokenKind::Cell, start, loc);
    }

    if (is_note_letter(c)) {
        return block_ == Block::Chords ? lex_chord(start, loc) : lex_pitch(start, loc);
    }
    if (is_lower(c)) return lex_word(start, loc);
    if (is_digit(c)) return lex_integer(start, loc);
    if (c == ':') return lex_duration(start, loc);
    if (c == '"') return lex_string(start, loc);
    if (c == '@') {
        advance();
        if (!is_lower(peek())) return error("expected a dynamic after '@' (e.g. @f)", start, loc);
        while (is_word_char(peek())) advance();
        return make(TokenKind::Dynamic, start, loc);
    }

    advance();
    switch (c) {
        case '/':
            return make(TokenKind::Slash, start, loc);
        case '{':
            return make(TokenKind::LBrace, start, loc);
        case '}':
            return make(TokenKind::RBrace, start, loc);
        case '|':
            return make(TokenKind::Bar, start, loc);
        case '~':
            return make(TokenKind::Tie, start, loc);
        case '*':
            return make(TokenKind::Star, start, loc);
        case '(':
            return make(TokenKind::LParen, start, loc);
        case ')':
            return make(TokenKind::RParen, start, loc);
        default:
            return error("unexpected character", start, loc);
    }
}

// Letter, up to two accidentals of the same kind, optional octave digit.
Token Lexer::lex_pitch(std::size_t start, SourceLoc loc) {
    advance();  // the letter A-G

    const char acc = peek();
    if (acc == '#' || acc == 'b') {
        advance();
        if (peek() == acc) {
            advance();  // ## or bb
        }
    }
    bool has_octave = false;
    if (is_digit(peek())) {
        advance();
        has_octave = true;
    }

    // anything glued to the note (C44, Cx, Bb#3, ...) is a malformed note
    if (is_alnum(peek()) || peek() == '#') {
        while (is_alnum(peek()) || peek() == '#') {
            advance();
        }
        return error("malformed note", start, loc);
    }

    return make(has_octave ? TokenKind::Note : TokenKind::PitchClass, start, loc);
}

// Everything glued to the letter: the checks decide whether the chord exists.
Token Lexer::lex_chord(std::size_t start, SourceLoc loc) {
    while (is_alnum(peek()) || peek() == '#') advance();
    return make(TokenKind::Chord, start, loc);
}

Token Lexer::lex_word(std::size_t start, SourceLoc loc) {
    while (is_word_char(peek())) {
        advance();
    }
    Token tok = make(TokenKind::Identifier, start, loc);
    tok.kind = keyword_or_identifier(tok.text);
    return tok;
}

Token Lexer::lex_integer(std::size_t start, SourceLoc loc) {
    while (is_digit(peek())) {
        advance();
    }
    return make(TokenKind::Integer, start, loc);
}

// '"' anything but a newline '"', e.g. "lib/riffs.fuga" (the quotes stay in the text)
Token Lexer::lex_string(std::size_t start, SourceLoc loc) {
    advance();  // open quote "
    while (pos_ < src_.size() && peek() != '"' && peek() != '\n') advance();
    if (peek() == '"') {
        advance();
        return make(TokenKind::String, start, loc);
    }
    return error("unterminated string", start, loc);
}

// ':' digits ['.'] ['t'], e.g. :16 :4. :8t (the parser rejects :8.t)
Token Lexer::lex_duration(std::size_t start, SourceLoc loc) {
    advance();  // ':'
    if (!is_digit(peek())) return error("expected a number after ':'", start, loc);
    while (is_digit(peek())) advance();
    if (peek() == '.') advance();
    if (peek() == 't') advance();
    return make(TokenKind::Duration, start, loc);
}

std::vector<Token> tokenize(std::string_view source) {
    Lexer lexer(source);
    std::vector<Token> tokens;
    while (true) {
        tokens.push_back(lexer.next());
        if (tokens.back().kind == TokenKind::Eof) {
            break;
        }
    }
    return tokens;
}
}  // namespace fuga