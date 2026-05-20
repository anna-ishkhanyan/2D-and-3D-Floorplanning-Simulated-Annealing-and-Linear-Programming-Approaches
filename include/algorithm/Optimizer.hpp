#pragma once
#include <memory>
#include "../representation/Representation.hpp"
#include "../evaluation/Evaluator.hpp"

class Optimizer {
public:
    virtual ~Optimizer() = default;

    virtual std::unique_ptr<Representation> optimize(
        const Problem& problem,
        const Representation& initial,
        const Evaluator& evaluator) = 0;
};
