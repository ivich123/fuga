/// @file instrument.hpp
/// @brief The instruments a voice can be played on.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "fuga/theory/pitch.hpp"

namespace fuga::theory {

/// @brief An instrument: how it is called, what it can play and how it sounds.
struct Instrument {
    std::string_view name;  ///< As written after `on`, e.g. `trumpet`.
    Pitch low;              ///< Lowest note, as it sounds (not as it is written for it).
    Pitch high;             ///< Highest note of a good player. Approximate.
    std::uint8_t program;   ///< Number in General MIDI, starting at 0.
};

/// @brief Every instrument, in families.
std::span<const Instrument> instruments();

/// @brief Finds an instrument by its name.
/// @return The instrument, or nullptr if there is none with that name.
const Instrument* find_instrument(std::string_view name);

}  // namespace fuga::theory
