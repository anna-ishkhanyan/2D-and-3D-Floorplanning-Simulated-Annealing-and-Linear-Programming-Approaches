#include "constraint/CriticalWirelengthConstraint.hpp"
#include <algorithm>
#include <limits>

double CriticalWirelengthConstraint::computeCriticalWL(const Problem& problem,
                                                        const Placement& placement) {
    double maxHPWL = 0.0;
    for (const auto& net : problem.nets) {
        if (net.moduleIds.size() < 2) continue;
        int minX = std::numeric_limits<int>::max();
        int maxX = std::numeric_limits<int>::min();
        int minY = std::numeric_limits<int>::max();
        int maxY = std::numeric_limits<int>::min();
        for (int id : net.moduleIds) {
            const auto& mp = placement.modules[id];
            int cx = mp.x + mp.width  / 2;
            int cy = mp.y + mp.height / 2;
            minX = std::min(minX, cx);
            maxX = std::max(maxX, cx);
            minY = std::min(minY, cy);
            maxY = std::max(maxY, cy);
        }
        double hpwl = static_cast<double>((maxX - minX) + (maxY - minY));
        maxHPWL = std::max(maxHPWL, hpwl);
    }
    return maxHPWL;
}

bool CriticalWirelengthConstraint::isSatisfied(const Problem& problem,
                                                const Placement& placement) const {
    return computeCriticalWL(problem, placement) <= maxCritWL_;
}
