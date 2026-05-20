#include "algorithm/SimulatedAnnealing.hpp"
#include <cmath>
#include <iostream>
#include <limits>

SimulatedAnnealing::SimulatedAnnealing(double startTemp,
                                       double endTemp,
                                       double coolingRate,
                                       int    movesPerTemp,
                                       unsigned int seed,
                                       bool   hardOutline)
    : startTemp_(startTemp),
      endTemp_(endTemp),
      coolingRate_(coolingRate),
      movesPerTemp_(movesPerTemp),
      seed_(seed),
      hardOutline_(hardOutline) {}

std::unique_ptr<Representation> SimulatedAnnealing::optimize(
    const Problem&        problem,
    const Representation& initial,
    const Evaluator&      evaluator)
{
    std::mt19937 rng(seed_);
    std::uniform_real_distribution<double> acceptDist(0.0, 1.0);

    // Returns true when a placement fits within the problem outline.
    auto outlineFeasible = [&](const Placement& pl) -> bool {
        if (problem.outlineWidth  > 0 && pl.bboxWidth  > problem.outlineWidth)  return false;
        if (problem.outlineHeight > 0 && pl.bboxHeight > problem.outlineHeight) return false;
        return true;
    };

    auto current    = initial.clone();
    Placement curPl = current->decode(problem);
    double curCost  = evaluator.evaluate(problem, curPl);

    // Cache hard feasibility of the current state; updated whenever current changes.
    bool curHardFeasible = evaluator.feasible(problem, curPl);

    // In hard-outline mode (or when hard constraints are violated) only count
    // fully-feasible states as best candidates.
    bool startAtInfinity = (hardOutline_ && !outlineFeasible(curPl)) || !curHardFeasible;
    auto   best          = current->clone();
    double bestCost      = startAtInfinity
                           ? std::numeric_limits<double>::infinity()
                           : curCost;

    double temp      = startTemp_;
    int    iteration = 0;
    long   accepted  = 0;
    long   total     = 0;

    while (temp > endTemp_) {
        for (int move = 0; move < movesPerTemp_; ++move) {
            auto cand    = current->clone();
            cand->applyRandomMove(rng);
            Placement candPl = cand->decode(problem);

            ++total;

            // Hard outline constraint: once current state is feasible,
            // never accept a move that leaves the outline.
            if (hardOutline_ && outlineFeasible(curPl) && !outlineFeasible(candPl))
                continue;

            // Hard constraints from evaluator: once current state is feasible,
            // reject candidates that violate any hard constraint.
            // Mirrors hard-outline behaviour: early exploration is unrestricted;
            // once feasible, the constraints lock in.
            if (curHardFeasible && !evaluator.feasible(problem, candPl))
                continue;

            double candCost = evaluator.evaluate(problem, candPl);
            double delta    = candCost - curCost;
            bool   accept   = (delta < 0.0) ||
                              (acceptDist(rng) < std::exp(-delta / temp));

            if (accept) {
                current          = std::move(cand);
                curPl            = candPl;
                curCost          = candCost;
                curHardFeasible  = evaluator.feasible(problem, curPl);
                ++accepted;

                // Update best only for fully-feasible placements.
                bool outFeas = !hardOutline_ || outlineFeasible(curPl);
                if (outFeas && curHardFeasible && curCost < bestCost) {
                    best     = current->clone();
                    bestCost = curCost;
                }
            }
        }

        temp *= coolingRate_;
        ++iteration;

        if (iteration % 200 == 0) {
            double rate = (total > 0) ? (100.0 * accepted / total) : 0.0;
            std::cout << "  [SA] iter=" << iteration
                      << "  T="         << temp
                      << "  best="      << bestCost
                      << "  cur="       << curCost
                      << "  accept="    << rate << "%\n";
        }
    }

    double rate = (total > 0) ? (100.0 * accepted / total) : 0.0;
    std::cout << "  [SA] done: iters="   << iteration
              << "  total_moves="        << total
              << "  accept_rate="        << rate << "%"
              << "  best="               << bestCost << "\n";

    if (std::isinf(bestCost)) {
        std::cout << "  [SA] WARNING: no feasible placement found within constraints\n";
        return current->clone();
    }
    return best;
}
