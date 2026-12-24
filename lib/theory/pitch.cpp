#include "fuga/theory/pitch.hpp"

#include <cstddef>

namespace fuga::theory {

std::optional<Letter> letter_from_char(char c) {
    switch (c) {
        case 'C':
            return Letter::C;
        case 'D':
            return Letter::D;
        case 'E':
            return Letter::E;
        case 'F':
            return Letter::F;
        case 'G':
            return Letter::G;
        case 'A':
            return Letter::A;
        case 'B':
            return Letter::B;
        default:
            return std::nullopt;
    }
}

char to_char(Letter letter) {
    switch (letter) {
        case Letter::C:
            return 'C';
        case Letter::D:
            return 'D';
        case Letter::E:
            return 'E';
        case Letter::F:
            return 'F';
        case Letter::G:
            return 'G';
        case Letter::A:
            return 'A';
        case Letter::B:
            return 'B';
    }
    return '?';
}

int natural_semitone(Letter letter) {
    switch (letter) {
        case Letter::C:
            return 0;
        case Letter::D:
            return 2;
        case Letter::E:
            return 4;
        case Letter::F:
            return 5;
        case Letter::G:
            return 7;
        case Letter::A:
            return 9;
        case Letter::B:
            return 11;
    }
    return 0;
}

int Pitch::midi() const { return 12 * (octave + 1) + natural_semitone(letter) + alter; }

int pitch_class(const Pitch& pitch) {
    return ((natural_semitone(pitch.letter) + pitch.alter) % 12 + 12) % 12;
}

std::string to_string(const Pitch& pitch) {
    std::string s(1, to_char(pitch.letter));
    if (pitch.alter > 0) s.append(static_cast<std::size_t>(pitch.alter), '#');
    if (pitch.alter < 0) s.append(static_cast<std::size_t>(-pitch.alter), 'b');
    s += std::to_string(pitch.octave);
    return s;
}

}  // namespace fuga::theory