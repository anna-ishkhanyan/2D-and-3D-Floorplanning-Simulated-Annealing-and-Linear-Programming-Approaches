#pragma once
#include "Constraint.hpp"

class OutlineConstraint : public Constraint {
public:
    std::string name() const override;
    double computePenalty(const Problem& problem,
                          const Placement& placement) const override;
};
