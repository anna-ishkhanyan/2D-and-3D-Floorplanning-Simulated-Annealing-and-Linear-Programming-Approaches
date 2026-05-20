#include "evaluation/Evaluator.hpp"

void Evaluator::addConstraint(std::shared_ptr<Constraint> constraint, double weight) {
    constraints_.push_back({std::move(constraint), weight});
}

double Evaluator::evaluate(const Problem& problem,
                           const Placement& placement) const {
    double total = 0.0;
    for (const auto& wc : constraints_)
        total += wc.weight * wc.constraint->computePenalty(problem, placement);
    return total;
}

bool Evaluator::feasible(const Problem& problem, const Placement& placement) const {
    for (const auto& wc : constraints_)
        if (wc.constraint->isHard() && !wc.constraint->isSatisfied(problem, placement))
            return false;
    return true;
}
