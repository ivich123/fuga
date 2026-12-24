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
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/backend/midi.hpp"
#include "fuga/sema/analysis.hpp"
#include "fuga/sema/checks.hpp"
#include "fuga/sema/convert.hpp"
#include "fuga/sema/directives.hpp"
#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/lexer.hpp"
#include "fuga/syntax/loader.hpp"
#include "fuga/syntax/source.hpp"

namespace {

/// @brief Command line options.
struct Options {
    std::string input;                       ///< The .fuga file.
    std::string output;                      ///< MIDI file to write (empty: none).
    std::optional<std::uint32_t> tempo_bpm;  ///< --tempo (overrides the file's `tempo`).
    bool check_only = false;                 ///< --check
    bool dump_tokens = false;                ///< --dump-tokens
    bool dump_ast = false;                   ///< --dump-ast
    bool analyze = false;                    ///< --analyze
    bool help = false;                       ///< --help or -h
    bool version = false;                    ///< --version
};

/// @brief Prints the command line help to stderr.
void usage(std::FILE* out) {
    std::fputs(
        "usage: fugac <file.fuga> [-o <out.mid>] [--tempo <bpm>]\n"
        "       fugac --check <file.fuga>\n"
        "       fugac --analyze <file.fuga>       the chords, bar by bar, as roman numerals\n"
        "       fugac --dump-tokens | --dump-ast <file.fuga>\n"
        "       fugac --help | --version\n",
        out);
}

/// @brief Parses the command line.
/// @return The options, or std::nullopt after printing an error.
std::optional<Options> parse_args(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            opt.help = true;
        } else if (arg == "--version") {
            opt.version = true;
        } else if ((arg == "-o" || arg == "--tempo") && i + 1 == argc) {
            std::fprintf(stderr, "fugac: missing value after '%s'\n", argv[i]);
            return std::nullopt;
        } else if (arg == "--check") {
            opt.check_only = true;
        } else if (arg == "--dump-tokens") {
            opt.dump_tokens = true;
        } else if (arg == "--dump-ast") {
            opt.dump_ast = true;
        } else if (arg == "--analyze") {
            opt.analyze = true;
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
        } else if (!opt.input.empty()) {
            std::fprintf(stderr, "fugac: only one input file is allowed ('%s' and '%s')\n",
                         opt.input.c_str(), argv[i]);
            return std::nullopt;
        } else {
            opt.input = arg;
        }
    }
    if (opt.help || opt.version) return opt;
    if (opt.input.empty()) {
        usage(stderr);
        return std::nullopt;
    }
    return opt;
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

/// @brief Prints the harmony of @p score, bar by bar:
///        `bar   3  F G     IV V`.
void print_analysis(const fuga::ast::Score& score) {
    const std::vector<fuga::sema::BarHarmony> bars = fuga::sema::analyze_harmony(score);
    if (bars.empty()) {
        std::printf("no chords to analyze\n");
        return;
    }
    std::string key;
    for (const fuga::sema::BarHarmony& bar : bars) {
        if (bar.key != key) {  // the first bar, and where the music changes the key
            key = bar.key;
            std::printf("key %s\n", key.c_str());
        }
        std::string chords;
        std::string numerals;
        for (std::size_t i = 0; i < bar.chords.size(); ++i) {
            chords += (i == 0 ? "" : " ") + bar.chords[i];
            numerals += (i == 0 ? "" : " ") + bar.numerals[i];
        }
        std::printf("bar %3zu  %-14s %s\n", bar.bar, chords.c_str(), numerals.c_str());
    }
}

/// @brief Loads the piece and the files it uses, checks them and (if requested) compiles to MIDI.
/// @return The process exit code.
int compile(const Options& opt, fuga::SourceManager& sources) {
    fuga::DiagnosticEngine diags;
    const fuga::ast::Score score = fuga::load(sources, 0, diags);  // adds the files it uses

    if (opt.dump_ast) fuga::ast::dump(stdout, score);

    // The checks assume a complete tree, so they only run on valid syntax.
    if (!diags.has_errors()) {
        for (fuga::FileId file = 0; file < sources.size(); ++file) {
            fuga::sema::read_directives(sources.text(file), file, diags);
        }
        fuga::sema::run_all_checks(score, diags);
    }

    fuga::print_diagnostics(stderr, diags, sources);
    if (diags.has_errors()) return 1;

    if (opt.analyze) print_analysis(score);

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

    if (opt->help) {
        usage(stdout);
        return 0;
    }
    if (opt->version) {
        std::printf("fugac %s\n", FUGA_VERSION);
        return 0;
    }

    fuga::SourceManager sources;
    if (!sources.load(opt->input)) {
        std::fprintf(stderr, "fugac: cannot open '%s'\n", opt->input.c_str());
        return 2;
    }

    if (opt->dump_tokens) return dump_tokens(opt->input, sources.text(0));
    return compile(*opt, sources);
}