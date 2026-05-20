#pragma once
#include <memory>
#include <vector>
#include "../constraint/Constraint.hpp"

class Evaluator {
private:
    struct WeightedConstraint {
        std::shared_ptr<Constraint> constraint;
        double weight;
    };
    std::vector<WeightedConstraint> constraints_;

public:
    // weight scales how much this constraint contributes relative to others.
    // Default 1.0 keeps existing behaviour. Tune in main.cpp.
    void addConstraint(std::shared_ptr<Constraint> constraint, double weight = 1.0);

    // Weighted sum of soft-constraint penalties.  Hard constraints (isHard()==true)
    // return 0 from computePenalty so they do not affect this value.
    double evaluate(const Problem& problem,
                    const Placement& placement) const;

    // Returns false if any hard constraint is violated.
    bool feasible(const Problem& problem, const Placement& placement) const;
};
