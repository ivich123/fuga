/// @file main.cpp
/// @brief `fugac`, the Fuga compiler driver.
///
/// Usage:
/// - `fugac file.fuga -o file.mid [--tempo 90]`: check and compile to MIDI.
///   `--tempo` overrides the `tempo` line of the file; the default is 90.
/// - `fugac --check file.fuga`: report diagnostics only.
/// - `fugac --dump-tokens file.fuga`: print the tokens (debugging aid).
/// - `fugac --dump-ast file.fuga`: print the syntax tree (debugging aid).
///
/// Exit codes: 0 = no errors, 1 = errors reported, 2 = bad usage or I/O error.
/// Warnings do not stop the MIDI output; errors do.

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include "fuga/backend/midi.hpp"
#include "fuga/sema/checks.hpp"
#include "fuga/sema/directives.hpp"
#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/lexer.hpp"
#include "fuga/syntax/parser.hpp"

namespace {

/// @brief Command line options.
struct Options {
    std::string input;                       ///< The .fuga file.
    std::string output;                      ///< MIDI file to write (empty: none).
    std::optional<std::uint32_t> tempo_bpm;  ///< --tempo (overrides the file's `tempo`).
    bool check_only = false;                 ///< --check
    bool dump_tokens = false;                ///< --dump-tokens
    bool dump_ast = false;                   ///< --dump-ast
};

/// @brief Prints the command line help to stderr.
void usage() {
    std::fputs(
        "usage: fugac <file.fuga> [-o <out.mid>] [--tempo <bpm>]\n"
        "       fugac --check <file.fuga>\n"
        "       fugac --dump-tokens | --dump-ast <file.fuga>\n",
        stderr);
}

/// @brief Parses the command line.
/// @return The options, or std::nullopt after printing an error.
std::optional<Options> parse_args(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--check") {
            opt.check_only = true;
        } else if (arg == "--dump-tokens") {
            opt.dump_tokens = true;
        } else if (arg == "--dump-ast") {
            opt.dump_ast = true;
        } else if (arg == "-o" && i + 1 < argc) {
            opt.output = argv[++i];
        } else if (arg == "--tempo" && i + 1 < argc) {
            const std::string_view value = argv[++i];
            std::uint32_t bpm = 0;
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), bpm);
            if (ec != std::errc{} || ptr != value.data() + value.size() || bpm == 0 || bpm > 400) {
                std::fprintf(stderr, "fugac: invalid tempo '%s' (expected 1 to 400)\n", argv[i]);
                return std::nullopt;
            }
            opt.tempo_bpm = bpm;
        } else if (!arg.empty() && arg.front() == '-') {
            std::fprintf(stderr, "fugac: unknown option '%s'\n", argv[i]);
            return std::nullopt;
        } else {
            opt.input = arg;
        }
    }
    if (opt.input.empty()) {
        usage();
        return std::nullopt;
    }
    return opt;
}

/// @brief Reads a whole file into memory.
/// @return The file contents, or std::nullopt if it cannot be opened.
std::optional<std::string> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// @brief Prints every token of @p source, one per line.
/// @return 0 if there were no lexical errors, 1 otherwise.
int dump_tokens(const std::string& path, std::string_view source) {
    int status = 0;
    for (const fuga::Token& tok : fuga::tokenize(source)) {
        if (tok.kind == fuga::TokenKind::Error) {
            std::printf("%s:%u:%u: error: %.*s '%.*s'\n", path.c_str(), tok.loc.line,
                        tok.loc.column, static_cast<int>(tok.message.size()), tok.message.data(),
                        static_cast<int>(tok.text.size()), tok.text.data());
            status = 1;
            continue;
        }
        const std::string_view kind = fuga::to_string(tok.kind);
        std::printf("%4u:%-3u %-11.*s '%.*s'\n", tok.loc.line, tok.loc.column,
                    static_cast<int>(kind.size()), kind.data(), static_cast<int>(tok.text.size()),
                    tok.text.data());
    }
    return status;
}

/// @brief Parses, checks and (if requested) compiles to MIDI.
/// @return The process exit code.
int compile(const Options& opt, std::string_view source) {
    fuga::DiagnosticEngine diags;
    fuga::Parser parser(source, diags);
    const fuga::ast::Score score = parser.parse();

    if (opt.dump_ast) fuga::ast::dump(stdout, score);

    // The checks assume a complete tree, so they only run on valid syntax.
    if (!diags.has_errors()) {
        fuga::sema::read_directives(source, diags);
        fuga::sema::run_all_checks(score, diags);
    }

    for (const fuga::Diagnostic& d : diags.all()) {
        fuga::print_diagnostic(stderr, opt.input, d);
    }
    if (diags.has_errors()) return 1;

    if (!opt.output.empty() && !opt.check_only && !opt.dump_ast) {
        fuga::backend::MidiOptions midi;
        midi.tempo_bpm = opt.tempo_bpm;
        if (!fuga::backend::write_file(opt.output, fuga::backend::to_midi(score, midi))) {
            std::fprintf(stderr, "fugac: cannot write '%s'\n", opt.output.c_str());
            return 2;
        }
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const auto opt = parse_args(argc, argv);
    if (!opt) return 2;

    const auto source = read_file(opt->input);
    if (!source) {
        std::fprintf(stderr, "fugac: cannot open '%s'\n", opt->input.c_str());
        return 2;
    }

    if (opt->dump_tokens) return dump_tokens(opt->input, *source);
    return compile(*opt, *source);
}