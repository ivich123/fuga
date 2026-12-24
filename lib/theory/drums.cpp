/// @file drums.cpp
/// @brief The table of drums.

#include "fuga/theory/drums.hpp"

#include <array>

namespace fuga::theory {

namespace {

// Named as drummers call them. To add one, add a row.
constexpr std::array<Drum, 17> kDrums{{
    {"kick", 36},    // bass drum
    {"snare", 38},   //
    {"rim", 37},     // side stick
    {"clap", 39},    //
    {"hat", 42},     // closed hi-hat
    {"ohat", 46},    // open hi-hat
    {"pedal", 44},   // hi-hat with the foot
    {"tom1", 50},    // high tom
    {"tom2", 47},    // middle tom
    {"floor", 43},   // floor tom
    {"crash", 49},   //
    {"ride", 51},    //
    {"bell", 53},    // the bell of the ride
    {"splash", 55},  //
    {"china", 52},   //
    {"cowbell", 56},
    {"tambourine", 54},
}};

}  // namespace

std::span<const Drum> drums() { return kDrums; }

const Drum* find_drum(std::string_view name) {
    for (const Drum& drum : kDrums) {
        if (drum.name == name) return &drum;
    }
    return nullptr;
}

}  // namespace fuga::theory
