/// @file main.cpp
/// @brief `fugac`, the Fuga compiler driver.
///
/// Usage:
/// - `fugac --dump-tokens file.fuga`: print the tokens (debugging aid).
/// - `fugac --dump-ast file.fuga`: print the syntax tree (debugging aid).
/// - `fugac --check file.fuga`: report diagnostics only.
/// - `fugac file.fuga -o file.mid`: diagnostics + MIDI (MIDI not implemented yet).
///
/// Exit codes: 0 = no errors, 1 = errors reported, 2 = bad usage or
/// unreadable file, 3 = feature not implemented yet.

#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include "fuga/sema/checks.hpp"
#include "fuga/syntax/ast.hpp"
#include "fuga/syntax/diagnostics.hpp"
#include "fuga/syntax/lexer.hpp"
#include "fuga/syntax/parser.hpp"

namespace {

/// @brief Prints the command line help to stderr.
void usage() {
    std::fputs("usage: fugac [--check | --dump-tokens | --dump-ast] <file.fuga> [-o <out.mid>]\n",
               stderr);
}

/// @brief Reads a whole file into memory.
/// @param path Path to the file.
/// @return The file contents, or std::nullopt if it cannot be opened.
std::optional<std::string> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// @brief Prints every token of @p source, one per line.
///
/// Errors are printed in clang style (`file:line:col: error: ...`).
/// @param path   File name, used in error messages.
/// @param source File contents.
/// @return 0 if there were no lexical errors, 1 otherwise.
int dump_tokens(const std::string& path, std::string_view source) {
    int status = 0;
    for (const fuga::Token& tok : fuga::tokenize(source)) {
        if (tok.kind == fuga::TokenKind::Error) {
            std::printf("%s:%u:%u: error: %.*s '%.*s'\n", path.c_str(),
                        tok.loc.line, tok.loc.column,
                        static_cast<int>(tok.message.size()), tok.message.data(),
                        static_cast<int>(tok.text.size()), tok.text.data());
            status = 1;
            continue;
        }
        const std::string_view kind = fuga::to_string(tok.kind);
        std::printf("%4u:%-3u %-11.*s '%.*s'\n", tok.loc.line, tok.loc.column,
                    static_cast<int>(kind.size()), kind.data(),
                    static_cast<int>(tok.text.size()), tok.text.data());
    }
    return status;
}

/// @brief Parses @p source and prints all diagnostics to stderr.
/// @param path     File name, used in messages.
/// @param source   File contents.
/// @param dump_ast If true, also print the syntax tree to stdout.
/// @return 0 if there were no errors, 1 otherwise.
int compile(const std::string& path, std::string_view source, bool dump_ast) {
    fuga::DiagnosticEngine diags;
    fuga::Parser parser(source, diags);
    const fuga::ast::Score score = parser.parse();

    if (dump_ast) fuga::ast::dump(stdout, score);
    // The checks assume a complete tree, so they only run on valid syntax.
    if (!diags.has_errors()) fuga::sema::run_all_checks(score, diags);
    for (const fuga::Diagnostic& d : diags.all()) {
        fuga::print_diagnostic(stderr, path, d);
    }
    return diags.has_errors() ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    bool check_only = false;
    bool tokens_only = false;
    bool ast_only = false;
    std::string input;
    std::string output;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--check") {
            check_only = true;
        } else if (arg == "--dump-tokens") {
            tokens_only = true;
        } else if (arg == "--dump-ast") {
            ast_only = true;
        } else if (arg == "-o" && i + 1 < argc) {
            output = argv[++i];
        } else if (arg == "-h" || arg == "--help") {
            usage();
            return 0;
        } else if (!arg.empty() && arg.front() == '-') {
            std::fprintf(stderr, "fugac: unknown option '%s'\n", argv[i]);
            return 2;
        } else {
            input = arg;
        }
    }

    if (input.empty()) {
        usage();
        return 2;
    }

    const auto source = read_file(input);
    if (!source) {
        std::fprintf(stderr, "fugac: cannot open '%s'\n", input.c_str());
        return 2;
    }

    if (tokens_only) return dump_tokens(input, *source);

    const int status = compile(input, *source, ast_only);
    if (status != 0 || check_only || ast_only || output.empty()) return status;

    std::fprintf(stderr, "fugac: MIDI output not implemented yet\n");
    return 3;
}