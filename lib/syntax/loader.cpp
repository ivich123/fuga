/// @file loader.cpp
/// @brief Implementation of the loader.

#include "fuga/syntax/loader.hpp"

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "fuga/syntax/expand.hpp"
#include "fuga/syntax/parser.hpp"

namespace fuga {

namespace {

/// @brief The position just after the last character of @p text: where a
///        message about the whole file goes, like the parser's end of file.
SourceLoc end_of(std::string_view text, FileId file) {
    SourceLoc loc{1, 1, file};
    for (const char c : text) {
        if (c == '\n') {
            ++loc.line;
            loc.column = 1;
        } else {
            ++loc.column;
        }
    }
    return loc;
}

/// @brief A key that is the same for every path to one file, for the map of states.
std::string file_key(const std::string& path) {
    std::error_code ec;
    const std::filesystem::path canonical = std::filesystem::weakly_canonical(path, ec);
    return ec ? path : canonical.generic_string();
}

/// @brief Walks the files from the piece through its `use` lines, like expand()
///        walks the calls: a file in progress that is used again closes a circle,
///        and a file already done is not read twice.
class Loader {
public:
    Loader(SourceManager& sources, DiagnosticEngine& diags) : sources_(sources), diags_(diags) {}

    /// @brief Parses @p file and, before it, every file it uses.
    /// @return The tree of @p file, without its phrases, progressions and patterns: those of
    ///         every file visited are kept by the loader (see take()).
    ast::Score visit(FileId file, FileKind kind);

    /// @brief Gives @p score the phrases, progressions and patterns of every file visited.
    void take(ast::Score& score) {
        score.phrases = std::move(phrases_);
        score.progressions = std::move(progressions_);
        score.patterns = std::move(patterns_);
    }

private:
    enum class State { InProgress, Done };  // Waiting: not in the map yet

    /// @brief A file being read: its key to compare, its path for the messages.
    struct Open {
        std::string key;
        std::string path;
    };

    /// @brief Reports that @p use closes a circle of files (rule recursive-use).
    void report_cycle(const ast::Use& use, const std::string& key);

    /// @brief Gives @p voice the parts and instrument of the voice of its name in the file
    ///        of its `from`, reading that file the first time.
    /// @param from The path of the piece, which the path in `from` is relative to.
    void take_voice(ast::Voice& voice, const std::string& from);

    /// @brief Moves the declarations of one file to those kept so far, or reports
    ///        that a name is already declared in another file.
    /// @param kind `phrase` or `progression`: for the message and the rule id.
    template <typename Decl>
    void keep(std::vector<Decl>& declared, std::vector<Decl>& kept, const std::string& kind);

    SourceManager& sources_;
    DiagnosticEngine& diags_;
    std::map<std::string, State> state_;  // file key -> state
    std::vector<Open> stack_;             // the files being read, the first one at the bottom
    std::vector<ast::Phrase> phrases_;    // of every file visited, libraries first
    std::vector<ast::Progression> progressions_;
    std::vector<ast::Pattern> patterns_;
    std::map<std::string, std::vector<ast::Voice>> parts_;  // file key -> its voices
};

ast::Score Loader::visit(FileId file, FileKind kind) {
    const std::string path = sources_.path(file);
    const std::string key = file_key(path);
    state_[key] = State::InProgress;
    stack_.push_back({key, path});

    Parser parser(sources_.text(file), diags_, file);
    ast::Score score = parser.parse_file(kind);

    for (const ast::Use& use : score.uses) {
        const std::string used = resolve_use(path, use.path);
        const std::string used_key = file_key(used);

        if (const auto it = state_.find(used_key); it != state_.end()) {
            if (it->second == State::InProgress) report_cycle(use, used_key);
            continue;  // Done: already read, by another path (a diamond)
        }

        const std::optional<FileId> id = sources_.load(used);
        if (!id) {
            diags_.error(use.loc, "cannot read the file '" + used + "'", "use-not-found");
            continue;
        }
        visit(*id, FileKind::Library);
    }

    // Voices from other files: their phrases come in with them, before those of the piece.
    if (kind == FileKind::Piece) {
        for (ast::Voice& voice : score.voices) {
            if (voice.from) take_voice(voice, path);
        }
    }

    // After the files it uses, so the declarations of a library come first, and a
    // name declared again is reported where it is read later.
    keep(score.phrases, phrases_, "phrase");
    keep(score.progressions, progressions_, "progression");
    keep(score.patterns, patterns_, "pattern");

    stack_.pop_back();
    state_[key] = State::Done;
    return score;
}

void Loader::report_cycle(const ast::Use& use, const std::string& key) {
    std::size_t first = 0;  // where the file that is used again is in the stack
    while (stack_[first].key != key) ++first;

    std::string chain;
    for (std::size_t i = first; i < stack_.size(); ++i) chain += stack_[i].path + " -> ";
    chain += stack_[first].path;

    diags_.error(use.loc, "file '" + stack_[first].path + "' uses itself: " + chain,
                 "recursive-use");
}

void Loader::take_voice(ast::Voice& voice, const std::string& from) {
    const std::string used = resolve_use(from, voice.from->path);
    const std::string key = file_key(used);

    auto parts = parts_.find(key);
    if (parts == parts_.end()) {
        if (const auto it = state_.find(key); it != state_.end()) {
            if (it->second == State::InProgress) {
                report_cycle(*voice.from, key);
            } else {
                diags_.error(voice.from->loc,
                             "file '" + used + "' is used as a library, so it has no voices",
                             "unknown-voice");
            }
            return;
        }
        const std::optional<FileId> id = sources_.load(used);
        if (!id) {
            diags_.error(voice.from->loc, "cannot read the file '" + used + "'", "use-not-found");
            return;
        }
        parts = parts_.emplace(key, visit(*id, FileKind::Parts).voices).first;
    }

    const ast::Voice* found = ast::find_by_name(parts->second, voice.name);
    if (!found) {
        diags_.error(voice.from->loc, "file '" + used + "' has no voice '" + voice.name + "'",
                     "unknown-voice");
        return;
    }
    voice.parts = found->parts;
    voice.instrument = found->instrument;
}

template <typename Decl>
void Loader::keep(std::vector<Decl>& declared, std::vector<Decl>& kept, const std::string& kind) {
    for (Decl& decl : declared) {
        const Decl* first = ast::find_by_name(kept, decl.name);
        if (!first) {
            kept.push_back(std::move(decl));
            continue;
        }
        // Within one file the parser has already reported it, so this is another file.
        diags_.error(decl.loc,
                     kind + " '" + decl.name + "' is already declared in " +
                         sources_.path(first->loc.file) + ":" + std::to_string(first->loc.line),
                     "duplicate-" + kind);
    }
    declared.clear();
}

}  // namespace

ast::Score load(SourceManager& sources, FileId root, DiagnosticEngine& diags) {
    Loader loader(sources, diags);
    ast::Score score = loader.visit(root, FileKind::Piece);
    loader.take(score);

    expand(score, diags);

    if (score.voices.empty() && !score.chords && !diags.has_errors()) {
        diags.error(end_of(sources.text(root), root), "expected at least one voice, or chords");
    }
    return score;
}

std::string resolve_use(const std::string& from, const std::string& written) {
    namespace fs = std::filesystem;
    // `/` keeps `written` alone if it is absolute. `/` in `written` is a separator
    // on Windows too, and generic_string() writes the result back with `/`.
    return (fs::path(from).parent_path() / fs::path(written)).lexically_normal().generic_string();
}

}  // namespace fuga
