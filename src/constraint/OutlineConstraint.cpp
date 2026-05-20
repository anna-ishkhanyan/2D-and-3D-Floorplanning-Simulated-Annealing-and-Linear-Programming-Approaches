#include "constraint/OutlineConstraint.hpp"

std::string OutlineConstraint::name() const { return "OutlineConstraint"; }

// Returns the bounding-box area plus a hard penalty for any outline violation.
//
// The penalty term is proportional to the area of the region that sticks out
// beyond the allowed outline, scaled by a large factor so SA strongly avoids
// violations while still optimising area once feasible.
double OutlineConstraint::computePenalty(const Problem& problem,
                                         const Placement& placement) const {
    double penalty = static_cast<double>(placement.bboxArea);

    if (problem.outlineWidth > 0 && placement.bboxWidth > problem.outlineWidth) {
        double excess = static_cast<double>(placement.bboxWidth - problem.outlineWidth);
        // Linear × current height gives area of the protruding strip
        penalty += excess * placement.bboxHeight * 10.0;
    }

    if (problem.outlineHeight > 0 && placement.bboxHeight > problem.outlineHeight) {
        double excess = static_cast<double>(placement.bboxHeight - problem.outlineHeight);
        penalty += excess * placement.bboxWidth * 10.0;
    }

    return penalty;
}
