#pragma once
#include "Optimizer.hpp"

class SimulatedAnnealing : public Optimizer {
private:
    double       startTemp_;
    double       endTemp_;
    double       coolingRate_;
    int          movesPerTemp_;
    unsigned int seed_;
    bool         hardOutline_;  // reject outline violations once current state is feasible

public:
    SimulatedAnnealing(double startTemp,
                       double endTemp,
                       double coolingRate,
                       int movesPerTemp,
                       unsigned int seed = 42,
                       bool hardOutline  = false);

    std::unique_ptr<Representation> optimize(
        const Problem& problem,
        const Representation& initial,
        const Evaluator& evaluator) override;
};
