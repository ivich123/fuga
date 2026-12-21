/// @file source.hpp
/// @brief The files a compilation reads, and the text of each one.

#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fuga/syntax/token.hpp"

namespace fuga {

/// @brief Owns the text of every file of a compilation.
///
/// Tokens do not copy the text: they point into it with std::string_view. So
/// the text of a file must not move while the compilation lasts, even when
/// more files are added. Each file lives in its own allocation for that.
///
/// Every SourceLoc carries the number of its file (FileId), so a diagnostic can
/// say which file it is about and show the line it points at.
class SourceManager {
public:
    /// @brief Adds a file whose text is already in memory.
    /// @return Its number: 0 for the first one, then 1, 2...
    FileId add(std::string path, std::string text);

    /// @brief Reads a file from the disk and adds it.
    /// @return Its number, or std::nullopt if it cannot be read.
    std::optional<FileId> load(const std::string& path);

    /// @brief The path of a file, as it was given.
    [[nodiscard]] const std::string& path(FileId file) const;

    /// @brief The whole text of a file. Stays valid as long as the manager.
    [[nodiscard]] std::string_view text(FileId file) const;

    /// @brief The text of the line @p loc is on, without its end of line.
    /// @return An empty view if the file or the line does not exist.
    [[nodiscard]] std::string_view line(SourceLoc loc) const;

    /// @brief How many files there are.
    [[nodiscard]] std::size_t size() const { return files_.size(); }

private:
    /// @brief A file and where each of its lines starts, found the first time it is needed.
    struct File {
        std::string path;
        std::string text;
        mutable std::vector<std::size_t> line_starts;
    };

    std::vector<std::unique_ptr<File>> files_;  ///< unique_ptr: a File never moves.
};

}  // namespace fuga
