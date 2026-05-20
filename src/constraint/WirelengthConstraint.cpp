#include "constraint/WirelengthConstraint.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

std::string WirelengthConstraint::name() const {
    return "WirelengthConstraint";
}

double WirelengthConstraint::computePenalty(const Problem& problem,
                                            const Placement& placement) const {
    // Half-perimeter wirelength (HPWL) over all nets
    double totalHPWL = 0.0;

    for (const auto& net : problem.nets) {
        if (net.moduleIds.size() < 2) continue;

        int minX = std::numeric_limits<int>::max();
        int maxX = std::numeric_limits<int>::min();
        int minY = std::numeric_limits<int>::max();
        int maxY = std::numeric_limits<int>::min();

        for (int modId : net.moduleIds) {
            const auto& mp = placement.modules[modId];
            int cx = mp.x + mp.width / 2;
            int cy = mp.y + mp.height / 2;
            minX = std::min(minX, cx);
            maxX = std::max(maxX, cx);
            minY = std::min(minY, cy);
            maxY = std::max(maxY, cy);
        }

        totalHPWL += (maxX - minX) + (maxY - minY);
    }

    return totalHPWL;
}
