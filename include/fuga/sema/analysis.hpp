/// @file analysis.hpp
/// @brief The harmony of a piece, bar by bar, as roman numerals (`fugac --analyze`).

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "fuga/syntax/ast.hpp"

namespace fuga::sema {

/// @brief The chords of one bar, and what each one does in the key of that bar.
struct BarHarmony {
    std::size_t bar = 0;                ///< From 1, a pickup included.
    std::string key;                    ///< The key of the bar: `D major`.
    std::vector<std::string> chords;    ///< As written: `F`, `G7`, `r` for a rest.
    std::vector<std::string> numerals;  ///< Their roman numerals: `IV`, `V7`, `-` for a rest.
};

/// @brief Analyzes the chords of @p score, each bar in its key. A chord played again in its bar, as
///        `F:4. F F:4` plays one F three times, is listed once.
/// @return One entry per bar of the chords, or nothing if the piece has none.
/// @pre The checks found no errors.
std::vector<BarHarmony> analyze_harmony(const ast::Score& score);

}  // namespace fuga::sema
