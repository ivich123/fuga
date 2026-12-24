/// @file drums.hpp
/// @brief The drums a pattern can play, and their keys in General MIDI.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace fuga::theory {

/// @brief A drum of the kit: how a pattern calls it and the key that plays it.
struct Drum {
    std::string_view name;  ///< As written at the start of a row: `kick`, `snare`.
    std::uint8_t key;       ///< Its note on the drum channel of General MIDI: 36 for `kick`.
};

/// @brief Every drum, from the kick and the snare to the cymbals and the percussion.
std::span<const Drum> drums();

/// @brief Finds a drum by its name.
/// @return The drum, or nullptr if there is none with that name.
const Drum* find_drum(std::string_view name);

}  // namespace fuga::theory
