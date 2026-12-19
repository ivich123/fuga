///@file rational.hpp
/// Exact fractions, used for durations and positions in time.
///
/// Musical time is always a fraction of a whole note: a quarter is 1/4, a
/// dotted eight is 3/16, a triplet eight will be 1/12. using floating point
/// would acumulate rounding errors (three triplet eights would not add up
///to exactly one quarter), so durations are stored as exact fractions

#pragma once

#include <cassert>
#include <compare>
#include <cstdint>
#include <numeric>
#include <string>


namespace fuga::theory {

///@brief An exact fraxction num/den, always klept in lowest terms with den > 0
///
///@code
/// Rational a{1, 4};    // a quarter note
/// Rational b{1, 8};    // an eight note
/// assert(a+b == Rational(3, 8));
///@endcode

class Rational {
    public:
        ///@brief zero.
        constexpr Rational() = default;

        ///@brief A whole number e.g. Rational(2) is 2/1
        constexpr Rational(std::int64_t whole) : num_(whole) {} // NOLINT: implicit on purpose

        ///@brief The fraction @p num / @p den, reduced to lowest terms
        ///@pre @p den is not zero
        constexpr Rational(std::int64_t num, std::int64_t den) : num_(num), den_(den) {
            assert(den != 0 && "Rational with zero denominator");
            normalize();
        }

        ///@brief Numerator (carries the sign)
        [[nodiscard]] constexpr std::int64_t num() const { return num_; }
        ///@brief Denominator alway positive
        [[nodiscard]] constexpr std::int64_t den() const { return den_; }

        /// @brief True if the value is a whole number (denominator 1).
        [[nodiscard]] constexpr bool is_integer() const { return den_ == 1; }
        
        friend constexpr Rational operator+(Rational a, Rational b){
            return {a.num_ * b.den_ + b.num_ * a.den_, a.den_ * b.den_};
        }

        friend constexpr Rational operator-(Rational a, Rational b){
            return {a.num_ * b.den_ - b.num_ * a.den_, a.den_ * b.den_};
        }

        friend constexpr Rational operator*(Rational a, Rational b) {
            return {a.num_ * b.num_, a.den_ * b.den_};
        }

        /// @pre @p b is not zero.
        friend constexpr Rational operator/(Rational a, Rational b) {
            return {a.num_ * b.den_, a.den_ * b.num_};
        }

        constexpr Rational& operator+=(Rational other) { return *this = *this + other; }
        constexpr Rational& operator-=(Rational other) { return *this = *this - other; } 
    
        /// @brief Equal if numerator and denominator match (both are reduced).
        friend constexpr bool operator==(Rational a, Rational b) = default;

        /// @brief Orders by value: a/b < c/d  <=>  a*d < c*b (denominators are positive).
        friend constexpr std::strong_ordering operator<=>(Rational a, Rational b) {
            return a.num_ * b.den_ <=> b.num_ * a.den_;
        }

    private:
        /// @brief Reduces to lowest terms and makes the denominator positive.
        constexpr void normalize() {
            if (den_ < 0) {
                num_ = -num_;
                den_ = -den_;
            }
            const std::int64_t g = std::gcd(num_, den_);
            if (g > 1) {
                num_ /= g;
                den_ /= g;
            }
        }
        std::int64_t num_ = 0;  ///< Numerator.
        std::int64_t den_ = 1;  ///< Denominator, always > 0.
};


/// @brief Writes a fraction as text: `3/8`, or `2` if it is a whole number.
std::string to_string(Rational r);
}