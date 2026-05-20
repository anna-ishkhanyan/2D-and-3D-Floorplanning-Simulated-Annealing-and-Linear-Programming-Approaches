#pragma once
#include "Constraint.hpp"

// Hard upper-bound on the maximum per-net HPWL — abstracts Lu et al. (2013):
// critical_wirelength <= max_critical_wirelength.
// Contributes zero to the soft objective; enforced via SA feasibility check.
class CriticalWirelengthConstraint : public Constraint {
    double maxCritWL_;
public:
    explicit CriticalWirelengthConstraint(double maxCritWL) : maxCritWL_(maxCritWL) {}

    std::string name() const override { return "CriticalWirelength"; }
    double computePenalty(const Problem&, const Placement&) const override { return 0.0; }

    bool isHard() const override { return true; }
    bool isSatisfied(const Problem& problem, const Placement& placement) const override;

    // Maximum HPWL over all nets — the "critical wirelength" metric.
    static double computeCriticalWL(const Problem& problem, const Placement& placement);
};
