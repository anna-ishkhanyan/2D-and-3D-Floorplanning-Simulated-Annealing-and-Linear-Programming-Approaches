#include "constraint/PowerAwareThermalConstraint.hpp"

double PowerAwareThermalConstraint::computeRaw(const std::vector<double>& modulePower,
                                                const Placement& placement) {
    double penalty = 0.0;
    for (const auto& mp : placement.modules)
        if (mp.z > 0)
            penalty += static_cast<double>(mp.z) * modulePower[mp.moduleId];
    return penalty;
}

double PowerAwareThermalConstraint::computePenalty(const Problem& /*problem*/,
                                                    const Placement& placement) const {
    return computeRaw(modulePower_, placement);
}
