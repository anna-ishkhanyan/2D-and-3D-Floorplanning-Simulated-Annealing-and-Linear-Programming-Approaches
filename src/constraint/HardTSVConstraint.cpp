#include "constraint/HardTSVConstraint.hpp"
#include <vector>

long long HardTSVConstraint::computeTSVCount(const Problem& problem,
                                              const Placement& placement) {
    long long count = 0;
    for (const auto& net : problem.nets) {
        if (net.moduleIds.size() < 2) continue;
        std::vector<bool> seen(problem.numLayers, false);
        for (int id : net.moduleIds)
            seen[placement.modules[id].z] = true;
        int distinct = 0;
        for (bool b : seen) if (b) ++distinct;
        if (distinct > 1) count += (distinct - 1);
    }
    return count;
}

bool HardTSVConstraint::isSatisfied(const Problem& problem,
                                     const Placement& placement) const {
    return computeTSVCount(problem, placement) <= maxTSV_;
}
