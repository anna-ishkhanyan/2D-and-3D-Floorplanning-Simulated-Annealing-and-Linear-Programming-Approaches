#pragma once
#include <string>
#include "../core/Problem.hpp"
#include "../core/Placement.hpp"

class Constraint {
public:
    virtual ~Constraint() = default;

    virtual std::string name() const = 0;
    virtual double computePenalty(const Problem& problem,
                                  const Placement& placement) const = 0;

    // Hard constraints override these two methods.
    // Soft constraints keep the defaults (isHard=false, always satisfied).
    virtual bool isHard() const { return false; }
    virtual bool isSatisfied(const Problem& /*problem*/,
                             const Placement& /*placement*/) const { return true; }
};
