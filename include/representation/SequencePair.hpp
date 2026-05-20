#pragma once
#include "Representation.hpp"
#include <vector>

class SequencePair : public Representation {
private:
    std::vector<int> pos_;
    std::vector<int> neg_;
    std::vector<int> layerOfModule_;
    std::vector<bool> rotated_;   // tracks per-module 90° rotation
    int numLayers_{1};            // cached from problem for use in applyRandomMove

public:
    void initializeRandom(const Problem& problem, std::mt19937& rng) override;
    Placement decode(const Problem& problem) const override;
    void applyRandomMove(std::mt19937& rng) override;
    std::unique_ptr<Representation> clone() const override;
};
