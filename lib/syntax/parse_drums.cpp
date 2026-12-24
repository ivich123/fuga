/// @file parse_drums.cpp
/// @brief Parser rules for drum patterns: a grid of cells, one row per drum.

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "fuga/syntax/parser.hpp"

namespace fuga {

namespace {

/// @brief What a cell token stands for.
ast::Hit hit_of(char cell) {
    switch (cell) {
        case 'x':
            return ast::Hit::Normal;
        case 'X':
            return ast::Hit::Accent;
        case 'g':
            return ast::Hit::Ghost;
        default:
            return ast::Hit::Rest;
    }
}

/// @brief `1 bar`, `2 bars`; `1 cell`, `8 cells`.
std::string count(std::size_t n, const std::string& what) {
    return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
}

}  // namespace

bool Parser::parse_pattern(ast::Pattern& pattern) {
    pattern.loc = tok_.loc;
    if (!expect(TokenKind::KwPattern, "'pattern'")) return false;

    if (!check(TokenKind::Identifier)) {
        error_here("expected a pattern name (e.g. rock), found " + describe_current());
        return false;
    }
    pattern.name = std::string(tok_.text);
    advance();
    if (!expect(TokenKind::LBrace, "'{'")) return false;

    bool written = false;  // a row was written, even a wrong one
    while (!check(TokenKind::RBrace) && !check(TokenKind::Eof) && !at_declaration()) {
        if (check(TokenKind::KwTempo)) {
            error_here("a pattern has no tempo: write it in the voice that plays it");
            advance();
            if (check(TokenKind::Integer) || tok_.text == "rit" || tok_.text == "accel") advance();
            continue;
        }
        if (check(TokenKind::KwKey) || check(TokenKind::KwTime)) {
            const bool key = check(TokenKind::KwKey);
            error_here(key ? "a pattern has no key: write it in the voice that plays it"
                           : "a pattern has no time signature: it fills the bar where it is "
                             "played, so write it in the voice that plays it");
            advance();
            // Skip the rest of it, `D major` or `3/4`: one mistake is enough.
            if (key) {
                if (check(TokenKind::PitchClass)) advance();
                if (check(TokenKind::KwMajor) || check(TokenKind::KwMinor) ||
                    (check(TokenKind::Identifier) && ast::mode_from_name(tok_.text))) {
                    advance();
                }
            } else {
                for (const TokenKind kind :
                     {TokenKind::Integer, TokenKind::Slash, TokenKind::Integer}) {
                    if (!accept(kind)) break;
                }
            }
            continue;
        }
        if (!check(TokenKind::Identifier)) {
            // One error for the whole run of cells without a drum.
            error_here("expected the name of a drum (e.g. kick), found " + describe_current());
            written = true;
            do {
                advance();
            } while (check(TokenKind::Cell) || check(TokenKind::Bar));
            continue;
        }
        written = true;
        ast::DrumRow row{std::string(tok_.text), {}, tok_.loc};
        advance();

        // Cells up to the next drum: bar lines split them into bars.
        std::vector<ast::Hit> bar;
        bool empty_bar = false;
        while (check(TokenKind::Cell) || check(TokenKind::Bar)) {
            if (check(TokenKind::Bar)) {
                if (bar.empty()) empty_bar = true;
                row.bars.push_back(std::move(bar));
                bar.clear();
            } else {
                bar.push_back(hit_of(tok_.text.front()));
            }
            advance();
        }
        // A bar line at the end of the row closes its last bar; it does not open another.
        if (!bar.empty() || row.bars.empty()) row.bars.push_back(std::move(bar));

        if (empty_bar || row.bars.back().empty()) {
            diags_.error(row.loc, "row '" + row.drum + "' has an empty bar");
        } else if (std::any_of(pattern.rows.begin(), pattern.rows.end(),
                               [&](const ast::DrumRow& r) { return r.drum == row.drum; })) {
            diags_.error(row.loc, "row '" + row.drum + "' is written twice in pattern '" +
                                      pattern.name + "'");
        } else {
            pattern.rows.push_back(std::move(row));
        }
    }

    if (!expect(TokenKind::RBrace, "'}' to close pattern '" + pattern.name + "'")) return false;
    if (pattern.rows.empty()) {
        if (!written) diags_.error(pattern.loc, "pattern '" + pattern.name + "' has no rows");
        return false;
    }
    check_grid(pattern);
    return true;
}

void Parser::check_grid(const ast::Pattern& pattern) {
    const ast::DrumRow& first = pattern.rows.front();
    for (const ast::DrumRow& row : pattern.rows) {
        if (row.bars.size() != first.bars.size()) {
            diags_.error(row.loc, "row '" + row.drum + "' has " + count(row.bars.size(), "bar") +
                                      ", but row '" + first.drum + "' has " +
                                      std::to_string(first.bars.size()));
            continue;
        }
        for (std::size_t i = 0; i < row.bars.size(); ++i) {
            if (row.bars[i].size() == first.bars[i].size()) continue;
            diags_.error(row.loc, "bar " + std::to_string(i + 1) + " of row '" + row.drum +
                                      "' has " + count(row.bars[i].size(), "cell") + ", but row '" +
                                      first.drum + "' has " + std::to_string(first.bars[i].size()));
            break;
        }
    }
}

}  // namespace fuga
