/// @file pickup.cpp
/// @brief Rule `pickup`: a pickup must be shorter than a whole bar.

#include <string>

#include "fuga/sema/checks.hpp"
#include "fuga/theory/duration.hpp"
#include "fuga/theory/rational.hpp"

namespace fuga::sema {

void check_pickup(const ast::Score& score, DiagnosticEngine& diags) {
    if (!score.pickup) return;  // the pickup line is optional

    const ast::Pickup& pickup = *score.pickup;
    const theory::Rational length = theory::bar_length(pickup.beats, pickup.beat_unit);
    // The bar it leads to: the first full one, which may already change the time signature.
    const ast::TimeSig& time = ast::time_at(score, 1);
    const theory::Rational bar = theory::bar_length(time.beats, time.beat_unit);
    if (length < bar) return;

    // Show both fractions as written: "pickup 2/4", not "pickup 1/2".
    diags.error(pickup.loc,
                "pickup " + std::to_string(pickup.beats) + "/" + std::to_string(pickup.beat_unit) +
                    " must be shorter than a bar of " + std::to_string(time.beats) + "/" +
                    std::to_string(time.beat_unit),
                "pickup");
}

}  // namespace fuga::sema
