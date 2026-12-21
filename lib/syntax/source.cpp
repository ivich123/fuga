/// @file source.cpp
/// @brief Implementation of the SourceManager.

#include "fuga/syntax/source.hpp"

#include <fstream>
#include <sstream>
#include <utility>

namespace fuga {

FileId SourceManager::add(std::string path, std::string text) {
    files_.push_back(std::make_unique<File>(File{std::move(path), std::move(text), {}}));
    return static_cast<FileId>(files_.size() - 1);
}

std::optional<FileId> SourceManager::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return add(path, ss.str());
}

const std::string& SourceManager::path(FileId file) const { return files_.at(file)->path; }

std::string_view SourceManager::text(FileId file) const { return files_.at(file)->text; }

std::string_view SourceManager::line(SourceLoc loc) const {
    if (loc.file >= files_.size()) return {};
    const File& f = *files_[loc.file];
    if (f.line_starts.empty()) {
        f.line_starts.push_back(0);
        for (std::size_t i = 0; i < f.text.size(); ++i) {
            if (f.text[i] == '\n') f.line_starts.push_back(i + 1);
        }
    }
    if (loc.line == 0 || loc.line > f.line_starts.size()) return {};

    const std::size_t start = f.line_starts[loc.line - 1];
    std::size_t end = f.text.find('\n', start);
    if (end == std::string::npos) end = f.text.size();
    if (end > start && f.text[end - 1] == '\r') --end;  // Windows line ends
    return std::string_view(f.text).substr(start, end - start);
}

}  // namespace fuga
