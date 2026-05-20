#include "constraint/ThermalConstraint.hpp"
#include <vector>

std::string ThermalConstraint::name() const { return "ThermalConstraint"; }

double ThermalConstraint::computeRaw(const Problem& problem, const Placement& placement) {
    std::vector<double> layerPower(problem.numLayers, 0.0);
    for (const auto& mp : placement.modules)
        if (mp.z >= 0 && mp.z < problem.numLayers)
            layerPower[mp.z] += static_cast<double>(mp.width) * mp.height;

    double penalty = 0.0;
    for (int z = 1; z < problem.numLayers; ++z)
        penalty += static_cast<double>(z) * layerPower[z];
    return penalty;
}

double ThermalConstraint::computePenalty(const Problem& problem,
                                         const Placement& placement) const {
    return computeRaw(problem, placement);
}
