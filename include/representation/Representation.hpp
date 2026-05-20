#pragma once
#include <memory>
#include <random>
#include "../core/Problem.hpp"
#include "../core/Placement.hpp"

class Representation {
public:
    virtual ~Representation() = default;

    virtual void initializeRandom(const Problem& problem, std::mt19937& rng) = 0;
    virtual Placement decode(const Problem& problem) const = 0;
    virtual void applyRandomMove(std::mt19937& rng) = 0;
    virtual std::unique_ptr<Representation> clone() const = 0;
};
