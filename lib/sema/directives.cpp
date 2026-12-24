/// @file directives.cpp
/// @brief Implementation of the `// fuga: ...` comments.

#include "fuga/sema/directives.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fuga::sema {

namespace {

/// @brief The rules that can be silenced: every warning of the semantic checks.
constexpr std::array<std::string_view, 6> kWarnings{
    "range",          "parallel-fifths", "parallel-octaves",
    "voice-crossing", "voice-length",    "non-chord-tone"};

/// @brief The rules that cannot be silenced, because they are errors.
constexpr std::array<std::string_view, 24> kErrors{"syntax",
                                                   "duplicate-voice",
                                                   "duplicate-phrase",
                                                   "unknown-phrase",
                                                   "recursive-phrase",
                                                   "recursive-progression",
                                                   "too-many-bars",
                                                   "duplicate-progression",
                                                   "unknown-progression",
                                                   "unknown-chord",
                                                   "unknown-instrument",
                                                   "pickup",
                                                   "bar-length",
                                                   "tie",
                                                   "use-not-found",
                                                   "recursive-use",
                                                   "misplaced-use",
                                                   "not-a-library",
                                                   "unknown-voice",
                                                   "not-a-part",
                                                   "duplicate-pattern",
                                                   "unknown-drum",
                                                   "unknown-pattern",
                                                   "dynamics"};

constexpr std::string_view kSpaces = " \t\r";
constexpr std::string_view kPrefix = "fuga:";
constexpr std::string_view kAllow = "allow";

/// @brief A piece of a line and the column (from 0) where it starts.
struct Piece {
    std::string_view text;
    std::size_t column = 0;
};

/// @brief Removes the spaces around a piece, keeping its column right.
Piece trim(Piece p) {
    const std::size_t first = p.text.find_first_not_of(kSpaces);
    if (first == std::string_view::npos) return {{}, p.column};
    const std::size_t last = p.text.find_last_not_of(kSpaces);
    return {p.text.substr(first, last - first + 1), p.column + first};
}

/// @brief The piece without its first @p n characters.
Piece drop(Piece p, std::size_t n) { return {p.text.substr(n), p.column + n}; }

template <std::size_t N>
bool contains(const std::array<std::string_view, N>& rules, std::string_view rule) {
    return std::find(rules.begin(), rules.end(), rule) != rules.end();
}

/// @brief Reads the comment @p comment (without its `//`).
/// @param line The start of its line: the line number and the file, for the messages.
/// @return The rules it allows. Empty for normal comments.
std::vector<std::string> allowed_rules(Piece comment, SourceLoc line, DiagnosticEngine& diags) {
    const auto report = [&](Piece where, std::string message) {
        diags.warning({line.line, static_cast<std::uint32_t>(where.column + 1), line.file},
                      std::move(message), "directive");
    };

    Piece rest = trim(comment);
    if (!rest.text.starts_with(kPrefix)) return {};
    rest = trim(drop(rest, kPrefix.size()));
    rest = trim({rest.text.substr(0, rest.text.find("//")), rest.column});

    const Piece word{rest.text.substr(0, rest.text.find_first_of(kSpaces)), rest.column};
    if (word.text != kAllow) {
        report(word, "unknown directive '" + std::string(word.text) + "' (expected 'allow')");
        return {};
    }
    rest = drop(rest, kAllow.size());

    std::vector<std::string> rules;
    while (true) {
        const std::size_t comma = rest.text.find(',');
        const Piece rule = trim({rest.text.substr(0, comma), rest.column});
        const std::string name(rule.text);
        if (name.empty()) {
            report(rule, "expected the name of a rule");
        } else if (contains(kWarnings, rule.text)) {
            rules.push_back(name);
        } else if (contains(kErrors, rule.text)) {
            report(rule, "'" + name + "' is an error and cannot be allowed");
        } else {
            report(rule, "unknown rule '" + name + "'");
        }
        if (comma == std::string_view::npos) return rules;
        rest = drop(rest, comma + 1);
    }
}

}  // namespace

void read_directives(std::string_view source, FileId file, DiagnosticEngine& diags) {
    std::vector<std::string> pending;  // allowed on the next line of music
    std::uint32_t line = 1;
    for (std::size_t start = 0; start <= source.size(); ++line) {
        const std::size_t end = std::min(source.find('\n', start), source.size());
        const std::string_view text = source.substr(start, end - start);
        start = end + 1;

        // A string can only be a path in a `use` line, which never has "//", so the
        // first "//" always starts a comment.
        const std::size_t slashes = text.find("//");
        const bool has_music =
            text.substr(0, slashes).find_first_not_of(kSpaces) != std::string_view::npos;

        if (slashes != std::string_view::npos) {
            for (std::string& rule :
                 allowed_rules(drop({text, 0}, slashes + 2), {line, 1, file}, diags)) {
                pending.push_back(std::move(rule));
            }
        }
        if (has_music) {
            for (std::string& rule : pending) diags.allow(file, line, std::move(rule));
            pending.clear();
        }
    }
}

}  // namespace fuga::sema
