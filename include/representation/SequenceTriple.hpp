#pragma once
#include "Representation.hpp"
#include <vector>

class SequenceTriple : public Representation {
private:
    std::vector<int> seq1_;     // Γ1: primary ordering (left-of anchor)
    std::vector<int> seq2_;     // Γ2: with seq1, determines LEFT vs. crossing
    std::vector<int> seq3_;     // Γ3: for seq1/seq2 crossings, BELOW vs. LOWER-LAYER
    std::vector<bool> rotated_;
    int numLayers_{1};

public:
    void initializeRandom(const Problem& problem, std::mt19937& rng) override;
    Placement decode(const Problem& problem) const override;
    void applyRandomMove(std::mt19937& rng) override;
    std::unique_ptr<Representation> clone() const override;
};
