#pragma once
#include "Constraint.hpp"

// Hard upper-bound on TSV count — abstracts Lu et al. (2013): TSV_count <= max_tsv.
// Separate from the soft TSVConstraint penalty; contributes zero to the objective.
class HardTSVConstraint : public Constraint {
    long long maxTSV_;
public:
    explicit HardTSVConstraint(long long maxTSV) : maxTSV_(maxTSV) {}

    std::string name() const override { return "HardTSV"; }
    double computePenalty(const Problem&, const Placement&) const override { return 0.0; }

    bool isHard() const override { return true; }
    bool isSatisfied(const Problem& problem, const Placement& placement) const override;

    // Exposed static helper so main.cpp and SA can reuse TSV counting logic.
    static long long computeTSVCount(const Problem& problem, const Placement& placement);
};
