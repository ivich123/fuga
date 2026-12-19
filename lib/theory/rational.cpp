/// @file rational.cpp
/// @brief Rational helpers that do not need to be inline.

#include "fuga/theory/rational.hpp"

namespace fuga::theory {

std::string to_string(Rational r) {
    if (r.is_integer()) return std::to_string(r.num());
    return std::to_string(r.num()) + "/" + std::to_string(r.den());
}

}  // namespace fuga::theory