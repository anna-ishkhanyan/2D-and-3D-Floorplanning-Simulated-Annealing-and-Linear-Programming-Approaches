#include "constraint/TSVConstraint.hpp"
#include <unordered_set>

std::string TSVConstraint::name() const {
    return "TSVConstraint";
}

double TSVConstraint::computePenalty(const Problem& problem,
                                     const Placement& placement) const {
    // Count the number of inter-layer connections (TSVs needed).
    // For each net, count how many distinct layers its modules span,
    // then TSVs needed = (distinct layers - 1).
    double tsvCount = 0.0;

    for (const auto& net : problem.nets) {
        if (net.moduleIds.size() < 2) continue;

        std::unordered_set<int> layers;
        for (int modId : net.moduleIds) {
            layers.insert(placement.modules[modId].z);
        }

        if (layers.size() > 1) {
            tsvCount += static_cast<double>(layers.size() - 1);
        }
    }

    return tsvCount;
}
