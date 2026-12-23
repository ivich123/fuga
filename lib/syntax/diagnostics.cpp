#include "fuga/syntax/diagnostics.hpp"

#include <unistd.h>  // isatty

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>

namespace fuga {

void DiagnosticEngine::error(SourceLoc loc, std::string message, std::string rule) {
    if (add({Severity::Error, loc, std::move(message), std::move(rule)})) ++error_count_;
}

void DiagnosticEngine::warning(SourceLoc loc, std::string message, std::string rule) {
    if (allowed_.contains({loc.file, loc.line, rule})) return;
    add({Severity::Warning, loc, std::move(message), std::move(rule)});
}

bool DiagnosticEngine::add(Diagnostic diag) {
    const bool repeated = std::any_of(diags_.begin(), diags_.end(), [&](const Diagnostic& d) {
        return d.loc.file == diag.loc.file && d.loc.line == diag.loc.line &&
               d.loc.column == diag.loc.column && d.rule == diag.rule && d.message == diag.message;
    });
    if (repeated) return false;
    diags_.push_back(std::move(diag));
    return true;
}

void DiagnosticEngine::allow(FileId file, std::uint32_t line, std::string rule) {
    allowed_.emplace(file, line, std::move(rule));
}

namespace {

// ANSI codes: how a terminal is told to change color. Clang uses the same ones.
constexpr std::string_view kBold = "\x1b[1m";
constexpr std::string_view kRed = "\x1b[1;31m";
constexpr std::string_view kMagenta = "\x1b[1;35m";
constexpr std::string_view kGreen = "\x1b[1;32m";
constexpr std::string_view kReset = "\x1b[0m";

/// @brief True for the characters that end a token: spaces and punctuation.
bool ends_token(char c) {
    return c == ' ' || c == '\t' || c == '|' || c == '{' || c == '}' || c == '(' || c == ')' ||
           c == '~' || c == ',';
}

/// @brief What to write under @p line so that the next character is below
///        @p column: spaces, but tabs where the line has tabs.
///
/// Columns count bytes, and some characters (é, ♪) take more than one byte in
/// UTF-8. Only the first byte of each character takes a place on the screen.
std::string padding(std::string_view line, std::uint32_t column) {
    std::string pad;
    for (std::size_t i = 0; i + 1 < column && i < line.size(); ++i) {
        const auto byte = static_cast<unsigned char>(line[i]);
        if (line[i] == '\t') {
            pad += '\t';
        } else if ((byte & 0xC0) != 0x80) {  // not a continuation byte of UTF-8
            pad += ' ';
        }
    }
    return pad;
}

/// @brief How many characters the token at @p column takes: at least one.
std::size_t token_length(std::string_view line, std::uint32_t column) {
    const std::size_t start = column - 1;
    if (start >= line.size() || ends_token(line[start])) return 1;
    std::size_t length = 1;
    while (start + length < line.size() && !ends_token(line[start + length])) ++length;
    return length;
}

}  // namespace

std::string format_diagnostic(const Diagnostic& diag, const SourceManager& sources, bool color) {
    const auto paint = [&](std::string_view code, std::string_view text) {
        return color ? std::string(code) + std::string(text) + std::string(kReset)
                     : std::string(text);
    };
    const bool error = diag.severity == Severity::Error;
    const std::string file = diag.loc.file < sources.size() ? sources.path(diag.loc.file) : "";
    const std::string where =
        file + ":" + std::to_string(diag.loc.line) + ":" + std::to_string(diag.loc.column) + ":";

    std::string out = paint(kBold, where) + " " +
                      paint(error ? kRed : kMagenta, error ? "error:" : "warning:") + " " +
                      paint(kBold, diag.message) + " [" + diag.rule + "]\n";

    // The line, and under it a mark: "^" below the token, and a "~" for each other character.
    const std::string_view line = sources.line(diag.loc);
    const std::string number = std::to_string(diag.loc.line);
    const std::string gutter(std::max<std::size_t>(number.size(), 4), ' ');
    out += " " + std::string(gutter.size() - number.size(), ' ') + number + " | " +
           std::string(line) + "\n";
    const std::string mark = "^" + std::string(token_length(line, diag.loc.column) - 1, '~');
    out += " " + gutter + " | " + padding(line, diag.loc.column) + paint(kGreen, mark) + "\n";
    return out;
}

void print_diagnostics(std::FILE* out, const DiagnosticEngine& diags,
                       const SourceManager& sources) {
    std::vector<Diagnostic> sorted = diags.all();
    std::stable_sort(sorted.begin(), sorted.end(), [](const Diagnostic& a, const Diagnostic& b) {
        return std::tie(a.loc.file, a.loc.line, a.loc.column) <
               std::tie(b.loc.file, b.loc.line, b.loc.column);
    });
    const bool color = isatty(fileno(out)) != 0 && std::getenv("NO_COLOR") == nullptr;
    for (const Diagnostic& d : sorted)
        std::fputs(format_diagnostic(d, sources, color).c_str(), out);
}

}  // namespace fuga