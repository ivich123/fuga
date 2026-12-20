/// @file instrument.cpp
/// @brief The table of instruments.

#include "fuga/theory/instrument.hpp"

#include <array>

namespace fuga::theory {

namespace {

using L = Letter;

/// @brief To add an instrument, add a row. Programs are those of General MIDI,
///        counting from 0 (its lists usually start at 1).
constexpr std::array kInstruments{
    // Keyboards
    Instrument{"piano", {L::A, 0, 0}, {L::C, 0, 8}, 0},
    Instrument{"electric_piano", {L::E, 0, 1}, {L::E, 0, 7}, 4},
    Instrument{"organ", {L::C, 0, 2}, {L::C, 0, 7}, 16},
    // Guitars and basses
    Instrument{"guitar", {L::E, 0, 2}, {L::C, 0, 6}, 25},
    Instrument{"electric_guitar", {L::E, 0, 2}, {L::E, 0, 6}, 27},
    Instrument{"bass", {L::E, 0, 1}, {L::G, 0, 4}, 33},
    Instrument{"double_bass", {L::E, 0, 1}, {L::G, 0, 4}, 32},
    // Strings
    Instrument{"violin", {L::G, 0, 3}, {L::A, 0, 7}, 40},
    Instrument{"viola", {L::C, 0, 3}, {L::E, 0, 6}, 41},
    Instrument{"cello", {L::C, 0, 2}, {L::C, 0, 6}, 42},
    Instrument{"strings", {L::E, 0, 1}, {L::A, 0, 7}, 48},
    // Winds
    Instrument{"trumpet", {L::E, 0, 3}, {L::C, 0, 6}, 56},
    Instrument{"trombone", {L::E, 0, 2}, {L::F, 0, 5}, 57},
    Instrument{"horn", {L::B, 0, 1}, {L::F, 0, 5}, 60},
    Instrument{"alto_sax", {L::D, -1, 3}, {L::A, -1, 5}, 65},
    Instrument{"tenor_sax", {L::A, -1, 2}, {L::E, 0, 5}, 66},
    Instrument{"oboe", {L::B, -1, 3}, {L::A, 0, 6}, 68},
    Instrument{"clarinet", {L::D, 0, 3}, {L::B, -1, 6}, 71},
    Instrument{"flute", {L::C, 0, 4}, {L::C, 0, 7}, 73},
};

}  // namespace

std::span<const Instrument> instruments() { return kInstruments; }

const Instrument* find_instrument(std::string_view name) {
    for (const Instrument& instrument : kInstruments) {
        if (instrument.name == name) return &instrument;
    }
    return nullptr;
}

}  // namespace fuga::theory
